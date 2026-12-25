// gensweep - random recipes through the runtime body generator: every archetype, every shape slider at random
// (a third of them at the ends of their range). A car fails when it cannot be built, has NaN, misses a panel,
// puts body metal inside a tyre or drags on the ground. Prints the worst cars so they can be looked at.
//   gensweep <kit.vkit> [cars per body = 12] [lod = 2] [seed = 1] [body]
#include "../core/vehgen.h"
#include "dent.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>
using namespace vg;

static bool recipeParam(int p) {
    if (p == P_FRONT_OH || p == P_REAR_OH || p == P_WHEELBASE || p == P_WIDTH || p == P_ROOF || p == P_RIDE) return true;
    // the tail lamp's finish (trim, lens) changes no shape: left out, so the sweep draws the same cars as before it existed
    return (p >= P_NOSE_H && p <= P_PLAN_TAPER) || (p >= P_TYRE_D && p < P_COUNT && p != P_TAIL_TRIM && p != P_TAIL_LENS && p != P_PAGE && p != P_HAND);
}

// Cabin and tubs that stand out of the skin: the top of the exterior as a height map (2.5 cm cells), and every
// inner vertex that lies above all the skin around it.
static int pokesOut(const VehicleMesh& m, bool verbose) {
    const float c = 0.025f;
    const int NX = int((m.bmax[0] - m.bmin[0]) / c) + 3, NZ = int((m.bmax[2] - m.bmin[2]) / c) + 3;
    std::vector<float> top(size_t(NX) * size_t(NZ), -1e9f);
    auto inner = [](const Part& p) { return p.name == "Interior" || p.name == "Underbody" || p.name == "Engine"; };
    for (auto& p : m.parts) {
        if (inner(p)) continue;
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            const float *A = p.verts[p.indices[i]].pos, *B = p.verts[p.indices[i + 1]].pos, *C = p.verts[p.indices[i + 2]].pos;
            float e = std::max({std::hypot(A[0] - B[0], A[2] - B[2]), std::hypot(A[0] - C[0], A[2] - C[2]), std::hypot(B[0] - C[0], B[2] - C[2])});
            int n = std::max(1, int(std::ceil(e / (0.7f * c))));
            for (int a = 0; a <= n; ++a) for (int b = 0; a + b <= n; ++b) {
                float u = float(a) / n, v = float(b) / n, w = 1 - u - v;
                int x = int((w * A[0] + u * B[0] + v * C[0] - m.bmin[0]) / c) + 1, z = int((w * A[2] + u * B[2] + v * C[2] - m.bmin[2]) / c) + 1;
                if (x < 0 || z < 0 || x >= NX || z >= NZ) continue;
                float& t = top[size_t(z) * size_t(NX) + size_t(x)];
                t = std::max(t, w * A[1] + u * B[1] + v * C[1]);
            }
        }
    }
    int bad = 0;
    for (auto& p : m.parts) {
        if (!inner(p)) continue;
        for (auto& v : p.verts) {
            int x = int((v.pos[0] - m.bmin[0]) / c) + 1, z = int((v.pos[2] - m.bmin[2]) / c) + 1;
            bool above = x > 0 && z > 0 && x + 1 < NX && z + 1 < NZ;
            for (int dx = -1; dx <= 1 && above; ++dx) for (int dz = -1; dz <= 1 && above; ++dz)
                above = top[size_t(z + dz) * size_t(NX) + size_t(x + dx)] < v.pos[1] - 0.012f;
            if (!above) continue;
            if (verbose && bad < 6) std::printf("     %s sacin ustunde: (%.3f %.3f %.3f)\n", p.name.c_str(), double(v.pos[0]), double(v.pos[1]), double(v.pos[2]));
            ++bad;
        }
    }
    return bad;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: gensweep <kit.vkit> [cars per body] [lod] [seed] [body]\n"); return 0; }
#ifdef _WIN32
    _putenv("VG_RECIPE=1");
#else
    setenv("VG_RECIPE", "1", 1);
#endif
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("kit: %s\n", err.c_str()); return 1; }
    // gensweep <kit> one <body> <lod> --set id=v ...   builds that one car (verbose checks)
    std::vector<std::string> sets;
    bool one = argc > 2 && std::string(argv[2]) == "one";
    for (int i = 3; i + 1 < argc; ++i) if (std::string(argv[i]) == "--set") sets.push_back(argv[++i]);
    int perBody = one ? 1 : argc > 2 ? std::atoi(argv[2]) : 12, lod = argc > 4 && one ? std::atoi(argv[4]) : argc > 3 && !one ? std::atoi(argv[3]) : 2;
    unsigned seed = !one && argc > 4 ? unsigned(std::atoi(argv[4])) : 1u;
    int only = one ? std::atoi(argv[3]) : argc > 5 ? std::atoi(argv[5]) : -1;
    if (one) {
#ifdef _WIN32
        _putenv("GS_VERBOSE=1");
#else
        setenv("GS_VERBOSE", "1", 1);
#endif
    }
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> U(0.f, 1.f);
    int fails = 0, total = 0, lampMiss = 0;
    double tSum = 0, tMax = 0;
    for (int b = 0; b < kitBodyCount(*kit); ++b) {
        if (only >= 0 && b != only) continue;
        int bodyFails = 0;
        rng.seed(seed * 1009u + unsigned(b));   // every body its own cars, also when the bodies run side by side
        for (int n = 0; n < perBody; ++n) {
            Spec s = factorySpec(*kit, b);
            std::string set;
            for (auto& kv : sets) {
                auto e = kv.find('=');
                for (int p = 0; e != std::string::npos && p < P_COUNT; ++p) if (kv.substr(0, e) == paramInfo(p).id) s.set(p, float(std::atof(kv.c_str() + e + 1)));
            }
            for (int p = 0; p < P_COUNT && !one; ++p) {
                if (!recipeParam(p)) continue;
                const ParamInfo& pi = paramInfo(p);
                float lo = pi.minV, hi = pi.maxV;
                if (p >= P_NOSE_H) { lo = -1.f; hi = 1.f; }
                float r = U(rng);
                float v = r < 0.17f ? lo : r < 0.34f ? hi : lo + (hi - lo) * U(rng);
                if (U(rng) < 0.35f) v = 0.f;   // many sliders left alone, as a player would
                s.set(p, v);
                if (v != 0.f) { char t[48]; std::snprintf(t, sizeof(t), " --set %s=%.3g", pi.id, double(s.get(p))); set += t; }
            }
            if (!one) {   // the style (0 = the archetype's own), the doors and the paint split
                int st = int(U(rng) * float(paramInfo(P_STYLE).enumCount)) % paramInfo(P_STYLE).enumCount;
                if (const char* f = std::getenv("GS_STYLE")) st = std::atoi(f);
                s.seti(P_STYLE, st);
                if (U(rng) < 0.3f) s.seti(P_DOORS, U(rng) < 0.5f ? 1 : 2);
                if (U(rng) < 0.3f) s.seti(P_TWOTONE, 1);
                for (int p : {P_STYLE, P_DOORS, P_TWOTONE}) if (s.geti(p)) { char t[48]; std::snprintf(t, sizeof(t), " --set %s=%d", paramInfo(p).id, s.geti(p)); set += t; }
            }
            GenOptions o; o.lod = lod; o.runtimeBody = true;
            std::string lampErr; o.lampError = &lampErr;
            auto t0 = std::chrono::high_resolution_clock::now();
            VehicleMesh m = assemble(*kit, s, o);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
            tSum += ms; tMax = std::max(tMax, ms); ++total;
            std::vector<std::string> why;
            bool hasBody = false, hasHood = false, hasDoor = false, nan = false;
            float groundY = 1e9f;
            for (auto& p : m.parts) {
                if (p.name == "Body") hasBody = true;
                if (p.name == "Hood") hasHood = true;
                if (p.name.rfind("Door_", 0) == 0) hasDoor = true;
                for (auto& v : p.verts) {
                    for (int k = 0; k < 3; ++k) if (!std::isfinite(v.pos[k]) || !std::isfinite(v.nrm[k])) nan = true;
                    if (p.name == "Body") groundY = std::min(groundY, v.pos[1]);
                }
            }
            if (!hasBody || !hasHood || !hasDoor) why.push_back(std::string("eksik panel:") + (hasBody ? "" : " govde") + (hasHood ? "" : " kaput") + (hasDoor ? "" : " kapi"));
            if (nan) why.push_back("NaN");
            if (groundY < 0.05f) {
                char t[160]; std::snprintf(t, sizeof(t), "yere cok yakin %.3f", double(groundY));
                for (auto& p : m.parts) if (p.name == "Body") for (auto& sm : p.submeshes) for (uint32_t i = 0; i < sm.indexCount; ++i) {
                    const float* q = p.verts[p.indices[sm.firstIndex + i]].pos;
                    if (q[1] == groundY) { std::snprintf(t, sizeof(t), "yere cok yakin %.3f: %s (%.2f %.2f)", double(groundY), m.materials[size_t(sm.material)].name.c_str(), double(q[0]), double(q[2])); i = sm.indexCount; }
                } why.push_back(t); }
            // body metal inside a tyre
            int inside = 0;
            for (int w = 0; w < 4; ++w) {
                const WheelInstance& wi = m.wheels[w];
                const std::vector<Part>& wp = wi.front ? m.wheel : m.wheelRear;
                float R = wi.front ? m.wheelRadius : m.wheelRadiusRear, x0 = 1e9f, x1 = -1e9f;
                for (auto& p : wp) for (auto& v : p.verts) { x0 = std::min(x0, v.pos[0]); x1 = std::max(x1, v.pos[0]); }
                float half = 0.5f * (x1 - x0), cx = wi.pos[0] + (wi.leftSide ? -1.f : 1.f) * 0.5f * (x0 + x1);
                for (auto& p : m.parts) {
                    if (p.kind != PK_STATIC && p.kind != PK_DOOR) continue;
                    for (auto& v : p.verts) {
                        float dy = v.pos[1] - wi.pos[1], dz = v.pos[2] - wi.pos[2];
                        if (std::fabs(v.pos[0] - cx) < half - 0.008f && dy * dy + dz * dz < (R - 0.012f) * (R - 0.012f)) {
                            if (std::getenv("GS_VERBOSE") && inside < 6)
                                std::printf("     %s teker %d: (%.3f %.3f %.3f) tekere %.3f, merkez x %.3f yari %.3f\n", p.name.c_str(), w, double(v.pos[0]), double(v.pos[1]), double(v.pos[2]),
                                            double(std::sqrt(dy * dy + dz * dz)), double(cx), double(half));
                            ++inside;
                        }
                    }
                }
            }
            if (inside) { char t[64]; std::snprintf(t, sizeof(t), "lastik icinde %d nokta", inside); why.push_back(t); }
            if (int k = pokesOut(m, std::getenv("GS_VERBOSE") != nullptr)) { char t[64]; std::snprintf(t, sizeof(t), "ic parca sacin ustunde %d nokta", k); why.push_back(t); }
            if (int k = countDents(m, std::getenv("SWEEP_DEBUG") != nullptr)) why.push_back("ezik sac " + std::to_string(k));
            if (!lampErr.empty()) { ++lampMiss; why.push_back("farsiz: " + lampErr); }
            if (!why.empty()) {
                ++fails; ++bodyFails;
                std::printf("  HATA %s #%d (%.0f ms):", kitBodyName(*kit, b), n, ms);
                for (auto& w : why) std::printf(" [%s]", w.c_str());
                std::printf("\n     AracStudyosu --gen --preset %d%s\n", b, set.c_str());
            }
        }
        std::printf("%-8s %d araba, %d hata\n", kitBodyName(*kit, b), perBody, bodyFails);
        std::fflush(stdout);
    }
    std::printf("toplam %d araba, %d hata, %d farsiz | kurulum ort %.0f ms, en uzun %.0f ms\n", total, fails, lampMiss, tSum / std::max(1, total), tMax);
    return fails ? 2 : 0;
}
