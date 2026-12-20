// vgcli - command line: generate presets / .vveh files, print stats, export
#include "../core/vehgen.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
using namespace vg;
int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: vgcli <preset#|file.vveh> [lod] [outbase]\n"); for (int i = 0; i < presetCount(); ++i) std::printf("  %d %s\n", i, presetName(i)); return 0; }
    Spec s; std::string a = argv[1];
    if (a.size() > 5 && a.substr(a.size() - 5) == ".vveh") { std::string e; if (!loadSpecFile(a.c_str(), s, &e)) { std::printf("err %s\n", e.c_str()); return 1; } }
    else s = preset(std::atoi(a.c_str()));
    GenOptions o; o.lod = argc > 2 ? std::atoi(argv[2]) : 0;
    auto t0 = std::chrono::high_resolution_clock::now();
    VehicleMesh m = generate(s, o);
    auto t1 = std::chrono::high_resolution_clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    auto vv = saveSpec(s);
    std::printf("%s lod%d: %.1f ms, %zu tris, %zu verts, parts %zu, vveh %zu bytes\n", s.name, o.lod, ms, m.triangleCount(), m.vertexCount(), m.parts.size(), vv.size());
    for (auto& p : m.parts) std::printf("   %-18s %7zu tris\n", p.name.c_str(), p.indices.size() / 3);
    if (argc > 3) {
        std::string b = argv[3];
        saveSpecFile(s, (b + ".vveh").c_str());
        auto vm = bakeVMesh(m);
        FILE* f = std::fopen((b + ".vmesh").c_str(), "wb"); std::fwrite(vm.data(), 1, vm.size(), f); std::fclose(f);
        writeGLB(m, (b + ".glb").c_str());
        VehicleMesh back; std::string e;
        bool ok = loadVMesh(vm.data(), vm.size(), back, &e);
        std::printf("vmesh %zu bytes, reload %s (%zu tris)\n", vm.size(), ok ? "ok" : e.c_str(), back.triangleCount());
    }
    return 0;
}
