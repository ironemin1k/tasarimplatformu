// classtest - builds twenty-four real car classes from their data sheet alone (length, width, height, wheelbase, tyre size)
// and reports how close the generator gets. The numbers are the public outer dimensions of typical cars of each class;
// the shape comes from the sliders. No car carries a brand and no geometry is copied.
//   classtest <kit.vkit> [folder for the .vveh recipes]
#include "../core/vehgen.h"
#include "dent.h"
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
         {{"style", 4}, {"crease", -0.4f}, {"swage", 0.7f}, {"box", -0.7f}, {"fender_f", 0.35f}, {"fender_r", 0.5f}, {"tyre_w", 0.12f}, {"dash_axle", -1}, {"headlamp", 9}, {"grille", 8}, {"wheel", 17}, {"taillamp", 9}, {"bumper_f", 1}, {"bumper_r", 1}, {"hood_mod", 0}, {"spoiler", 1}, {"mirror", 1}, {"paint_r", 0.1f}, {"paint_g", 0.16f}, {"paint_b", 0.34f}, {"head_size", 1}, {"arch_spread", 0.7f}, {"c_pillar", 0.5f}, {"dlo_kick", 0}, {"nose_drop", 0.6f}, {"chin", 0.2f}, {"ws_rake", -0.2f}, {"belt", -0.2f}, {"side_intake", 1}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"engine", 0}, {"intake", 1}, {"grille_w", 1}, {"grille_h", 1}, {"rim_size", 0.1f}, {"face", 0.6f}, {"hood_line", 0.2f}, {"side_form", 3}, {"side_depth", 0}, {"cabin", 6}}},
        {"Premium kupe", "premium_kupe", 4, 4.673f, 1.846f, 1.371f, 2.764f, 0.660f, 0.660f,
         {{"style", 2}, {"crease", 0.9f}, {"swage", 0.3f}, {"doors", 1}, {"box", -0.15f}, {"fender_r", 0.35f}, {"headlamp", 6}, {"grille", 7}, {"wheel", 20}, {"taillamp", 0}, {"bumper_f", 7}, {"bumper_r", 2}, {"hood_mod", 0}, {"spoiler", 1}, {"mirror", 0}, {"paint_r", 0.55f}, {"paint_g", 0.57f}, {"paint_b", 0.6f}, {"arch_spread", -0.3f}, {"c_pillar", 0.1f}, {"dlo_kick", 0.4f}, {"nose_drop", 0.45f}, {"head_size", 1}, {"ws_rake", 0}, {"belt", -0.1f}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"dash_axle", -0.6f}, {"grille_w", 1}, {"grille_h", 1}, {"intake", 0.6f}, {"rim_size", 0.12f}, {"face", 0.7f}, {"hood_line", 0.6f}, {"nose_form", 2}, {"side_form", 1}, {"cabin", 7}}},
        {"Ust orta sinif sedan", "ust_orta_sedan", 5, 4.868f, 1.854f, 1.471f, 2.874f, 0.652f, 0.652f,
         {{"style", 1}, {"crease", 0.5f}, {"swage", 0.7f}, {"doors", 2}, {"box", 0.15f}, {"headlamp", 13}, {"grille", 0}, {"wheel", 22}, {"taillamp", 11}, {"bumper_f", 2}, {"bumper_r", 2}, {"hood_mod", 0}, {"spoiler", 0}, {"paint_r", 0.06f}, {"paint_g", 0.07f}, {"paint_b", 0.09f}, {"arch_spread", -0.3f}, {"c_pillar", 0}, {"dlo_kick", -0.6f}, {"nose_drop", 0.35f}, {"head_size", 1}, {"ws_rake", 0}, {"deck_len", -0.6f}, {"mirror", 0}, {"roofline", -0.12f}, {"head_y", 0.8f}, {"nose_h", -0.5f}, {"window_trim", 1}, {"dash_axle", -0.9f}, {"grille_w", 1}, {"grille_h", 1}, {"intake", -0.4f}, {"rim_size", 0.1f}, {"face", 0.3f}, {"hood_line", 0.6f}, {"nose_form", 4}, {"side_form", 4}, {"cabin", 1}}},
        {"90'lar kompakt sedan", "doksanlar_sedan", 3, 4.433f, 1.698f, 1.393f, 2.700f, 0.627f, 0.627f,
         {{"style", 1}, {"crease", 0.4f}, {"swage", -0.4f}, {"doors", 2}, {"box", 0.7f}, {"roofline", -0.45f}, {"belt", -0.4f}, {"tyre_w", -0.1f}, {"headlamp", 3}, {"grille", 18}, {"wheel", 15}, {"taillamp", 6}, {"bumper_f", 8}, {"bumper_r", 8}, {"hood_mod", 0}, {"spoiler", 0}, {"paint_r", 0.5f}, {"paint_g", 0.07f}, {"paint_b", 0.08f}, {"arch_spread", -0.9f}, {"c_pillar", 0}, {"dlo_kick", -0.7f}, {"head_size", 1}, {"ws_rake", -0.4f}, {"deck_len", -0.3f}, {"mirror", 3}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"dash_axle", -0.6f}, {"grille_w", 1}, {"grille_h", 0.5f}, {"rim_size", 0.02f}, {"face", -0.5f}, {"hood_line", 0.4f}, {"skirt", 2}, {"side_strip", 1}, {"caliper", 6}, {"side_form", 5}, {"side_depth", -0.3f}, {"cabin", 3}}},
        {"Arkadan motorlu spor", "arkadan_motorlu", 8, 4.519f, 1.852f, 1.298f, 2.450f, 0.672f, 0.700f,
         {{"style", 8}, {"crease", -1.0f}, {"swage", -0.6f}, {"box", -0.6f}, {"fender_f", 0.5f}, {"fender_r", 0.4f}, {"spoiler", 0}, {"headlamp", 0}, {"grille", 19}, {"wheel", 22}, {"taillamp", 1}, {"bumper_f", 6}, {"bumper_r", 6}, {"hood_mod", 0}, {"paint_r", 0.78f}, {"paint_g", 0.62f}, {"paint_b", 0.1f}, {"arch_spread", 0.8f}, {"c_pillar", 0.2f}, {"dlo_kick", 0.1f}, {"nose_drop", 0.75f}, {"head_size", 0.8f}, {"mirror", 1}, {"belt", -0.15f}, {"head_y", 1}, {"nose_h", -0.8f}, {"intake", 1}, {"rim_size", 0.1f}, {"face", 0.2f}, {"hood_line", -1}, {"cabin", 2}}},
        {"Onden motorlu GT", "onden_motorlu_gt", 8, 4.656f, 1.974f, 1.301f, 2.670f, 0.690f, 0.700f,
         {{"style", 3}, {"crease", 0.2f}, {"swage", 0.8f}, {"box", -0.45f}, {"fender_f", 0.3f}, {"fender_r", 0.6f}, {"dash_axle", 0.5f}, {"headlamp", 9}, {"grille", 12}, {"wheel", 17}, {"taillamp", 9}, {"bumper_f", 5}, {"bumper_r", 5}, {"hood_mod", 3}, {"spoiler", 0}, {"mirror", 1}, {"paint_r", 0.62f}, {"paint_g", 0.03f}, {"paint_b", 0.04f}, {"arch_spread", 0.6f}, {"c_pillar", 0.3f}, {"dlo_kick", 0.2f}, {"nose_drop", 0.9f}, {"head_size", 1}, {"belt", -0.3f}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"grille_w", 1}, {"grille_h", 0.6f}, {"intake", 1}, {"rim_size", 0.12f}, {"face", 0.8f}, {"hood_line", 0.7f}, {"fender_vent", 3}, {"nose_form", 6}, {"side_form", 8}, {"cabin", 2}}},
        {"Kompakt hatchback", "kompakt_hatch", 1, 4.300f, 1.770f, 1.470f, 2.605f, 0.640f, 0.640f,
         {{"style", 5}, {"crease", 0.9f}, {"swage", 0.8f}, {"doors", 2}, {"roofline", 0.4f}, {"box", 0.2f}, {"headlamp", 6}, {"grille", 13}, {"wheel", 20}, {"taillamp", 8}, {"bumper_f", 7}, {"bumper_r", 7}, {"hood_mod", 0}, {"spoiler", 4}, {"paint_r", 0.75f}, {"paint_g", 0.77f}, {"paint_b", 0.8f}, {"arch_spread", -0.4f}, {"c_pillar", 1}, {"dlo_kick", 0.8f}, {"nose_drop", 0.5f}, {"head_size", 1}, {"mirror", 0}, {"dash_axle", -1}, {"belt", 0.2f}, {"rake", 0.45f}, {"fender_r", 0.4f}, {"rw_rake", -0.3f}, {"roof_crown", 0.8f}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"ws_rake", 0.3f}, {"grille_w", 1}, {"grille_h", 0.4f}, {"intake", 1}, {"rim_size", 0.12f}, {"face", 1}, {"hood_line", 0.6f}, {"nose_form", 2}, {"side_form", 2}, {"side_depth", -0.4f}, {"cabin", 7}}},
        {"Muscle kupe", "muscle_kupe", 8, 4.788f, 1.916f, 1.381f, 2.720f, 0.700f, 0.700f,
         {{"style", 3}, {"crease", 0.7f}, {"swage", 0.6f}, {"doors", 1}, {"box", 0.5f}, {"fender_r", 0.7f}, {"dash_axle", 0.5f}, {"headlamp", 3}, {"grille", 3}, {"wheel", 14}, {"taillamp", 2}, {"bumper_f", 3}, {"bumper_r", 3}, {"hood_mod", 4}, {"spoiler", 1}, {"mirror", 0}, {"paint_r", 0.8f}, {"paint_g", 0.34f}, {"paint_b", 0.05f}, {"arch_spread", 0.3f}, {"c_pillar", 0.8f}, {"dlo_kick", 0.6f}, {"head_size", 1}, {"nose_drop", 0.1f}, {"head_y", 1}, {"nose_h", -0.4f}, {"engine", 4}, {"grille_w", 1}, {"grille_h", 0.4f}, {"rim_size", 0.1f}, {"face", 0.7f}, {"hood_line", 1}, {"nose_form", 2}, {"side_form", 1}, {"cabin", 2}}},
        {"Cift kabin pikap", "cift_kabin_pikap", 7, 5.370f, 1.918f, 1.884f, 3.270f, 0.775f, 0.775f,
         {{"style", 11}, {"crease", 0.0f}, {"swage", 0.3f}, {"doors", 2}, {"box", 0.3f}, {"headlamp", 8}, {"grille", 3}, {"wheel", 7}, {"taillamp", 5}, {"bumper_f", 4}, {"bumper_r", 4}, {"hood_mod", 0}, {"mirror", 4}, {"paint_r", 0.2f}, {"paint_g", 0.3f}, {"paint_b", 0.42f}, {"arch_spread", -0.6f}, {"flare_f", 0.6f}, {"flare_r", 0.6f}, {"head_size", 1}, {"ws_rake", -0.4f}, {"belt", 0.25f}, {"dash_axle", 0.3f}, {"head_y", 0.6f}, {"grille_h", 1}, {"grille_w", 1}, {"window_trim", 1}, {"rim_size", 0.02f}, {"face", 0}, {"hood_line", 0.8f}, {"arch_trim", 2}, {"skirt", 5}, {"side_form", 4}, {"cabin", 4}}},
        {"Yolcu minibusu", "yolcu_minibusu", 2, 4.904f, 1.904f, 1.970f, 3.000f, 0.680f, 0.680f,
         {{"style", 10}, {"crease", 0.2f}, {"swage", -0.3f}, {"doors", 2}, {"twotone", 1}, {"headlamp", 4}, {"grille", 18}, {"wheel", 12}, {"taillamp", 5}, {"bumper_f", 11}, {"bumper_r", 9}, {"hood_mod", 0}, {"spoiler", 0}, {"paint_r", 0.62f}, {"paint_g", 0.2f}, {"paint_b", 0.1f}, {"arch_spread", -0.7f}, {"dash_axle", -1}, {"ws_rake", -1}, {"head_size", 1}, {"c_pillar", 0.3f}, {"mirror", 5}, {"rw_rake", -1}, {"tumble", -0.6f}, {"head_y", 0.4f}, {"window_trim", 1}, {"rim_size", 0}, {"face", -1}, {"skirt", 1}, {"side_form", 5}, {"side_depth", -0.2f}, {"cabin", 4}}},
        {"90'lar koseli kupe", "doksanlar_koseli_kupe", 3, 4.600f, 1.785f, 1.360f, 2.665f, 0.653f, 0.653f,
         {{"style", 1}, {"crease", 0.6f}, {"swage", 0.0f}, {"doors", 1}, {"box", 0.65f}, {"fender_f", 0.3f}, {"fender_r", 0.4f}, {"roofline", -0.1f}, {"headlamp", 4}, {"grille", 18}, {"wheel", 22}, {"taillamp", 3}, {"bumper_f", 9}, {"bumper_r", 8}, {"hood_mod", 0}, {"spoiler", 2}, {"paint_r", 0.16f}, {"paint_g", 0.28f}, {"paint_b", 0.62f}, {"arch_spread", -0.5f}, {"c_pillar", 0.3f}, {"dlo_kick", -0.2f}, {"head_size", 1}, {"ws_rake", -0.4f}, {"mirror", 3}, {"head_y", 0.9f}, {"nose_h", -0.8f}, {"engine", 2}, {"dash_axle", -0.5f}, {"grille_w", 1}, {"grille_h", 0.5f}, {"intake", 1}, {"rim_size", 0.06f}, {"face", 0.3f}, {"hood_line", 0.5f}, {"nose_form", 4}, {"side_form", 5}, {"cabin", 3}}},
        {"90'lar yuvarlak kupe", "doksanlar_yuvarlak_kupe", 8, 4.515f, 1.810f, 1.275f, 2.550f, 0.645f, 0.645f,
         {{"style", 3}, {"crease", -1.0f}, {"swage", -0.2f}, {"doors", 1}, {"box", -0.8f}, {"fender_f", 0.4f}, {"fender_r", 0.6f}, {"headlamp", 5}, {"grille", 19}, {"wheel", 1}, {"taillamp", 7}, {"bumper_f", 10}, {"bumper_r", 0}, {"hood_mod", 0}, {"spoiler", 2}, {"mirror", 0}, {"paint_r", 0.85f}, {"paint_g", 0.85f}, {"paint_b", 0.84f}, {"arch_spread", 0.5f}, {"c_pillar", 0.4f}, {"dlo_kick", 0.3f}, {"nose_drop", 1}, {"head_size", 0.9f}, {"belt", -0.35f}, {"head_y", 0.4f}, {"nose_h", -0.8f}, {"engine", 2}, {"intake", 0.6f}, {"grille_w", 0.6f}, {"rim_size", 0.08f}, {"face", -0.3f}, {"hood_line", -0.5f}, {"nose_form", 5}, {"side_form", 3}, {"cabin", 8}}},
        {"Kama hiper spor", "kama_spor", 0, 4.459f, 1.924f, 1.165f, 2.620f, 0.655f, 0.691f,
         {{"style", 4}, {"crease", 0.9f}, {"swage", 0.9f}, {"box", 0.5f}, {"fender_f", 0}, {"fender_r", 0.2f}, {"tyre_w", 0.12f}, {"dash_axle", -1}, {"headlamp", 12}, {"grille", 19}, {"wheel", 17}, {"taillamp", 4}, {"bumper_f", 13}, {"bumper_r", 11}, {"spoiler", 1}, {"mirror", 1}, {"paint_r", 0.42f}, {"paint_g", 0.62f}, {"paint_b", 0.08f}, {"nose_drop", 1}, {"arch_spread", 0.3f}, {"side_intake", 0.8f}, {"nose_edge", 1}, {"head_size", 0.6f}, {"intake", 1}, {"diffuser", 0.6f}, {"ws_rake", 0.6f}, {"c_pillar", 0.4f}, {"rim_size", 0.12f}, {"face", 1}, {"hood_line", 0.6f}, {"hood_mod", 0}, {"nose_h", -0.7f}, {"nose_rake", 0.7f}, {"nose_form", 3}, {"side_form", 1}, {"cabin", 6}}},
        {"Buyuk GT", "buyuk_gt", 8, 4.739f, 1.940f, 1.279f, 2.805f, 0.712f, 0.715f,
         {{"style", 3}, {"crease", 0.1f}, {"swage", 0.6f}, {"box", -0.3f}, {"fender_f", 0.3f}, {"fender_r", 0.7f}, {"dash_axle", 0.8f}, {"headlamp", 6}, {"grille", 8}, {"wheel", 20}, {"taillamp", 4}, {"bumper_f", 5}, {"bumper_r", 1}, {"hood_mod", 0}, {"mirror", 1}, {"paint_r", 0.2f}, {"paint_g", 0.26f}, {"paint_b", 0.3f}, {"arch_spread", 0.6f}, {"c_pillar", 0.3f}, {"dlo_kick", 0.4f}, {"nose_drop", 0.5f}, {"grille_w", 1}, {"grille_h", 1}, {"head_size", 0.7f}, {"nose_edge", 0.4f}, {"doors", 1}, {"rim_size", 0.12f}, {"fender_vent", 3}, {"hood_line", 0.8f}, {"face", 0.4f}, {"spoiler", 0}, {"nose_form", 6}, {"side_form", 2}, {"side_depth", -0.2f}, {"cabin", 1}}},
        {"Spor sedan", "spor_sedan", 3, 4.643f, 1.860f, 1.436f, 2.820f, 0.660f, 0.660f,
         {{"style", 1}, {"crease", 0.5f}, {"swage", 0.8f}, {"box", -0.1f}, {"fender_r", 0.5f}, {"fender_f", 0.2f}, {"dash_axle", -0.2f}, {"headlamp", 6}, {"grille", 8}, {"wheel", 23}, {"taillamp", 0}, {"bumper_f", 7}, {"bumper_r", 3}, {"mirror", 0}, {"paint_r", 0.6f}, {"paint_g", 0.03f}, {"paint_b", 0.04f}, {"arch_spread", 0.1f}, {"dlo_kick", 0.1f}, {"nose_drop", 0.45f}, {"head_size", 0.6f}, {"nose_edge", 0.5f}, {"doors", 2}, {"intake", 0.4f}, {"rim_size", 0.12f}, {"face", 0.8f}, {"hood_line", 0.7f}, {"spoiler", 1}, {"nose_form", 1}, {"side_form", 3}, {"cabin", 2}}},
        {"Uzun burunlu klasik", "uzun_burun_klasik", 8, 4.453f, 1.657f, 1.219f, 2.438f, 0.660f, 0.660f,
         {{"style", 3}, {"crease", -1}, {"swage", -1}, {"box", -1}, {"fender_f", 0.8f}, {"fender_r", 0.7f}, {"dash_axle", 1}, {"headlamp", 0}, {"grille", 9}, {"wheel", 13}, {"taillamp", 10}, {"bumper_f", 8}, {"bumper_r", 8}, {"hood_mod", 0}, {"mirror", 2}, {"paint_r", 0.1f}, {"paint_g", 0.22f}, {"paint_b", 0.14f}, {"arch_spread", 0.7f}, {"c_pillar", 0.4f}, {"dlo_kick", 0.5f}, {"nose_drop", 1}, {"hood_dome", 1}, {"nose_curve", 1}, {"tyre_w", -0.3f}, {"window_trim", 1}, {"roofline", 0.8f}, {"nose_edge", -1}, {"grille_h", -0.6f}, {"doors", 1}, {"front_overhang", 0.1f}, {"rim_size", 0.02f}, {"skirt", 1}, {"face", -1}, {"hood_line", -1}, {"spoiler", 0}, {"caliper", 6}, {"cabin", 5}}},
        {"Italyan GT", "italyan_gt", 8, 4.881f, 1.915f, 1.353f, 2.942f, 0.679f, 0.711f,
         {{"style", 3}, {"crease", 0.2f}, {"swage", 0.5f}, {"box", -0.45f}, {"fender_f", 0.8f}, {"fender_r", 0.7f}, {"dash_axle", 0.7f}, {"headlamp", 5}, {"grille", 9}, {"wheel", 22}, {"taillamp", 8}, {"bumper_f", 2}, {"bumper_r", 5}, {"mirror", 0}, {"paint_r", 0.08f}, {"paint_g", 0.12f}, {"paint_b", 0.26f}, {"arch_spread", 0.6f}, {"c_pillar", 0.3f}, {"dlo_kick", 0.3f}, {"nose_drop", 0.7f}, {"grille_w", 0.8f}, {"grille_h", 0.6f}, {"head_size", 0.6f}, {"nose_edge", 0}, {"doors", 1}, {"rim_size", 0.12f}, {"fender_vent", 1}, {"hood_mod", 0}, {"face", 0.4f}, {"hood_line", 0.3f}, {"spoiler", 0}, {"nose_form", 1}, {"side_form", 6}, {"cabin", 2}}},
        {"Klasik muscle", "klasik_muscle", 8, 5.283f, 1.946f, 1.351f, 2.972f, 0.690f, 0.690f,
         {{"style", 3}, {"crease", 0.6f}, {"swage", 0.9f}, {"box", 0.3f}, {"fender_f", 0.1f}, {"fender_r", 0.9f}, {"dash_axle", 0.4f}, {"headlamp", 1}, {"grille", 13}, {"wheel", 14}, {"taillamp", 3}, {"bumper_f", 8}, {"bumper_r", 8}, {"mirror", 2}, {"paint_r", 0.55f}, {"paint_g", 0.12f}, {"paint_b", 0.03f}, {"arch_spread", 0}, {"c_pillar", 1}, {"dlo_kick", 0.8f}, {"grille_h", 0.6f}, {"nose_edge", 1}, {"roofline", 0.4f}, {"window_trim", 1}, {"doors", 1}, {"deck_len", 0.6f}, {"rim_size", 0.02f}, {"skirt", 1}, {"hood_mod", 0}, {"face", -0.6f}, {"hood_line", 0.9f}, {"spoiler", 0}, {"caliper", 6}, {"side_form", 3}, {"cabin", 5}}},
        {"Ralli sedani", "ralli_sedan", 3, 4.595f, 1.795f, 1.475f, 2.650f, 0.653f, 0.653f,
         {{"style", 1}, {"crease", 0.7f}, {"swage", 0.5f}, {"box", 0.25f}, {"fender_f", 0.3f}, {"fender_r", 0.3f}, {"headlamp", 9}, {"grille", 1}, {"wheel", 22}, {"taillamp", 8}, {"bumper_f", 7}, {"bumper_r", 3}, {"hood_mod", 1}, {"spoiler", 2}, {"mirror", 0}, {"paint_r", 0.03f}, {"paint_g", 0.12f}, {"paint_b", 0.5f}, {"rim_color", 4}, {"flare_f", 0.8f}, {"flare_r", 0.8f}, {"arch_spread", -0.3f}, {"head_size", 0.8f}, {"nose_drop", 0.3f}, {"doors", 2}, {"intake", 0.5f}, {"rim_size", 0.09f}, {"face", 1}, {"hood_line", 0.6f}, {"nose_form", 4}, {"side_form", 1}, {"cabin", 3}}},
        {"Hafif donerli kupe", "hafif_kupe", 8, 4.285f, 1.760f, 1.230f, 2.425f, 0.631f, 0.631f,
         {{"style", 3}, {"crease", -0.9f}, {"swage", -0.4f}, {"box", -0.9f}, {"fender_f", 0.6f}, {"fender_r", 0.7f}, {"headlamp", 5}, {"grille", 19}, {"wheel", 1}, {"taillamp", 1}, {"bumper_f", 10}, {"bumper_r", 5}, {"spoiler", 2}, {"mirror", 0}, {"paint_r", 0.7f}, {"paint_g", 0.05f}, {"paint_b", 0.04f}, {"arch_spread", 0.7f}, {"c_pillar", 0.3f}, {"dlo_kick", 0.5f}, {"nose_drop", 1}, {"chin", 0.3f}, {"head_size", 0.2f}, {"doors", 1}, {"nose_edge", 0.2f}, {"rim_size", 0.06f}, {"hood_mod", 0}, {"face", -0.4f}, {"hood_line", -1}, {"nose_form", 6}, {"side_form", 3}, {"cabin", 8}}},
        {"80'ler koseli wagon", "koseli_wagon", 3, 4.785f, 1.707f, 1.460f, 2.640f, 0.635f, 0.635f,
         {{"style", 9}, {"crease", 0.4f}, {"swage", -0.6f}, {"box", 1}, {"headlamp", 2}, {"grille", 18}, {"wheel", 16}, {"taillamp", 5}, {"bumper_f", 8}, {"bumper_r", 8}, {"mirror", 3}, {"paint_r", 0.5f}, {"paint_g", 0.42f}, {"paint_b", 0.26f}, {"arch_spread", -1}, {"ws_rake", -0.8f}, {"rw_rake", -0.8f}, {"roof_crown", -0.6f}, {"nose_edge", 1}, {"tyre_w", -0.2f}, {"belt", -0.4f}, {"doors", 2}, {"window_trim", 1}, {"roofline", -1}, {"nose_curve", -1}, {"tail_curve", -1}, {"grille_h", 0.6f}, {"rim_size", 0}, {"side_strip", 1}, {"roof_rack", 1}, {"face", -1}, {"hood_line", 0.8f}, {"skirt", 1}, {"spoiler", 0}, {"side_form", 5}, {"side_depth", -0.5f}, {"cabin", 3}}},
        {"Koseli arazi", "koseli_arazi", 7, 4.631f, 1.790f, 2.033f, 2.794f, 0.800f, 0.800f,
         {{"style", 7}, {"crease", 0.2f}, {"swage", -1}, {"box", 1}, {"headlamp", 0}, {"grille", 5}, {"wheel", 12}, {"taillamp", 3}, {"bumper_f", 4}, {"bumper_r", 4}, {"mirror", 5}, {"paint_r", 0.2f}, {"paint_g", 0.3f}, {"paint_b", 0.2f}, {"arch_spread", -1}, {"ws_rake", -1}, {"rw_rake", -1}, {"tumble", -1}, {"roof_crown", -1}, {"nose_edge", 1}, {"nose_curve", -1}, {"tail_curve", -1}, {"doors", 2}, {"twotone", 1}, {"flare_f", 0.5f}, {"flare_r", 0.5f}, {"dash_axle", 0.4f}, {"rim_size", 0}, {"arch_trim", 2}, {"skirt", 5}, {"roof_rack", 2}, {"spare", 1}, {"face", -1}, {"hood_line", 0}, {"hood_mod", 0}, {"side_form", 7}, {"cabin", 4}}},
        {"Kisa arazi", "kisa_arazi", 7, 3.881f, 1.873f, 1.800f, 2.424f, 0.810f, 0.810f,
         {{"style", 7}, {"crease", -0.6f}, {"swage", -1}, {"box", 1}, {"headlamp", 0}, {"grille", 2}, {"wheel", 18}, {"taillamp", 5}, {"bumper_f", 4}, {"bumper_r", 4}, {"mirror", 4}, {"paint_r", 0.7f}, {"paint_g", 0.36f}, {"paint_b", 0.04f}, {"arch_spread", -1}, {"ws_rake", -1}, {"rw_rake", -1}, {"tumble", -0.6f}, {"roof_crown", -1}, {"nose_edge", 1}, {"nose_curve", -1}, {"tail_curve", -1}, {"doors", 1}, {"flare_f", 1}, {"flare_r", 1}, {"dash_axle", 0.6f}, {"rim_size", 0}, {"arch_trim", 3}, {"skirt", 5}, {"spare", 1}, {"face", -1}, {"hood_line", 0.3f}, {"hood_mod", 0}, {"side_form", 7}, {"side_depth", -0.4f}, {"cabin", 9}}},
        {"Onden motorlu modern spor", "modern_spor", 8, 4.492f, 1.877f, 1.239f, 2.710f, 0.653f, 0.690f,
         {{"style", 3}, {"crease", 1}, {"swage", 1}, {"box", 0.2f}, {"fender_f", 0.5f}, {"fender_r", 0.6f}, {"dash_axle", 0.7f}, {"headlamp", 9}, {"grille", 19}, {"wheel", 20}, {"taillamp", 3}, {"bumper_f", 13}, {"bumper_r", 3}, {"hood_mod", 3}, {"spoiler", 1}, {"mirror", 1}, {"paint_r", 0.75f}, {"paint_g", 0.52f}, {"paint_b", 0.02f}, {"arch_spread", 0.3f}, {"c_pillar", 0.5f}, {"dlo_kick", 0.7f}, {"nose_drop", 0.6f}, {"head_size", 0.8f}, {"nose_edge", 0.8f}, {"doors", 1}, {"intake", 0.6f}, {"rim_size", 0.12f}, {"fender_vent", 3}, {"face", 1}, {"hood_line", 1}, {"nose_form", 3}, {"side_form", 2}, {"cabin", 8}}},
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
        {   // built once in medium detail: no pressed-in sheet, no lamp or grille that could not be cut
            std::string cut; GenOptions o; o.lod = 1; o.runtimeBody = true; o.lampError = &cut;
            const VehicleMesh m = assemble(*kit, s, o);
            const int n = countDents(m, true);
            if (n || !cut.empty()) { std::printf("    TUTMADI: %d ezik, %s\n", n, cut.c_str()); ++bad; }
        }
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
