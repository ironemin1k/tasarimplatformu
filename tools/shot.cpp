// shot - headless renders (docs / testing)
//   shot <kit.vkit> <body#|file.vveh> <out.png> [yaw pitch dist env lights doors w h lod tx ty tz fov]
#include "../editor/gl_loader.h"
#include "../editor/renderer.h"
#include <GLFW/glfw3.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace vg;
int main(int argc, char** argv) {
    if (argc < 4) return 1;
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("kit: %s\n", err.c_str()); return 1; }
    glfwInit();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3); glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* win = glfwCreateWindow(64, 64, "shot", nullptr, nullptr);
    if (!win) { std::printf("no window\n"); return 1; }
    glfwMakeContextCurrent(win);
    vglLoad((void* (*)(const char*))glfwGetProcAddress);
    Renderer r;
    if (!r.init(&err)) { std::printf("init failed: %s\n", err.c_str()); return 1; }
    Spec s; std::string a = argv[2];
    if (a.find(".vveh") != std::string::npos) { if (!loadSpecFile(a.c_str(), s, &err)) { std::printf("%s\n", err.c_str()); return 1; } }
    else s = factorySpec(*kit, std::atoi(a.c_str()));
    Camera cam; RenderSettings rs;
    if (argc > 4) cam.yaw = std::atof(argv[4]);
    if (argc > 5) cam.pitch = std::atof(argv[5]);
    if (argc > 6) cam.dist = std::atof(argv[6]);
    if (argc > 7) rs.env = std::atoi(argv[7]);
    if (argc > 8) rs.lightsOn = std::atoi(argv[8]) != 0;
    if (argc > 9) { float o = std::atof(argv[9]); rs.doors = rs.hood = rs.trunk = o; }
    int W = argc > 10 ? std::atoi(argv[10]) : 1280, H = argc > 11 ? std::atoi(argv[11]) : 720;
    GenOptions go; go.lod = argc > 12 ? std::atoi(argv[12]) : 0;
    if (argc > 15) { cam.target[0] = std::atof(argv[13]); cam.target[1] = std::atof(argv[14]); cam.target[2] = std::atof(argv[15]); }
    if (argc > 16) cam.fov = std::atof(argv[16]);
    if (getenv("SHOT_WIRE")) rs.wire = true;
    if (getenv("SHOT_NOREFL")) rs.floorReflection = false;
    VehicleMesh m = assemble(*kit, s, go);
    if (const char* dp = getenv("SHOT_DEBUG_PART")) {   // paint one part red to see where it is
        for (auto& p : m.parts) if (p.name == dp)
            for (auto& sm : p.submeshes) {
                Material mt = m.materials[sm.material];
                mt.base[0] = 0.8f; mt.base[1] = 0.02f; mt.base[2] = 0.02f; mt.flags &= ~uint32_t(MF_TRANSPARENT); mt.opacity = 1;
                if (getenv("SHOT_DEBUG_MAT") && mt.name.find(getenv("SHOT_DEBUG_MAT")) == std::string::npos) continue;
                m.materials.push_back(mt); sm.material = int(m.materials.size()) - 1;
            }
    }
    r.setVehicle(m);
    std::vector<unsigned char> px;
    r.renderToPixels(W, H, cam, rs, px);
    stbi_write_png(argv[3], W, H, 4, px.data(), W * 4);
    std::printf("wrote %s (%zu tris)\n", argv[3], m.triangleCount());
    return 0;
}
