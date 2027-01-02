// vgcli - command line: assemble cars from the kit, print stats, export
//   vgcli <kit.vkit>                         list bodies, wheels and modular parts
//   vgcli <kit.vkit> <body#|file.vveh|page:NAME> [lod] [outbase]
#include "../core/vehgen.h"
#include "../core/vk_pages.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
using namespace vg;
int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: vgcli <kit.vkit> [body#|file.vveh|page:NAME] [lod] [outbase]\n"); return 0; }
    std::string err;
    auto t0 = std::chrono::high_resolution_clock::now();
    auto kit = loadKitFile(argv[1], &err);
    auto t1 = std::chrono::high_resolution_clock::now();
    if (!kit) { std::printf("kit: %s\n", err.c_str()); return 1; }
    int modTotal = 0;
    for (int s = 0; s < MS_COUNT; ++s) modTotal += kitModCount(*kit, s);
    std::printf("kit %.2f MB, load %.0f ms, %d bodies, %d wheels, %d modular parts\n", kitByteSize(*kit) / 1048576.0,
                std::chrono::duration<double, std::milli>(t1 - t0).count(), kitBodyCount(*kit), kitWheelCount(*kit), modTotal);
    if (argc < 3) {
        for (int i = 0; i < kitBodyCount(*kit); ++i) std::printf("  body %d %-10s - %s\n", i, kitBodyName(*kit, i), kitBodyDesc(*kit, i));
        for (int i = 0; i < kitWheelCount(*kit); ++i) std::printf("  wheel %2d %s\n", i, kitWheelName(*kit, i));
        for (int s = 0; s < MS_COUNT; ++s) {
            int n = kitModCount(*kit, s);
            if (!n) continue;
            std::printf("  slot %d (%s): %d options\n", s, paramInfo(modSlotParam(s)).label, n);
            for (int i = 0; i < n; ++i) std::printf("    [%d] %s\n", i, kitModName(*kit, s, i));
        }
        return 0;
    }
    Spec s; std::string a = argv[2];
    if (a.size() > 5 && a.substr(a.size() - 5) == ".vveh") { if (!loadSpecFile(a.c_str(), s, &err)) { std::printf("err %s\n", err.c_str()); return 1; } }
    else if (a.rfind("page:", 0) == 0) {
        const std::string name = a.substr(5);
        int page = 0;
        for (int i = 1; i < pageCount(); ++i) if (name == pageNames()[i]) { page = i; break; }
        if (!page) { std::fprintf(stderr, "unknown drawing page: %s\n", name.c_str()); return 1; }
        s = factorySpec(*kit, designSpec(*kit, pageClass(page)).geti(P_BODY));
        if (!pageSpec(page, s)) return 1;
    } else s = factorySpec(*kit, std::atoi(a.c_str()));
    GenOptions o; o.lod = argc > 3 ? std::atoi(argv[3]) : 0;
    o.runtimeBody = std::getenv("VG_KIT") == nullptr;   // same generated body as the editor; VG_KIT opts into the legacy path
    t0 = std::chrono::high_resolution_clock::now();
    VehicleMesh m = assemble(*kit, s, o);
    if (std::getenv("VG_WARM")) { t0 = std::chrono::high_resolution_clock::now(); s.set(P_HOOD_H, 0.3f); m = assemble(*kit, s, o); }   // time while a slider moves
    t1 = std::chrono::high_resolution_clock::now();
    if (std::getenv("VG_CHECKCACHE")) {   // a build that reuses the cached cut sheet must equal a fresh one
        auto again = bakeVMesh(assemble(*kit, s, o));
        clearAssembleCache();
        auto fresh = bakeVMesh(assemble(*kit, s, o));
        std::printf("cache check: %s (%zu / %zu bytes)\n", again == fresh ? "same" : "DIFFERENT", again.size(), fresh.size());
        if (again != fresh) return 3;
    }
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    auto vv = saveSpec(s);
    std::printf("%s lod%d: %.1f ms, %zu tris, %zu verts, parts %zu, vveh %zu bytes\n", s.name, o.lod, ms, m.triangleCount(), m.vertexCount(), m.parts.size(), vv.size());
    for (auto& p : m.parts) std::printf("   %-14s %7zu tris\n", p.name.c_str(), p.indices.size() / 3);
    if (std::getenv("VG_MATS")) for (size_t i = 0; i < m.materials.size(); ++i) std::printf("   mat %2zu %s\n", i, m.materials[i].name.c_str());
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
