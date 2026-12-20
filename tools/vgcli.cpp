// vgcli - command line: assemble cars from the kit, print stats, export
//   vgcli <kit.vkit>                         list bodies and wheels
//   vgcli <kit.vkit> <body#|file.vveh> [lod] [outbase]
#include "../core/vehgen.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
using namespace vg;
int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: vgcli <kit.vkit> [body#|file.vveh] [lod] [outbase]\n"); return 0; }
    std::string err;
    auto t0 = std::chrono::high_resolution_clock::now();
    auto kit = loadKitFile(argv[1], &err);
    auto t1 = std::chrono::high_resolution_clock::now();
    if (!kit) { std::printf("kit: %s\n", err.c_str()); return 1; }
    std::printf("kit %.2f MB, load %.0f ms, %d bodies, %d wheels\n", kitByteSize(*kit) / 1048576.0,
                std::chrono::duration<double, std::milli>(t1 - t0).count(), kitBodyCount(*kit), kitWheelCount(*kit));
    if (argc < 3) {
        for (int i = 0; i < kitBodyCount(*kit); ++i) std::printf("  body %d %s - %s\n", i, kitBodyName(*kit, i), kitBodyDesc(*kit, i));
        for (int i = 0; i < kitWheelCount(*kit); ++i) std::printf("  wheel %d %s\n", i, kitWheelName(*kit, i));
        return 0;
    }
    Spec s; std::string a = argv[2];
    if (a.size() > 5 && a.substr(a.size() - 5) == ".vveh") { if (!loadSpecFile(a.c_str(), s, &err)) { std::printf("err %s\n", err.c_str()); return 1; } }
    else s = factorySpec(*kit, std::atoi(a.c_str()));
    GenOptions o; o.lod = argc > 3 ? std::atoi(argv[3]) : 0;
    t0 = std::chrono::high_resolution_clock::now();
    VehicleMesh m = assemble(*kit, s, o);
    t1 = std::chrono::high_resolution_clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    auto vv = saveSpec(s);
    std::printf("%s lod%d: %.1f ms, %zu tris, %zu verts, parts %zu, vveh %zu bytes\n", s.name, o.lod, ms, m.triangleCount(), m.vertexCount(), m.parts.size(), vv.size());
    for (auto& p : m.parts) std::printf("   %-14s %7zu tris\n", p.name.c_str(), p.indices.size() / 3);
    if (argc > 4) {
        std::string b = argv[4];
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
