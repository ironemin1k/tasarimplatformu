// vulkan_sample.cpp - minimal, headless Vulkan integration of vehgen.
//
//   vulkan_sample <valtorre.vkit> <araç.vveh | gövde#> [çıktı.png] [lod]
//
// What it shows (everything your engine needs):
//   1. load the shared part library once         -> vg::loadKitFile (keep the shared_ptr for the whole game)
//   2. read a ~44 byte .vveh recipe              -> vg::loadSpecFile
//   3. assemble the car at the LOD you want      -> vg::assemble (a few ms)
//   4. flatten to one vertex/index buffer         -> vg::flatten (or keep vg::Part list for doors/hood/trunk)
//   5. upload to VkBuffers and draw per material  -> submeshes + vg::Material (PBR values)
// The image is rendered off-screen and written to PNG, so it runs without a window.
#include "../core/vehgen.h"
#include "shaders_spv.h"
#include <vulkan/vulkan.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#include <cmath>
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
static Buf makeBuffer(VkDeviceSize size, VkBufferUsageFlags usage, const void* data) {
    Buf r;
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size = size; bi.usage = usage;
    VK(vkCreateBuffer(gDev, &bi, nullptr, &r.b));
    VkMemoryRequirements mr; vkGetBufferMemoryRequirements(gDev, r.b, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ai.allocationSize = mr.size;
    ai.memoryTypeIndex = findMem(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VK(vkAllocateMemory(gDev, &ai, nullptr, &r.m));
    VK(vkBindBufferMemory(gDev, r.b, r.m, 0));
    if (data) { void* p; VK(vkMapMemory(gDev, r.m, 0, size, 0, &p)); std::memcpy(p, data, size_t(size)); vkUnmapMemory(gDev, r.m); }
    return r;
}
struct Img { VkImage i; VkDeviceMemory m; VkImageView v; };
static Img makeImage(uint32_t w, uint32_t h, VkFormat f, VkImageUsageFlags usage, VkImageAspectFlags aspect) {
    Img r;
    VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ii.imageType = VK_IMAGE_TYPE_2D; ii.format = f; ii.extent = {w, h, 1}; ii.mipLevels = 1; ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT; ii.tiling = VK_IMAGE_TILING_OPTIMAL; ii.usage = usage;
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
    if (in.size() > 5 && in.substr(in.size() - 5) == ".vveh") {
        if (!vg::loadSpecFile(in.c_str(), spec, &err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    } else spec = vg::factorySpec(*kit, std::atoi(in.c_str()));
    const char* outPath = argc > 3 ? argv[3] : "vulkan_sample.png";
    vg::GenOptions go; go.lod = argc > 4 ? std::atoi(argv[4]) : 1;
    vg::VehicleMesh mesh = vg::assemble(*kit, spec, go);
    vg::Part all = vg::flatten(mesh, true);
    std::printf("%s: %zu vertices, %zu triangles, %zu materials\n", spec.name, all.verts.size(), all.indices.size() / 3, all.submeshes.size());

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
    float prio = 1;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO}; qci.queueFamilyIndex = qfi; qci.queueCount = 1; qci.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci;
    VK(vkCreateDevice(gPhys, &dci, nullptr, &gDev));
    VkQueue queue; vkGetDeviceQueue(gDev, qfi, 0, &queue);

    // ---- 3. buffers straight from the vehgen output (vg::Vertex = pos3 nrm3 uv2, 32 bytes)
    Buf vb = makeBuffer(all.verts.size() * sizeof(vg::Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, all.verts.data());
    Buf ib = makeBuffer(all.indices.size() * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, all.indices.data());

    // ---- 4. off-screen targets, render pass, pipelines
    const uint32_t W = 1280, H = 720;
    Img color = makeImage(W, H, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    Img depth = makeImage(W, H, VK_FORMAT_D32_SFLOAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
    VkAttachmentDescription att[2]{};
    att[0].format = VK_FORMAT_R8G8B8A8_UNORM; att[0].samples = VK_SAMPLE_COUNT_1_BIT; att[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE; att[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; att[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; att[0].finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    att[1].format = VK_FORMAT_D32_SFLOAT; att[1].samples = VK_SAMPLE_COUNT_1_BIT; att[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE; att[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; att[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; att[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference cref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, dref{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{}; sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; sp.colorAttachmentCount = 1; sp.pColorAttachments = &cref; sp.pDepthStencilAttachment = &dref;
    VkRenderPassCreateInfo rpi{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO}; rpi.attachmentCount = 2; rpi.pAttachments = att; rpi.subpassCount = 1; rpi.pSubpasses = &sp;
    VkRenderPass rp; VK(vkCreateRenderPass(gDev, &rpi, nullptr, &rp));
    VkImageView views[2] = {color.v, depth.v};
    VkFramebufferCreateInfo fbi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO}; fbi.renderPass = rp; fbi.attachmentCount = 2; fbi.pAttachments = views; fbi.width = W; fbi.height = H; fbi.layers = 1;
    VkFramebuffer fb; VK(vkCreateFramebuffer(gDev, &fbi, nullptr, &fb));

    struct PC { float viewProj[16]; float base[4]; float params[4]; float cam[4]; };
    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PC)};
    VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pli.pushConstantRangeCount = 1; pli.pPushConstantRanges = &pcr;
    VkPipelineLayout layout; VK(vkCreatePipelineLayout(gDev, &pli, nullptr, &layout));
    VkShaderModule vs = shader(k_vehicle_vert, sizeof(k_vehicle_vert)), fs = shader(k_vehicle_frag, sizeof(k_vehicle_frag));
    VkPipelineShaderStageCreateInfo st[2]{};
    st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vs; st[0].pName = "main";
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fs; st[1].pName = "main";
    VkVertexInputBindingDescription bind{0, sizeof(vg::Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attrs[3] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 24}};
    VkPipelineVertexInputStateCreateInfo vin{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vin.vertexBindingDescriptionCount = 1; vin.pVertexBindingDescriptions = &bind; vin.vertexAttributeDescriptionCount = 3; vin.pVertexAttributeDescriptions = attrs;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport vp{0, 0, float(W), float(H), 0, 1}; VkRect2D sc{{0, 0}, {W, H}};
    VkPipelineViewportStateCreateInfo vps{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vps.viewportCount = 1; vps.pViewports = &vp; vps.scissorCount = 1; vps.pScissors = &sc;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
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

    // ---- 5. camera (front 3/4)
    float eye[3] = {-5.2f, 1.7f, 6.2f}, tgt[3] = {0, 0.55f, 0};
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

    // ---- 6. record: draw opaque submeshes, then transparent ones (glass, lenses), nearest pane only
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; cpi.queueFamilyIndex = qfi;
    VkCommandPool pool; VK(vkCreateCommandPool(gDev, &cpi, nullptr, &pool));
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; cai.commandPool = pool; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount = 1;
    VkCommandBuffer cmd; VK(vkAllocateCommandBuffers(gDev, &cai, &cmd));
    VkCommandBufferBeginInfo bbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    VK(vkBeginCommandBuffer(cmd, &bbi));
    VkClearValue clr[2]; clr[0].color = {{0.06f, 0.062f, 0.068f, 1}}; clr[1].depthStencil = {1, 0};
    VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO}; rbi.renderPass = rp; rbi.framebuffer = fb; rbi.renderArea = sc; rbi.clearValueCount = 2; rbi.pClearValues = clr;
    vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
    VkDeviceSize off = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &vb.b, &off);
    vkCmdBindIndexBuffer(cmd, ib.b, 0, VK_INDEX_TYPE_UINT32);
    for (int pass = 0; pass < 3; ++pass) {   // opaque, glass depth, glass colour
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pass == 0 ? opaque : (pass == 1 ? glassDepth : blend));
        for (auto& sm : all.submeshes) {
            const vg::Material& m = mesh.materials[sm.material];
            bool tr = (m.flags & vg::MF_TRANSPARENT) != 0;
            if (tr != (pass >= 1)) continue;
            pc.base[0] = m.base[0]; pc.base[1] = m.base[1]; pc.base[2] = m.base[2]; pc.base[3] = tr ? m.opacity : 1.f;
            pc.params[0] = m.metallic; pc.params[1] = m.roughness; pc.params[2] = m.clearcoat;
            pc.params[3] = (m.flags & (vg::MF_LIGHT_DRL | vg::MF_LIGHT_TAIL)) ? 1.f : 0.f;   // daytime lights on
            vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PC), &pc);
            vkCmdDrawIndexed(cmd, sm.indexCount, 1, sm.firstIndex, 0, 0);
        }
    }
    vkCmdEndRenderPass(cmd);
    Buf rb = makeBuffer(VkDeviceSize(W) * H * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, nullptr);
    VkBufferImageCopy cp{}; cp.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; cp.imageExtent = {W, H, 1};
    vkCmdCopyImageToBuffer(cmd, color.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.b, 1, &cp);
    VK(vkEndCommandBuffer(cmd));
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.commandBufferCount = 1; si.pCommandBuffers = &cmd;
    VK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
    VK(vkQueueWaitIdle(queue));
    void* px; VK(vkMapMemory(gDev, rb.m, 0, VK_WHOLE_SIZE, 0, &px));
    stbi_write_png(outPath, int(W), int(H), 4, px, int(W) * 4);
    vkUnmapMemory(gDev, rb.m);
    std::printf("wrote %s\n", outPath);
    vkDeviceWaitIdle(gDev);
    vkDestroyDevice(gDev, nullptr);
    vkDestroyInstance(inst, nullptr);
    return 0;
}
