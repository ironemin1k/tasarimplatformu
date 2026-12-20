// shot - headless renders of presets (for docs / testing)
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
    // shot <preset|file.vveh> <out.png> [yaw pitch dist env lights doors w h lod]
    if (argc < 3) return 1;
    glfwInit();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3); glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* win = glfwCreateWindow(64, 64, "shot", nullptr, nullptr);
    if (!win) { std::printf("no window\n"); return 1; }
    glfwMakeContextCurrent(win);
    vglLoad((void* (*)(const char*))glfwGetProcAddress);
    Renderer r; std::string err;
    if (!r.init(&err)) { std::printf("init failed: %s\n", err.c_str()); return 1; }
    Spec s; std::string a = argv[1];
    if (a.find(".vveh") != std::string::npos) loadSpecFile(a.c_str(), s); else s = preset(std::atoi(a.c_str()));
    Camera cam; RenderSettings rs;
    if (argc > 3) cam.yaw = std::atof(argv[3]);
    if (argc > 4) cam.pitch = std::atof(argv[4]);
    if (argc > 5) cam.dist = std::atof(argv[5]);
    if (argc > 6) rs.env = std::atoi(argv[6]);
    if (argc > 7) rs.lightsOn = std::atoi(argv[7]) != 0;
    if (argc > 8) { float o = std::atof(argv[8]); rs.doors = rs.hood = rs.trunk = o; }
    int W = argc > 9 ? std::atoi(argv[9]) : 1280, H = argc > 10 ? std::atoi(argv[10]) : 720;
    GenOptions go; go.lod = argc > 11 ? std::atoi(argv[11]) : 0;
    if (argc > 12) { cam.target[0] = std::atof(argv[12]); cam.target[1] = std::atof(argv[13]); cam.target[2] = std::atof(argv[14]); }
    VehicleMesh m = generate(s, go);
    r.setVehicle(m);
    std::vector<unsigned char> px;
    r.renderToPixels(W, H, cam, rs, px);
    stbi_write_png(argv[2], W, H, 4, px.data(), W * 4);
    std::printf("wrote %s (%zu tris)\n", argv[2], m.triangleCount());
    return 0;
}
