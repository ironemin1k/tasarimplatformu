// classtest - checks the editor's fitted designs against their size targets and tests engine export.
// and reports how close the generator gets. The numbers are the outer dimensions each class is drawn to,
// inside the range of real cars of its kind; the shape comes from the drawn page. No car carries a brand and no geometry is copied.
//   classtest <kit.vkit> [folder for the .vveh recipes]
#include "../core/vehgen.h"
#include "dent.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace vg;

struct CarClass {
    const char* name; const char* file;
    float L, W, H, WB, tyreF, tyreR;   // m, tyre diameters
};

static bool verifyBake(const VehicleMesh& original) {
    const auto bytes = bakeVMesh(original);
    VehicleMesh copy;
    if (!loadVMesh(bytes.data(), bytes.size(), copy) ||
        copy.materials.size() != original.materials.size() ||
        copy.sockets.size() != original.sockets.size()) return false;
    for (size_t i = 0; i < original.materials.size(); ++i)
        if (original.materials[i].flags != copy.materials[i].flags) return false;
    auto same = [](const std::vector<Part>& a, const std::vector<Part>& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) {
            const Part& x = a[i]; const Part& y = b[i];
            if (x.name != y.name || x.kind != y.kind || x.indices != y.indices ||
                x.verts.size() != y.verts.size() || x.submeshes.size() != y.submeshes.size() ||
                x.openAngle != y.openAngle) return false;
            for (int k = 0; k < 3; ++k)
                if (x.pivot[k] != y.pivot[k] || x.axis[k] != y.axis[k]) return false;
            for (size_t j = 0; j < x.verts.size(); ++j) for (int k = 0; k < 3; ++k)
                if (!(std::fabs(x.verts[j].pos[k] - y.verts[j].pos[k]) <= 0.0001f)) return false;
            for (size_t j = 0; j < x.submeshes.size(); ++j) {
                auto l = x.submeshes[j], r = y.submeshes[j];
                if (l.material != r.material || l.firstIndex != r.firstIndex || l.indexCount != r.indexCount) return false;
            }
        }
        return true;
    };
    return same(original.parts,copy.parts) && same(original.wheel,copy.wheel) && same(original.wheelRear,copy.wheelRear);
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: classtest <kit.vkit> [recipe folder]\n"); return 0; }
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("kit: %s\n", err.c_str()); return 1; }
    // style: 1 sedan 2 fastback 3 coupe 4 mid engine 5 hatch 6 suv 7 offroad 8 rear engine 9 wagon 10 van 11 pickup
    static const std::vector<CarClass> C = {
        {"Orta motorlu hiper spor", "hiper_spor", 4.588f, 1.998f, 1.156f, 2.670f, 0.693f, 0.699f},
        {"Premium kupe", "premium_kupe", 4.860f, 1.881f, 1.374f, 2.840f, 0.692f, 0.692f},
        {"Ust orta sinif sedan", "ust_orta_sedan", 4.965f, 1.917f, 1.501f, 2.975f, 0.710f, 0.710f},
        {"90'lar kompakt sedan", "doksanlar_sedan", 4.433f, 1.698f, 1.393f, 2.700f, 0.627f, 0.627f},
        {"Arkadan motorlu spor", "arkadan_motorlu", 4.519f, 1.870f, 1.297f, 2.450f, 0.672f, 0.700f},
        {"Onden motorlu GT", "onden_motorlu_gt", 4.881f, 1.917f, 1.281f, 2.860f, 0.690f, 0.700f},
        {"Kompakt hatchback", "kompakt_hatch", 4.300f, 1.831f, 1.489f, 2.660f, 0.664f, 0.664f},
        {"Muscle kupe", "muscle_kupe", 4.788f, 1.916f, 1.381f, 2.720f, 0.700f, 0.700f},
        {"Cift kabin pikap", "cift_kabin_pikap", 5.360f, 1.916f, 1.838f, 3.220f, 0.775f, 0.775f},
        {"Yolcu minibusu", "yolcu_minibusu", 4.904f, 1.936f, 1.975f, 3.000f, 0.680f, 0.680f},
        {"90'lar koseli kupe", "doksanlar_koseli_kupe", 4.433f, 1.698f, 1.352f, 2.700f, 0.624f, 0.624f},
        {"90'lar yuvarlak kupe", "doksanlar_yuvarlak_kupe", 4.515f, 1.810f, 1.275f, 2.550f, 0.645f, 0.645f},
        {"Kama hiper spor", "kama_spor", 4.459f, 1.924f, 1.165f, 2.620f, 0.655f, 0.691f},
        {"Buyuk GT", "buyuk_gt", 4.739f, 1.940f, 1.279f, 2.805f, 0.712f, 0.715f},
        {"Spor sedan", "spor_sedan", 4.775f, 1.897f, 1.455f, 2.880f, 0.692f, 0.692f},
        {"Uzun burunlu klasik", "uzun_burun_klasik", 4.453f, 1.657f, 1.242f, 2.438f, 0.660f, 0.660f},
        {"Italyan GT", "italyan_gt", 4.881f, 1.915f, 1.353f, 2.942f, 0.679f, 0.711f},
        {"Klasik muscle", "klasik_muscle", 5.283f, 1.946f, 1.351f, 2.972f, 0.690f, 0.690f},
        {"Ralli sedani", "ralli_sedan", 4.595f, 1.860f, 1.481f, 2.650f, 0.653f, 0.653f},
        {"Hafif donerli kupe", "hafif_kupe", 4.285f, 1.760f, 1.230f, 2.425f, 0.631f, 0.631f},
        {"80'ler koseli wagon", "koseli_wagon", 4.785f, 1.707f, 1.460f, 2.640f, 0.635f, 0.635f},
        {"Koseli arazi", "koseli_arazi", 4.631f, 1.790f, 2.033f, 2.794f, 0.800f, 0.800f},
        {"Kisa arazi", "kisa_arazi", 3.881f, 1.873f, 1.800f, 2.424f, 0.810f, 0.810f},
        {"Onden motorlu modern spor", "modern_spor", 4.492f, 1.877f, 1.239f, 2.710f, 0.653f, 0.690f},
        {"Kompakt crossover", "crossover", 4.420f, 1.865f, 1.606f, 2.660f, 0.724f, 0.724f},
        {"Aile SUV", "aile_suv", 4.905f, 1.971f, 1.746f, 2.930f, 0.772f, 0.772f},
    };
    int bad = 0;
    std::printf("%-26s %21s %21s %21s %21s %15s\n", "sinif (cm)", "uzunluk", "genislik", "yukseklik", "dingil", "lastik");
    for (auto& c : C) {
        Spec s = designSpec(*kit, int(&c - C.data()));
        Dimensions w{};
        w.length = c.L; w.width = c.W; w.height = c.H; w.wheelbase = c.WB; w.tyreFront = c.tyreF; w.tyreRear = c.tyreR;
        Dimensions r = measureDimensions(*kit, s);
        Spec fit = s;
        // Also exercise the fitting API on the saved design.
        fit.set(P_WHEELBASE,0); fit.set(P_WIDTH,0);
        const Dimensions fitted = fitDimensions(*kit, fit, w);
        const float afterFit[5] = {fitted.length, fitted.width, fitted.height, fitted.wheelbase, 0.5f * (fitted.tyreFront + fitted.tyreRear)};
        const float want[5] = {c.L, c.W, c.H, c.WB, 0.5f * (c.tyreF + c.tyreR)};
        const float got[5] = {r.length, r.width, r.height, r.wheelbase, 0.5f * (r.tyreFront + r.tyreRear)};
        std::printf("%-26s", c.name);
        bool ok = true;
        for (int i = 0; i < 5; ++i) {
            float d = (got[i] - want[i]) * 100;
            bool miss = !(std::fabs(d) <= 1.5f && std::fabs(afterFit[i] - want[i]) <= 0.015f);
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
            if (!verifyBake(m)) { std::printf("    TUTMADI: vmesh\n"); ++bad; }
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
