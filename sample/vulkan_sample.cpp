// vulkan_sample.cpp - minimal, headless Vulkan integration of vehgen.
//
//   vulkan_sample <valtorre.vkit> <araç.vveh | gövde# | fleet> [çıktı.png] [lod] [frames] [light flags] [impact|intact]
//
// What it shows (everything your engine needs):
//   1. load the shared part library once         -> vg::loadKitFile (keep the shared_ptr for the whole game)
//   2. read a .vveh recipe                        -> vg::loadSpecFile
//   3. assemble the car at the LOD you want      -> vg::assemble on a loading thread
//   4. flatten to one vertex/index buffer         -> vg::flatten (or keep vg::Part list for doors/hood/trunk)
//   5. upload to VkBuffers and draw per material  -> submeshes + vg::Material (PBR values)
// The image is rendered off-screen and written to PNG, so it runs without a window.
#include "../core/vehgen.h"
#include "../core/vk_trace.h"
#include "impact_test.h"
#include "shaders_spv.h"
#include <vulkan/vulkan.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#include <cmath>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define VK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { std::fprintf(stderr, "%s -> %d\n", #x, int(r_)); std::exit(1); } } while (0)

static VkPhysicalDevice gPhys;
static VkDevice gDev;

static uint32_t findMem(uint32_t bits, VkMemoryPropertyFlags want) {
    VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(gPhys, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want) return i;
    std::fprintf(stderr, "no memory type\n"); std::exit(1);
}
struct Buf { VkBuffer b; VkDeviceMemory m; };
static Buf makeBuffer(VkDeviceSize size, VkBufferUsageFlags usage, const void* data, bool local = false) {
    Buf r;
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size = size; bi.usage = usage;
    VK(vkCreateBuffer(gDev, &bi, nullptr, &r.b));
    VkMemoryRequirements mr; vkGetBufferMemoryRequirements(gDev, r.b, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ai.allocationSize = mr.size;
    ai.memoryTypeIndex = findMem(mr.memoryTypeBits, local ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT :
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VK(vkAllocateMemory(gDev, &ai, nullptr, &r.m));
    VK(vkBindBufferMemory(gDev, r.b, r.m, 0));
    if (data) { void* p; VK(vkMapMemory(gDev, r.m, 0, size, 0, &p)); std::memcpy(p, data, size_t(size)); vkUnmapMemory(gDev, r.m); }
    return r;
}
struct Img { VkImage i; VkDeviceMemory m; VkImageView v; };
static Img makeImage(uint32_t w, uint32_t h, VkFormat f, VkImageUsageFlags usage, VkImageAspectFlags aspect, VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT) {
    Img r;
    VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ii.imageType = VK_IMAGE_TYPE_2D; ii.format = f; ii.extent = {w, h, 1}; ii.mipLevels = 1; ii.arrayLayers = 1;
    ii.samples = samples; ii.tiling = VK_IMAGE_TILING_OPTIMAL; ii.usage = usage;
    VK(vkCreateImage(gDev, &ii, nullptr, &r.i));
    VkMemoryRequirements mr; vkGetImageMemoryRequirements(gDev, r.i, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ai.allocationSize = mr.size;
    ai.memoryTypeIndex = findMem(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VK(vkAllocateMemory(gDev, &ai, nullptr, &r.m));
    VK(vkBindImageMemory(gDev, r.i, r.m, 0));
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = r.i; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = f; vi.subresourceRange = {aspect, 0, 1, 0, 1};
    VK(vkCreateImageView(gDev, &vi, nullptr, &r.v));
    return r;
}
static VkShaderModule shader(const uint32_t* code, size_t bytes) {
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; ci.codeSize = bytes; ci.pCode = code;
    VkShaderModule m; VK(vkCreateShaderModule(gDev, &ci, nullptr, &m)); return m;
}

// column-major 4x4
static void mul(const float* a, const float* b, float* r) {
    for (int c = 0; c < 4; ++c) for (int rr = 0; rr < 4; ++rr) { float s = 0; for (int k = 0; k < 4; ++k) s += a[k * 4 + rr] * b[c * 4 + k]; r[c * 4 + rr] = s; }
}

int main(int argc, char** argv) {
    // ---- 1. recipe -> mesh
    std::string err;
    auto kit = vg::loadKitFile(argc > 1 ? argv[1] : "valtorre.vkit", &err);
    if (!kit) { std::fprintf(stderr, "kit: %s\n", err.c_str()); return 1; }
    vg::Spec spec;
    std::string in = argc > 2 ? argv[2] : "0";
    const bool fleet = in == "fleet";
    if (fleet) spec = vg::designSpec(*kit, 12);
    else if (in.size() > 5 && in.substr(in.size() - 5) == ".vveh") {
        if (!vg::loadSpecFile(in.c_str(), spec, &err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    } else spec = vg::factorySpec(*kit, std::atoi(in.c_str()));
    const char* outPath = argc > 3 ? argv[3] : "vulkan_sample.png";
    vg::GenOptions go; go.lod = argc > 4 ? std::clamp(std::atoi(argv[4]),0,3) : 1;
    go.runtimeBody = true;
    go.lampError = &err;
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    vg::VehicleMesh mesh = vg::assemble(*kit, spec, go);
    if (mesh.parts.empty() || !err.empty()) { std::fprintf(stderr,"assemble: %s\n",err.c_str()); return 2; }
    const std::string mode=argc>7 ? argv[7] : "";
    const bool moving=!mode.empty();
    if (moving && (fleet || (mode!="impact" && mode!="intact"))) {
        std::fprintf(stderr,"impact|intact requires a single vehicle\n"); return 2;
    }
    ImpactTest impact;
    vg::Part all;
    if (moving) {
        if (!impact.prepare(mesh,all)) { std::fprintf(stderr,"could not prepare a door and its side window\n"); return 2; }
    } else all=vg::flatten(mesh,true);
    if (fleet) {
        // A static 4 x 3 test lot: all twelve benchmark designs share one pair
        // of vertex and index buffers. No instancing or occlusion culling.
        auto park = [](vg::Part& part, int i) {
            for (auto& v : part.verts) {
                v.pos[0] += (i % 4 - 1.5f) * 3.8f;
                v.pos[2] += (1 - i / 4) * 6.25f;
            }
        };
        park(all, 0);
        all.verts.reserve(all.verts.size() * 12);
        all.indices.reserve(all.indices.size() * 12);
        for (int i=1; i<12; ++i) {
            const auto car = vg::assemble(*kit, vg::designSpec(*kit,12+i), go);
            if (car.parts.empty() || !err.empty()) { std::fprintf(stderr,"car %d: %s\n",i,err.c_str()); return 2; }
            auto next = vg::flatten(car,true);
            park(next,i);
            for (auto sm : next.submeshes) {
                sm.firstIndex += uint32_t(all.indices.size());
                sm.material += int(mesh.materials.size());
                all.submeshes.push_back(sm);
            }
            for (auto index : next.indices) all.indices.push_back(index + uint32_t(all.verts.size()));
            all.verts.insert(all.verts.end(),next.verts.begin(),next.verts.end());
            mesh.materials.insert(mesh.materials.end(),car.materials.begin(),car.materials.end());
        }
    }
    std::printf("%s: %zu vertices, %zu triangles, %zu materials\n", fleet ? "12 cars" : spec.name, all.verts.size(), all.indices.size() / 3, mesh.materials.size());

    // How open every vertex is to the sky (core/vk_trace.h): keeps reflections of the studio out of grilles, arches and gaps. A game bakes it once per car.
    std::vector<uint8_t> open(all.verts.size()*4, 128);
    for (size_t i=0;i<open.size();i+=4) open[i]=255;
    if (!moving && !std::getenv("NO_OPENNESS")) {
        const auto t=Clock::now(); vg::VehicleMesh one; one.materials=mesh.materials; one.parts.push_back(all);
        open=std::move(vg::carOpenness(one).parts[0]);
        std::printf("openness %.0f ms\n",std::chrono::duration<double,std::milli>(Clock::now()-t).count());
    }

    const unsigned lights = argc>6 ? unsigned(std::strtoul(argv[6],nullptr,0)) : vg::MF_LIGHT_DRL | vg::MF_LIGHT_TAIL;
    const int frames = argc>5 ? std::clamp(std::atoi(argv[5]),1,100000) : 1;
    std::printf("LOD%d build+flatten %.2f ms\n",go.lod,std::chrono::duration<double,std::milli>(Clock::now()-start).count());

    // ---- 2. Vulkan (instance, device, queue)
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO}; app.pApplicationName = "vehgen sample"; app.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ici.pApplicationInfo = &app;
    VkInstance inst; VK(vkCreateInstance(&ici, nullptr, &inst));
    uint32_t n = 0; vkEnumeratePhysicalDevices(inst, &n, nullptr);
    if (!n) { std::fprintf(stderr, "no Vulkan device\n"); return 1; }
    std::vector<VkPhysicalDevice> pds(n); vkEnumeratePhysicalDevices(inst, &n, pds.data());
    gPhys = pds[0];
    for (auto pd : pds) { VkPhysicalDeviceProperties pp; vkGetPhysicalDeviceProperties(pd, &pp); if (pp.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) gPhys = pd; }
    VkPhysicalDeviceProperties props; vkGetPhysicalDeviceProperties(gPhys, &props);
    std::printf("GPU: %s\n", props.deviceName);
    uint32_t qn = 0; vkGetPhysicalDeviceQueueFamilyProperties(gPhys, &qn, nullptr);
    std::vector<VkQueueFamilyProperties> qf(qn); vkGetPhysicalDeviceQueueFamilyProperties(gPhys, &qn, qf.data());
    uint32_t qfi = 0; while (qfi < qn && !(qf[qfi].queueFlags & VK_QUEUE_GRAPHICS_BIT)) ++qfi;
    if (qfi == qn) { std::fprintf(stderr,"no graphics queue\n"); return 1; }
    float prio = 1;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO}; qci.queueFamilyIndex = qfi; qci.queueCount = 1; qci.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci;
    VK(vkCreateDevice(gPhys, &dci, nullptr, &gDev));
    VkQueue queue; vkGetDeviceQueue(gDev, qfi, 0, &queue);

    // ---- 3. Stage once. Keeping dense vehicle geometry in host memory can make
    // the PCIe transfer the limiting cost of every subsequent frame.
    const auto uploadStart = Clock::now();
    const VkDeviceSize vbBytes = all.verts.size() * sizeof(vg::Vertex);
    const VkDeviceSize ibBytes = all.indices.size() * sizeof(uint32_t);
    Buf srcV = makeBuffer(vbBytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,all.verts.data());
    Buf srcO = makeBuffer(open.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,open.data());
    Buf srcI = makeBuffer(ibBytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,all.indices.data());
    Buf vb = makeBuffer(vbBytes,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,nullptr,true);
    Buf ob = makeBuffer(open.size(),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,nullptr,true);
    Buf ib = makeBuffer(ibBytes,VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,nullptr,true);
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; cpi.queueFamilyIndex = qfi;
    VkCommandPool pool; VK(vkCreateCommandPool(gDev, &cpi, nullptr, &pool));
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; cai.commandPool = pool; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount = 1;
    VkCommandBuffer cmd; VK(vkAllocateCommandBuffers(gDev, &cai, &cmd));
    VkCommandBufferBeginInfo bbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence done; VK(vkCreateFence(gDev,&fci,nullptr,&done));
    VK(vkBeginCommandBuffer(cmd,&bbi));
    VkBufferCopy vCopy{0,0,vbBytes}, iCopy{0,0,ibBytes}, oCopy{0,0,open.size()};
    vkCmdCopyBuffer(cmd,srcV.b,vb.b,1,&vCopy);
    vkCmdCopyBuffer(cmd,srcI.b,ib.b,1,&iCopy);
    vkCmdCopyBuffer(cmd,srcO.b,ob.b,1,&oCopy);
    VkMemoryBarrier ready{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    ready.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    ready.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,0,
                         1,&ready,0,nullptr,0,nullptr);
    VK(vkEndCommandBuffer(cmd));
    VkSubmitInfo upload{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    upload.commandBufferCount=1; upload.pCommandBuffers=&cmd;
    VK(vkQueueSubmit(queue,1,&upload,done));
    VK(vkWaitForFences(gDev,1,&done,VK_TRUE,UINT64_MAX));
    for (auto x : {srcV,srcI,srcO}) { vkDestroyBuffer(gDev,x.b,nullptr); vkFreeMemory(gDev,x.m,nullptr); }
    std::printf("resident %.2f MiB, stage+upload %.2f ms\n", double(vbBytes+ibBytes+open.size())/1048576.,
        std::chrono::duration<double,std::milli>(Clock::now()-uploadStart).count());
    all.verts.clear(); all.verts.shrink_to_fit();
    all.indices.clear(); all.indices.shrink_to_fit();

    // ---- 4. off-screen targets, render pass, pipelines
    const uint32_t W = fleet ? 1920 : 1280, H = fleet ? 1080 : 720;
    Img color = makeImage(W, H, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    const auto supported = props.limits.framebufferColorSampleCounts & props.limits.framebufferDepthSampleCounts;
    const bool aa = (supported & VK_SAMPLE_COUNT_4_BIT) != 0;
    const auto samples = aa ? VK_SAMPLE_COUNT_4_BIT : VK_SAMPLE_COUNT_1_BIT;
    std::printf("MSAA %dx\n", int(samples));
    Img multi{};
    if (aa) multi = makeImage(W,H,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,VK_IMAGE_ASPECT_COLOR_BIT,samples);
    Img depth = makeImage(W, H, VK_FORMAT_D32_SFLOAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, samples);
    VkAttachmentDescription att[3]{};
    att[0].format = VK_FORMAT_R8G8B8A8_UNORM; att[0].samples = VK_SAMPLE_COUNT_1_BIT; att[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE; att[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; att[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; att[0].finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    att[1].format = VK_FORMAT_D32_SFLOAT; att[1].samples = VK_SAMPLE_COUNT_1_BIT; att[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE; att[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; att[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; att[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference cref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, dref{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{}; sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; sp.colorAttachmentCount = 1; sp.pColorAttachments = &cref; sp.pDepthStencilAttachment = &dref;
    VkAttachmentReference resolve{2,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    if (aa) {
        att[2] = att[0]; att[2].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        att[0].samples = att[1].samples = samples;
        att[0].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        att[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        sp.pResolveAttachments = &resolve;
    }
    VkRenderPassCreateInfo rpi{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO}; rpi.attachmentCount = aa ? 3 : 2; rpi.pAttachments = att; rpi.subpassCount = 1; rpi.pSubpasses = &sp;
    VkSubpassDependency dep{};
    dep.srcSubpass=0; dep.dstSubpass=VK_SUBPASS_EXTERNAL;
    dep.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstStageMask=VK_PIPELINE_STAGE_TRANSFER_BIT;
    dep.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    rpi.dependencyCount=1; rpi.pDependencies=&dep;
    VkRenderPass rp; VK(vkCreateRenderPass(gDev, &rpi, nullptr, &rp));
    VkImageView views[3] = {aa ? multi.v : color.v, depth.v, color.v};
    VkFramebufferCreateInfo fbi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO}; fbi.renderPass = rp; fbi.attachmentCount = rpi.attachmentCount; fbi.pAttachments = views; fbi.width = W; fbi.height = H; fbi.layers = 1;
    VkFramebuffer fb; VK(vkCreateFramebuffer(gDev, &fbi, nullptr, &fb));

    struct PC { float viewProj[16]; float base[4]; float params[4]; float cam[4]; float light[4]; };
    static_assert(sizeof(PC) <= 128);
    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PC)};
    VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pli.pushConstantRangeCount = 1; pli.pPushConstantRanges = &pcr;
    VkPipelineLayout layout; VK(vkCreatePipelineLayout(gDev, &pli, nullptr, &layout));
    VkShaderModule vs = moving ? shader(k_vehicle_moving,sizeof(k_vehicle_moving)) : shader(k_vehicle_vert, sizeof(k_vehicle_vert));
    VkShaderModule fs = shader(k_vehicle_frag, sizeof(k_vehicle_frag));
    VkPipelineShaderStageCreateInfo st[2]{};
    st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vs; st[0].pName = "main";
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fs; st[1].pName = "main";
    Buf instances{};
    void* mapped=nullptr;
    const size_t poseBytes=impact.poses.size()*sizeof(ImpactTest::Pose);
    if (moving) {
        instances=makeBuffer(poseBytes,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,nullptr);
        VK(vkMapMemory(gDev,instances.m,0,poseBytes,0,&mapped));
    }
    VkVertexInputBindingDescription bindings[]={{0,sizeof(vg::Vertex),VK_VERTEX_INPUT_RATE_VERTEX},
        {2,4,VK_VERTEX_INPUT_RATE_VERTEX},{1,sizeof(ImpactTest::Pose),VK_VERTEX_INPUT_RATE_INSTANCE}};
    VkVertexInputAttributeDescription attrs[] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 24}, {6,2,VK_FORMAT_R8G8B8A8_UNORM,0},
        {3,1,VK_FORMAT_R32G32B32A32_SFLOAT,0},{4,1,VK_FORMAT_R32G32B32A32_SFLOAT,16},{5,1,VK_FORMAT_R32G32B32A32_SFLOAT,32}};
    VkPipelineVertexInputStateCreateInfo vin{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vin.vertexBindingDescriptionCount = moving?3:2; vin.pVertexBindingDescriptions = bindings;
    vin.vertexAttributeDescriptionCount = moving?7:4; vin.pVertexAttributeDescriptions = attrs;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport vp{0, 0, float(W), float(H), 0, 1}; VkRect2D sc{{0, 0}, {W, H}};
    VkPipelineViewportStateCreateInfo vps{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vps.viewportCount = 1; vps.pViewports = &vp; vps.scissorCount = 1; vps.pScissors = &sc;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = samples;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = VK_TRUE; ds.depthWriteEnable = VK_TRUE; ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState cb{}; cb.colorWriteMask = 0xF;
    VkPipelineColorBlendStateCreateInfo cbs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cbs.attachmentCount = 1; cbs.pAttachments = &cb;
    VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    gp.stageCount = 2; gp.pStages = st; gp.pVertexInputState = &vin; gp.pInputAssemblyState = &ia; gp.pViewportState = &vps;
    gp.pRasterizationState = &rs; gp.pMultisampleState = &ms; gp.pDepthStencilState = &ds; gp.pColorBlendState = &cbs; gp.layout = layout; gp.renderPass = rp;
    VkPipeline opaque, glassDepth, blend;
    VK(vkCreateGraphicsPipelines(gDev, VK_NULL_HANDLE, 1, &gp, nullptr, &opaque));
    // glass, step 1: depth only. Step 2 then colours only the nearest pane (depth test <=),
    // so overlapping panes (a door window under the pillar, both faces of a thick pane) do not
    // blend in triangle order, which flickers from triangle to triangle.
    cb.colorWriteMask = 0;
    VK(vkCreateGraphicsPipelines(gDev, VK_NULL_HANDLE, 1, &gp, nullptr, &glassDepth));
    cb.colorWriteMask = 0xF;
    cb.blendEnable = VK_TRUE; cb.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; cb.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cb.colorBlendOp = VK_BLEND_OP_ADD; cb.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cb.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; cb.alphaBlendOp = VK_BLEND_OP_ADD;
    ds.depthWriteEnable = VK_FALSE;
    VK(vkCreateGraphicsPipelines(gDev, VK_NULL_HANDLE, 1, &gp, nullptr, &blend));

    Buf rb = makeBuffer(VkDeviceSize(W) * H * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, nullptr);
    // Serial CPU-to-fence timing includes command recording and actual execution.
    // The render targets and vehicle are resident. Read back only the final image,
    // in a separate unmeasured frame. No presentation, traffic or game simulation.
    std::vector<double> times; times.reserve(frames);
    struct SlowFrame { int frame,phase; double record,submit,wait; };
    std::vector<SlowFrame> slow;
    slow.reserve(frames);
    struct Draw : vg::Submesh { unsigned pose; };
    std::vector<Draw> passes[5];
    for (size_t i=0; i<all.submeshes.size(); ++i) {
        Draw sm{all.submeshes[i], moving ? impact.drawPose[i] : 0u};
        const auto& m = mesh.materials[sm.material];
        if (!(m.flags & vg::MF_TRANSPARENT)) passes[0].push_back(sm);
        else {
            const int depthPass = (m.name=="Glass_Projector" || m.name=="Glass_Crystal") ? 1 : 3;
            passes[depthPass].push_back(sm);
            passes[depthPass+1].push_back(sm);
        }
    }
    const int warmup = frames>1 ? 24 : 0;
    double maxHitMs=0;
    int measuredReleases=0;
    for (int frame=-warmup;frame<=frames;++frame) {
        const bool capture=frame==frames;
        const int phase=(mode=="impact" && frame>=0) ? frame%ImpactTest::cycle : 0;
        if (capture && moving) {
            // Separate validation image, even for runs shorter than a full cycle.
            measuredReleases=impact.releases;
            impact.step(0);
            if (mode=="impact" && !impact.step(ImpactTest::hit)) return 3;
        }
        const auto tick=Clock::now();
        if (moving) {
            // The previous fence completed before this mapped slot is reused.
            if (!impact.step(capture && mode=="impact" ? ImpactTest::hit+24 : phase)) return 3;
            std::memcpy(mapped,impact.poses.data(),poseBytes);
        }
        VK(vkResetCommandPool(gDev,pool,0));
        VK(vkResetFences(gDev,1,&done));
        // One orbit, ending on the same front three-quarter view as a single shot.
        float eye[3] = {-5.2f, 1.7f, 6.2f}, tgt[3] = {0, 0.55f, 0};
        const float angle=6.283185307f*float(capture ? 0 : frame+1-frames)/float(frames);
        eye[0]=-5.2f*std::cos(angle)+6.2f*std::sin(angle);
        eye[2]= 5.2f*std::sin(angle)+6.2f*std::cos(angle);
        if (moving) {
            eye[0]=-5.7f; eye[1]=2.25f; eye[2]=4.35f;
            tgt[0]=-0.20f; tgt[1]=0.69f;
        }
        if (fleet) {
            eye[0] = 26.5f * std::sin(angle - 0.38f);
            eye[1] = 14.5f;
            eye[2] = 26.5f * std::cos(angle - 0.38f);
        }
        float f[3] = {tgt[0] - eye[0], tgt[1] - eye[1], tgt[2] - eye[2]};
        float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); for (float& x : f) x /= fl;
        float s[3] = {f[1] * 0 - f[2] * 1, f[2] * 0 - f[0] * 0, f[0] * 1 - f[1] * 0};
        float sl = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]); for (float& x : s) x /= sl;
        float u[3] = {s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0]};
        float view[16] = {s[0], u[0], -f[0], 0, s[1], u[1], -f[1], 0, s[2], u[2], -f[2], 0,
                          -(s[0] * eye[0] + s[1] * eye[1] + s[2] * eye[2]), -(u[0] * eye[0] + u[1] * eye[1] + u[2] * eye[2]), f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2], 1};
        float t = 1.f / std::tan(0.5f * 32.f * 3.14159f / 180.f), zn = 0.1f, zf = 100.f;
        float proj[16] = {t * H / W, 0, 0, 0, 0, t, 0, 0, 0, 0, zf / (zn - zf), -1, 0, 0, zn * zf / (zn - zf), 0};   // Vulkan depth 0..1
        PC pc{}; mul(proj, view, pc.viewProj);
        pc.cam[0] = eye[0]; pc.cam[1] = eye[1]; pc.cam[2] = eye[2];

        VK(vkBeginCommandBuffer(cmd, &bbi));
        VkClearValue clr[2]; clr[0].color = {{0.06f, 0.062f, 0.068f, 1}}; clr[1].depthStencil = {1, 0};
        VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO}; rbi.renderPass = rp; rbi.framebuffer = fb; rbi.renderArea = sc; rbi.clearValueCount = 2; rbi.pClearValues = clr;
        vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
        VkDeviceSize off = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &vb.b, &off);
        vkCmdBindVertexBuffers(cmd, 2, 1, &ob.b, &off);
        if (moving) vkCmdBindVertexBuffers(cmd,1,1,&instances.b,&off);
        vkCmdBindIndexBuffer(cmd, ib.b, 0, VK_INDEX_TYPE_UINT32);
        // Studio backdrop. Supply a world-space camera ray basis and the car footprint.
        PC studio = pc; studio.cam[3] = -1;
        for(int k=0;k<3;++k) {
            studio.viewProj[k] = s[k] * W / (H*t);
            studio.viewProj[4+k] = -u[k] / t;
            studio.viewProj[8+k] = f[k];
        }
        studio.base[0] = 0.45f*(mesh.bmax[0]-mesh.bmin[0]);
        studio.base[1] = 0.48f*(mesh.bmax[2]-mesh.bmin[2]);
        studio.base[2] = 0.50f*(mesh.bmax[2]+mesh.bmin[2]);
        studio.params[0] = std::abs(mesh.wheels[0].pos[0]); studio.params[1] = mesh.wheels[0].pos[2];
        studio.params[2] = std::abs(mesh.wheels[2].pos[0]); studio.params[3] = mesh.wheels[2].pos[2];
        if (fleet) {
            studio.base[0]=1.f; studio.base[1]=2.22f; studio.base[2]=0.f;
            studio.light[0]=3.8f; studio.light[1]=6.25f;
        }
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,opaque);
        vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(PC),&studio);
        vkCmdDraw(cmd,3,1,0,0);
        for (int pass = 0; pass < 5; ++pass) {   // opaque, then depth and colour for optics, then covers
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pass == 0 ? opaque : (pass%2 ? glassDepth : blend));
            for (auto& sm : passes[pass]) {
                if (moving && !impact.visible(sm.pose)) continue;
                const vg::Material& m = mesh.materials[sm.material];
                const bool tr = pass != 0, optic = pass==1 || pass==2;
                pc.base[0] = m.base[0]; pc.base[1] = m.base[1]; pc.base[2] = m.base[2]; pc.base[3] = tr ? m.opacity : 1.f;
                pc.params[0] = m.metallic; pc.params[1] = m.roughness; pc.params[2] = m.clearcoat;
                pc.params[3] = m.clearcoatRoughness;
                pc.cam[3] = optic ? 2.f : tr ? 1.f : 0.f;
                for (int k=0;k<3;++k) pc.light[k] = m.emissive[k];
                const unsigned active = m.flags & lights;
                const float gain = (active & vg::MF_LIGHT_BRAKE) ? 10.f :
                                   (active & (vg::MF_LIGHT_HEAD|vg::MF_LIGHT_REVERSE|vg::MF_LIGHT_INDICATOR)) ? 7.f : 1.f;
                pc.light[3] = active ? gain * m.emissiveStrength : 0.f;
                vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PC), &pc);
                vkCmdDrawIndexed(cmd, sm.indexCount, 1, sm.firstIndex, 0, sm.pose);
            }
        }
        vkCmdEndRenderPass(cmd);
        if (capture) {
            VkBufferImageCopy cp{}; cp.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; cp.imageExtent = {W, H, 1};
            vkCmdCopyImageToBuffer(cmd, color.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.b, 1, &cp);
        }
        VK(vkEndCommandBuffer(cmd));
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.commandBufferCount = 1; si.pCommandBuffers = &cmd;
        const auto recorded=Clock::now();
        VK(vkQueueSubmit(queue, 1, &si, done));
        const auto submitted=Clock::now();
        VK(vkWaitForFences(gDev,1,&done,VK_TRUE,UINT64_MAX));
        if(frame>=0 && !capture) {
            const auto finished=Clock::now();
            auto ms=[](Clock::duration elapsed){return std::chrono::duration<double,std::milli>(elapsed).count();};
            times.push_back(ms(finished-tick));
            if (times.back()>1000./60)
                slow.push_back({frame,moving?phase:-1,ms(recorded-tick),ms(submitted-recorded),ms(finished-submitted)});
            if (phase==ImpactTest::hit) maxHitMs=std::max(times.back(),maxHitMs);
        }
    }
    if (moving) {
        std::printf("measured releases %d, max release frame %.3f ms\n",measuredReleases,maxHitMs);
        const int expected=mode=="impact" ? frames/ImpactTest::cycle+int(frames%ImpactTest::cycle>ImpactTest::hit) : 0;
        if (measuredReleases!=expected) return 3;
        vkUnmapMemory(gDev,instances.m);
        vkDestroyBuffer(gDev,instances.b,nullptr); vkFreeMemory(gDev,instances.m,nullptr);
    }
    // Do not let console I/O affect subsequent frames. Wall times include
    // OS preemption, so the fence interval is not a pure GPU time.
    for (auto& s:slow)
        std::printf("slow frame %d phase %d CPU wall ms record %.3f submit %.3f wait %.3f\n",
                    s.frame,s.phase,s.record,s.submit,s.wait);
    std::sort(times.begin(),times.end());
    auto pct=[&](int q){return times[(times.size()*q+99)/100-1];};
    std::printf("%ux%u frames %d CPU+GPU ms p50 %.3f p95 %.3f p99 %.3f max %.3f over16.67 %zu\n",
        W,H,frames,pct(50),pct(95),pct(99),times.back(),size_t(times.end()-std::upper_bound(times.begin(),times.end(),1000./60)));
    void* px; VK(vkMapMemory(gDev, rb.m, 0, VK_WHOLE_SIZE, 0, &px));
    const int written=stbi_write_png(outPath, int(W), int(H), 4, px, int(W) * 4);
    vkUnmapMemory(gDev, rb.m);
    std::printf("%s %s\n", written?"wrote":"failed to write",outPath);
    vkDestroyFence(gDev,done,nullptr);
    vkDestroyCommandPool(gDev,pool,nullptr);
    for (auto pipeline:{opaque,glassDepth,blend}) vkDestroyPipeline(gDev,pipeline,nullptr);
    vkDestroyShaderModule(gDev,vs,nullptr);
    vkDestroyShaderModule(gDev,fs,nullptr);
    vkDestroyPipelineLayout(gDev,layout,nullptr);
    vkDestroyFramebuffer(gDev,fb,nullptr);
    vkDestroyRenderPass(gDev,rp,nullptr);
    for(auto x:{vb,ib,ob,rb}) { vkDestroyBuffer(gDev,x.b,nullptr); vkFreeMemory(gDev,x.m,nullptr); }
    for(auto x:{color,depth,multi}) {
        if (!x.i) continue;
        vkDestroyImageView(gDev,x.v,nullptr);
        vkDestroyImage(gDev,x.i,nullptr);
        vkFreeMemory(gDev,x.m,nullptr);
    }
    vkDestroyDevice(gDev, nullptr);
    vkDestroyInstance(inst, nullptr);
    return written ? 0 : 1;
}
