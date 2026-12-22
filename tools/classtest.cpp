// classtest - builds twelve real car classes from their data sheet alone (length, width, height, wheelbase, tyre size)
// and reports how close the generator gets. The numbers are the public outer dimensions of typical cars of each class;
// the shape comes from the sliders. No car carries a brand and no geometry is copied.
//   classtest <kit.vkit> [folder for the .vveh recipes]
#include "../core/vehgen.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace vg;

struct Set { const char* id; float v; };
struct CarClass {
    const char* name; const char* file; int body;
    float L, W, H, WB, tyreF, tyreR;   // m, tyre diameters
    std::vector<Set> sets;
};

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: classtest <kit.vkit> [recipe folder]\n"); return 0; }
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("kit: %s\n", err.c_str()); return 1; }
    // style: 1 sedan 2 fastback 3 coupe 4 mid engine 5 hatch 6 suv 7 offroad 8 rear engine 9 wagon 10 van 11 pickup
    static const std::vector<CarClass> C = {
        {"Orta motorlu hiper spor", "hiper_spor", 0, 4.462f, 1.998f, 1.204f, 2.710f, 0.690f, 0.710f,
         {{"style", 4}, {"crease", -0.4f}, {"swage", 0.7f}, {"box", -0.7f}, {"fender_f", 0.35f}, {"fender_r", 0.5f}, {"tyre_w", 0.12f}, {"dash_axle", -1}, {"headlamp", 9}, {"grille", 8}, {"wheel", 10}, {"taillamp", 9}, {"bumper_f", 1}, {"bumper_r", 1}, {"hood_mod", 0}, {"spoiler", 1}, {"mirror", 1}, {"paint_r", 0.1f}, {"paint_g", 0.16f}, {"paint_b", 0.34f}, {"head_size", 1}, {"arch_spread", 0.7f}, {"c_pillar", 0.5f}, {"dlo_kick", 0}, {"nose_drop", 0.6f}, {"chin", 0.2f}, {"ws_rake", -0.2f}, {"belt", -0.2f}, {"side_intake", 1}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"engine", 0}, {"intake", 1}, {"grille_w", 1}, {"grille_h", 1}}},
        {"Premium kupe", "premium_kupe", 4, 4.673f, 1.846f, 1.371f, 2.764f, 0.660f, 0.660f,
         {{"style", 2}, {"crease", 0.9f}, {"swage", 0.3f}, {"doors", 1}, {"box", -0.15f}, {"fender_r", 0.35f}, {"headlamp", 6}, {"grille", 7}, {"wheel", 9}, {"taillamp", 0}, {"bumper_f", 7}, {"bumper_r", 2}, {"hood_mod", 0}, {"spoiler", 1}, {"mirror", 0}, {"paint_r", 0.55f}, {"paint_g", 0.57f}, {"paint_b", 0.6f}, {"arch_spread", -0.3f}, {"c_pillar", 0.1f}, {"dlo_kick", 0.4f}, {"nose_drop", 0.45f}, {"head_size", 1}, {"ws_rake", 0}, {"belt", -0.1f}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"dash_axle", -0.6f}, {"grille_w", 1}, {"grille_h", 1}, {"intake", 0.6f}}},
        {"Ust orta sinif sedan", "ust_orta_sedan", 5, 4.868f, 1.854f, 1.471f, 2.874f, 0.652f, 0.652f,
         {{"style", 1}, {"crease", 0.5f}, {"swage", 0.7f}, {"doors", 2}, {"box", 0.15f}, {"headlamp", 13}, {"grille", 0}, {"wheel", 5}, {"taillamp", 11}, {"bumper_f", 2}, {"bumper_r", 2}, {"hood_mod", 0}, {"spoiler", 0}, {"paint_r", 0.06f}, {"paint_g", 0.07f}, {"paint_b", 0.09f}, {"arch_spread", -0.3f}, {"c_pillar", 0}, {"dlo_kick", -0.6f}, {"nose_drop", 0.35f}, {"head_size", 1}, {"ws_rake", 0}, {"deck_len", -0.6f}, {"mirror", 0}, {"roofline", -0.12f}, {"head_y", 0.8f}, {"nose_h", -0.5f}, {"window_trim", 1}, {"dash_axle", -0.9f}, {"grille_w", 1}, {"grille_h", 1}, {"intake", -0.4f}}},
        {"90'lar kompakt sedan", "doksanlar_sedan", 3, 4.433f, 1.698f, 1.393f, 2.700f, 0.627f, 0.627f,
         {{"style", 1}, {"crease", 0.4f}, {"swage", -0.4f}, {"doors", 2}, {"box", 0.7f}, {"roofline", -0.45f}, {"belt", -0.4f}, {"tyre_w", -0.1f}, {"headlamp", 3}, {"grille", 18}, {"wheel", 3}, {"taillamp", 6}, {"bumper_f", 8}, {"bumper_r", 8}, {"hood_mod", 0}, {"spoiler", 0}, {"paint_r", 0.5f}, {"paint_g", 0.07f}, {"paint_b", 0.08f}, {"arch_spread", -0.9f}, {"c_pillar", 0}, {"dlo_kick", -0.7f}, {"head_size", 1}, {"ws_rake", -0.4f}, {"deck_len", -0.3f}, {"mirror", 3}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"dash_axle", -0.6f}, {"grille_w", 1}, {"grille_h", 0.5f}}},
        {"Arkadan motorlu spor", "arkadan_motorlu", 8, 4.519f, 1.852f, 1.298f, 2.450f, 0.672f, 0.700f,
         {{"style", 8}, {"crease", -1.0f}, {"swage", -0.6f}, {"box", -0.6f}, {"fender_f", 0.5f}, {"fender_r", 0.4f}, {"spoiler", 0}, {"headlamp", 0}, {"grille", 19}, {"wheel", 0}, {"taillamp", 1}, {"bumper_f", 6}, {"bumper_r", 6}, {"hood_mod", 0}, {"paint_r", 0.78f}, {"paint_g", 0.62f}, {"paint_b", 0.1f}, {"arch_spread", 0.8f}, {"c_pillar", 0.2f}, {"dlo_kick", 0.1f}, {"nose_drop", 0.75f}, {"head_size", 0.8f}, {"mirror", 1}, {"belt", -0.15f}, {"head_y", 1}, {"nose_h", -0.8f}, {"intake", 1}}},
        {"Onden motorlu GT", "onden_motorlu_gt", 8, 4.656f, 1.974f, 1.301f, 2.670f, 0.690f, 0.700f,
         {{"style", 3}, {"crease", 0.2f}, {"swage", 0.8f}, {"box", -0.45f}, {"fender_f", 0.3f}, {"fender_r", 0.6f}, {"dash_axle", 0.5f}, {"headlamp", 9}, {"grille", 12}, {"wheel", 8}, {"taillamp", 9}, {"bumper_f", 5}, {"bumper_r", 5}, {"hood_mod", 3}, {"spoiler", 0}, {"mirror", 1}, {"paint_r", 0.62f}, {"paint_g", 0.03f}, {"paint_b", 0.04f}, {"arch_spread", 0.6f}, {"c_pillar", 0.3f}, {"dlo_kick", 0.2f}, {"nose_drop", 0.9f}, {"head_size", 1}, {"belt", -0.3f}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"grille_w", 1}, {"grille_h", 0.6f}, {"intake", 1}}},
        {"Kompakt hatchback", "kompakt_hatch", 1, 4.300f, 1.770f, 1.470f, 2.605f, 0.640f, 0.640f,
         {{"style", 5}, {"crease", 0.9f}, {"swage", 0.8f}, {"doors", 2}, {"roofline", 0.4f}, {"box", 0.2f}, {"headlamp", 6}, {"grille", 13}, {"wheel", 1}, {"taillamp", 8}, {"bumper_f", 7}, {"bumper_r", 7}, {"hood_mod", 0}, {"spoiler", 4}, {"paint_r", 0.75f}, {"paint_g", 0.77f}, {"paint_b", 0.8f}, {"arch_spread", -0.4f}, {"c_pillar", 1}, {"dlo_kick", 0.8f}, {"nose_drop", 0.5f}, {"head_size", 1}, {"mirror", 0}, {"dash_axle", -1}, {"belt", 0.2f}, {"rake", 0.45f}, {"fender_r", 0.4f}, {"rw_rake", -0.3f}, {"roof_crown", 0.8f}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"ws_rake", 0.3f}, {"grille_w", 1}, {"grille_h", 0.4f}, {"intake", 1}}},
        {"Muscle kupe", "muscle_kupe", 8, 4.788f, 1.916f, 1.381f, 2.720f, 0.700f, 0.700f,
         {{"style", 3}, {"crease", 0.7f}, {"swage", 0.6f}, {"doors", 1}, {"box", 0.5f}, {"fender_r", 0.7f}, {"dash_axle", 0.5f}, {"headlamp", 3}, {"grille", 3}, {"wheel", 8}, {"taillamp", 2}, {"bumper_f", 3}, {"bumper_r", 3}, {"hood_mod", 4}, {"spoiler", 1}, {"mirror", 0}, {"paint_r", 0.8f}, {"paint_g", 0.34f}, {"paint_b", 0.05f}, {"arch_spread", 0.3f}, {"c_pillar", 0.8f}, {"dlo_kick", 0.6f}, {"head_size", 1}, {"nose_drop", 0.1f}, {"head_y", 1}, {"nose_h", -0.4f}, {"engine", 4}, {"grille_w", 1}, {"grille_h", 0.4f}}},
        {"Cift kabin pikap", "cift_kabin_pikap", 7, 5.370f, 1.918f, 1.884f, 3.270f, 0.775f, 0.775f,
         {{"style", 11}, {"crease", 0.0f}, {"swage", 0.3f}, {"doors", 2}, {"box", 0.3f}, {"headlamp", 8}, {"grille", 3}, {"wheel", 6}, {"taillamp", 5}, {"bumper_f", 4}, {"bumper_r", 4}, {"hood_mod", 0}, {"mirror", 4}, {"paint_r", 0.2f}, {"paint_g", 0.3f}, {"paint_b", 0.42f}, {"arch_spread", -0.6f}, {"flare_f", 0.6f}, {"flare_r", 0.6f}, {"head_size", 1}, {"ws_rake", -0.4f}, {"belt", 0.25f}, {"dash_axle", 0.3f}, {"head_y", 0.6f}, {"grille_h", 1}, {"grille_w", 1}, {"window_trim", 1}}},
        {"Yolcu minibusu", "yolcu_minibusu", 2, 4.904f, 1.904f, 1.970f, 3.000f, 0.680f, 0.680f,
         {{"style", 10}, {"crease", 0.2f}, {"swage", -0.3f}, {"doors", 2}, {"twotone", 1}, {"headlamp", 4}, {"grille", 18}, {"wheel", 2}, {"taillamp", 5}, {"bumper_f", 11}, {"bumper_r", 9}, {"hood_mod", 0}, {"spoiler", 0}, {"paint_r", 0.62f}, {"paint_g", 0.2f}, {"paint_b", 0.1f}, {"arch_spread", -0.7f}, {"dash_axle", -1}, {"ws_rake", -1}, {"head_size", 1}, {"c_pillar", 0.3f}, {"mirror", 5}, {"rw_rake", -1}, {"tumble", -0.6f}, {"head_y", 0.4f}, {"window_trim", 1}}},
        {"90'lar koseli kupe", "doksanlar_koseli_kupe", 3, 4.600f, 1.785f, 1.360f, 2.665f, 0.653f, 0.653f,
         {{"style", 1}, {"crease", 0.6f}, {"swage", 0.0f}, {"doors", 1}, {"box", 0.65f}, {"fender_f", 0.3f}, {"fender_r", 0.4f}, {"roofline", -0.1f}, {"headlamp", 4}, {"grille", 18}, {"wheel", 9}, {"taillamp", 3}, {"bumper_f", 9}, {"bumper_r", 8}, {"hood_mod", 0}, {"spoiler", 2}, {"paint_r", 0.16f}, {"paint_g", 0.28f}, {"paint_b", 0.62f}, {"arch_spread", -0.5f}, {"c_pillar", 0.3f}, {"dlo_kick", -0.2f}, {"head_size", 1}, {"ws_rake", -0.4f}, {"mirror", 3}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"engine", 2}, {"dash_axle", -0.5f}, {"grille_w", 1}, {"grille_h", 0.5f}, {"intake", 1}}},
        {"90'lar yuvarlak kupe", "doksanlar_yuvarlak_kupe", 8, 4.515f, 1.810f, 1.275f, 2.550f, 0.645f, 0.645f,
         {{"style", 3}, {"crease", -1.0f}, {"swage", -0.2f}, {"doors", 1}, {"box", -0.8f}, {"fender_f", 0.4f}, {"fender_r", 0.6f}, {"headlamp", 5}, {"grille", 19}, {"wheel", 0}, {"taillamp", 7}, {"bumper_f", 10}, {"bumper_r", 0}, {"hood_mod", 0}, {"spoiler", 2}, {"mirror", 0}, {"paint_r", 0.85f}, {"paint_g", 0.85f}, {"paint_b", 0.84f}, {"arch_spread", 0.5f}, {"c_pillar", 0.4f}, {"dlo_kick", 0.3f}, {"nose_drop", 1}, {"head_size", 0.9f}, {"belt", -0.35f}, {"head_y", 0.4f}, {"nose_h", -0.8f}, {"engine", 2}, {"intake", 0.6f}, {"grille_w", 0.6f}}},
    };
    int bad = 0;
    std::printf("%-26s %21s %21s %21s %21s %15s\n", "sinif (cm)", "uzunluk", "genislik", "yukseklik", "dingil", "lastik");
    for (auto& c : C) {
        Spec s = factorySpec(*kit, c.body);
        for (auto& kv : c.sets) {
            bool found = false;
            for (int p = 0; p < P_COUNT; ++p) if (!std::strcmp(kv.id, paramInfo(p).id)) { s.set(p, kv.v); found = true; }
            if (!found) { std::printf("bilinmeyen ayar: %s\n", kv.id); ++bad; }
        }
        std::snprintf(s.name, sizeof(s.name), "%s", c.name);
        Dimensions w{};
        w.length = c.L; w.width = c.W; w.height = c.H; w.wheelbase = c.WB; w.tyreFront = c.tyreF; w.tyreRear = c.tyreR;
        Dimensions r = fitDimensions(*kit, s, w);
        const float want[5] = {c.L, c.W, c.H, c.WB, 0.5f * (c.tyreF + c.tyreR)};
        const float got[5] = {r.length, r.width, r.height, r.wheelbase, 0.5f * (r.tyreFront + r.tyreRear)};
        std::printf("%-26s", c.name);
        bool ok = true;
        for (int i = 0; i < 5; ++i) {
            float d = (got[i] - want[i]) * 100;
            bool miss = std::fabs(d) > 1.5f;
            ok = ok && !miss;
            std::printf(i < 4 ? "  %6.1f %6.1f %+5.1f" : "  %5.1f %5.1f", double(want[i] * 100), double(got[i] * 100), double(d));
            if (miss) std::printf("!");
        }
        std::printf("  %s\n", ok ? "tamam" : "TUTMADI");
        bad += !ok;
        if (argc > 2) {
            auto b = saveSpec(s);
            std::string p = std::string(argv[2]) + "/" + c.file + ".vveh";
            if (FILE* f = std::fopen(p.c_str(), "wb")) { std::fwrite(b.data(), 1, b.size(), f); std::fclose(f); }
            else { std::printf("yazilamadi: %s\n", p.c_str()); ++bad; }
        }
    }
    std::printf("%d sinif, %d sorun\n", int(C.size()), bad);
    return bad ? 2 : 0;
}
