// farcli - builds a headlamp from its recipe without the studio
//   farcli <far.vfar | sablon:N | tohum:N> <out.glb> [kaporta]
// writes the left lamp with its body bay (and, with "kaporta", the preview body piece)
#include "../core/vk_lamp.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace vg;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("kullanim: farcli <far.vfar | sablon:N | tohum:N> <cikti.glb> [kaporta]\n");
        for (int i = 0; i < lampTemplateCount(); ++i) std::printf("  sablon:%d  %s\n", i, lampTemplateName(i));
        return 0;
    }
    LampSpec s; std::string err;
    std::string a = argv[1];
    if (a.rfind("sablon:", 0) == 0) s = lampTemplate(std::atoi(a.c_str() + 7));
    else if (a.rfind("tohum:", 0) == 0) s = randomLamp(uint32_t(std::atoi(a.c_str() + 6)));
    else if (!loadLampFile(a.c_str(), s, &err)) { std::fprintf(stderr, "okunamadi: %s\n", err.c_str()); return 1; }
    LampBuild b;
    bool panel = argc > 3 && !std::strcmp(argv[3], "kaporta");
    if (!buildLamp(s, b, &err, false, panel)) { std::fprintf(stderr, "kurulamadi: %s\n", err.c_str()); return 1; }
    if (!writeGLB(b.mesh, argv[2], &err)) { std::fprintf(stderr, "yazilamadi: %s\n", err.c_str()); return 1; }
    size_t tris = 0; for (auto& p : b.mesh.parts) tris += p.indices.size() / 3;
    std::printf("%s: %.0f x %.0f x %.0f mm, %zu ucgen, %zu ic parca, sigmayan %d\n", s.name, b.size[0] * 1000, b.size[1] * 1000, b.size[2] * 1000,
                tris, b.placed.size(), b.skipped);
    return 0;
}
