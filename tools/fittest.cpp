// fittest - mounts headlamps on every body and checks the fit:
//   every template (and some random lamps) x every body x factory / extreme lamp sliders:
//   the lamp must mount, its pocket must meet the cut edge of the sheet, and nothing of the lamp may pass
//   through the car (body, grille, bumper, engine bay, tyres).
//   The bodies are the generated ones the editor and the game use; FIT_KIT=1 checks the baked bodies of the kit.
//   Bumper designs are fitted the same way: openings must cut, their pockets may not meet anything else.
//   fittest <kit.vkit> [random lamps per body] [body] [--detail]
//   fittest <kit.vkit> 0 --cars N [--detail]      the finished cars instead: all designs and N random ones
#include "../core/vehgen.h"
#include "../core/vk_lamp.h"
#include "isect.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
using namespace vg;

struct Job { int body; std::string name; Spec s; };

static bool isLamp(const std::string& n) { return n.find("Headlamp") != std::string::npos; }
static bool isGrille(const std::string& n) { return n.find("Grille_") == 0 || n.find("Bay_Grille") == 0; }

static bool isFascia(const std::string& n) { return n.find("Bumper_F_") == 0 || n.find("Bumper_R_") == 0; }
static bool isTrim(const std::string& n) { return n.find("Bumper_F_Trim") == 0 || n.find("Bumper_R_Trim") == 0; }   // lips and strips sit in the cover on purpose

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("%s\n", err.c_str()); return 2; }
    int nRand = argc > 2 ? std::atoi(argv[2]) : 6, only = -1, cars = 0; bool detail = false;
    for (int i = 3; i < argc; ++i) { if (!std::strcmp(argv[i], "--detail")) detail = true; else if (!std::strcmp(argv[i], "--cars") && i + 1 < argc) cars = std::atoi(argv[++i]); else only = std::atoi(argv[i]); }
    std::vector<Job> jobs;
    const bool runtime = !std::getenv("FIT_KIT");
    const int nt = lampTemplateCount();
    static const float lay[][4] = {{0, 0, 0, 0}, {1, 1, 1, 1}, {-1, -1, -1, -1}, {1, -1, -1, 1}, {1, -1, 1, -1}};   // size, x, y, slant
    if (cars > 0) {      // the finished cars: every saved design, then random ones
        for (int i = 0; i < designCount(); ++i) { Spec q = designSpec(*kit, i); jobs.push_back({q.geti(P_BODY), std::string("tasarım ") + std::to_string(i) + " " + designName(i), q}); }
        for (int i = 0; i < cars; ++i) { Spec q = randomSpec(*kit, 5000u + 37u * unsigned(i)); jobs.push_back({q.geti(P_BODY), "tohum " + std::to_string(5000 + 37 * i) + " " + q.name, q}); }
    } else for (int b = 0; b < kitBodyCount(*kit); ++b) {
        if (only >= 0 && b != only) continue;
        for (int t = 0; t < nt + nRand; ++t) {
            Spec s = factorySpec(*kit, b);
            std::string nm;
            if (t < nt) { s.seti(P_HEADLAMP, t); nm = lampTemplateName(t); }
            else { LampSpec l = randomLamp(uint32_t(1000 * b + t)); s.lamp = saveLamp(l); s.seti(P_HEADLAMP, 255); nm = std::string("rastgele ") + std::to_string(1000 * b + t); }
            for (int k = 0; k < 5; ++k) {
                if (t >= nt && k) break;
                Spec q = s;
                q.set(P_HEAD_SIZE, lay[k][0]); q.set(P_HEAD_X, lay[k][1]); q.set(P_HEAD_Y, lay[k][2]); q.set(P_HEAD_SLANT, lay[k][3]);
                if (k == 1 || k == 3) { q.set(P_GRILLE_W, 1); q.set(P_GRILLE_H, 1); }
                jobs.push_back({b, nm + " / ayar " + std::to_string(k), q});
            }
        }
        static const float gl[][3] = {{0, 0, 0}, {1, 1, 1}, {-1, -1, -1}, {1, -1, 1}, {-1, 1, -1}};   // grille width, height, place
        for (int t = 0; t < kitModCount(*kit, MS_GRILLE); ++t) for (int k = 0; k < 5; ++k) {
            Spec q = factorySpec(*kit, b);
            q.seti(P_GRILLE, t); q.set(P_GRILLE_W, gl[k][0]); q.set(P_GRILLE_H, gl[k][1]); q.set(P_GRILLE_Y, gl[k][2]);
            jobs.push_back({b, std::string("ızgara ") + kitModName(*kit, MS_GRILLE, t) + " / ayar " + std::to_string(k), q});
        }
        if (runtime) for (int slot : {MS_BUMPER_F, MS_BUMPER_R}) for (int t = 0; t < kitModCount(*kit, slot); ++t) for (int k = 0; k < 4; ++k) {
            Spec q = factorySpec(*kit, b);
            q.seti(slot == MS_BUMPER_F ? P_BUMPER_F : P_BUMPER_R, t); q.set(slot == MS_BUMPER_F ? P_INTAKE : P_DIFFUSER, k == 1 ? 1.f : k == 2 ? -1.f : 0.f);
            if (k == 3) q.seti(P_BUMPER_KIND, 1 + t % 2);
            if (k == 1) { q.set(P_GRILLE_H, 1); q.set(P_GRILLE_Y, -1); }
            jobs.push_back({b, std::string(slot == MS_BUMPER_F ? "ön tampon " : "arka tampon ") + kitModName(*kit, slot, t) + " / ayar " + std::to_string(k), q});
        }
    }
    const int lod = std::getenv("FIT_LOD") ? std::atoi(std::getenv("FIT_LOD")) : 0;
    if (const char* f = std::getenv("FIT_JOB")) { std::vector<Job> k; for (auto& j : jobs) if (j.name.find(f) != std::string::npos) k.push_back(j); jobs.swap(k); }
    std::atomic<size_t> next{0}; std::mutex mtx;
    size_t unmounted = 0, crossing = 0; double msMax = 0, msSum = 0;
    std::map<std::string, std::pair<size_t, size_t>> pairs;   // pair -> cars, triangles
    auto work = [&]() {
        for (size_t i; (i = next++) < jobs.size();) {
            const Job& j = jobs[i];
            std::string e; GenOptions o; o.lod = lod; o.lampError = &e; o.runtimeBody = runtime;
            auto t0 = std::chrono::steady_clock::now();
            VehicleMesh m = assemble(*kit, j.s, o);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            bool mounted = false, grille = std::string(kitModName(*kit, MS_GRILLE, j.s.geti(P_GRILLE))) == "Kapalı Burun"; float zMin = 1e9f, lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
            for (auto& p : m.parts) if (isLamp(p.name) || isGrille(p.name) || (isFascia(p.name) && !isTrim(p.name))) { if (isLamp(p.name)) mounted = true; else if (isGrille(p.name)) grille = true; for (auto& v : p.verts) for (int c = 0; c < 3; ++c) { float x = c ? v.pos[c] : std::fabs(v.pos[c]); lo[c] = std::min(lo[c], x); hi[c] = std::max(hi[c], x); } }
            (void)zMin;
            std::map<std::string, size_t> found;
            if (mounted) {
                isect::Soup soup; int inLamp = -1;
                auto add = [&](const Part& p, bool mir, const float* off, const char* tag) {
                    if (isLamp(p.name) && p.name.find("Housing") == std::string::npos && p.name.find("Lens") == std::string::npos && p.name.compare(0, 4, "Bay_") != 0) return;   // inside the housing
                    bool inner = isLamp(p.name) && p.name.compare(0, 4, "Bay_") != 0;   // one object: its own fit is lamptest's job
                    for (auto& sm : p.submeshes) {
                        if (inner && inLamp < 0) inLamp = soup.addObject("Headlamp");
                        int ob = inner ? inLamp : soup.addObject(tag + p.name + "/" + m.materials[sm.material].name);
                        for (uint32_t t = 0; t < sm.indexCount; t += 3) {
                            isect::Tri tr; tr.obj = ob; float a[3] = {1e9f, 1e9f, 1e9f}, b[3] = {-1e9f, -1e9f, -1e9f};
                            for (int k = 0; k < 3; ++k) {
                                const Vertex& v = p.verts[p.indices[sm.firstIndex + t + k]];
                                float q[3] = {mir ? -v.pos[0] : v.pos[0], v.pos[1], v.pos[2]};
                                if (off) for (int c = 0; c < 3; ++c) q[c] += off[c];
                                tr.v[k] = {q[0], q[1], q[2]};
                                for (int c = 0; c < 3; ++c) { float x = c ? q[c] : std::fabs(q[c]); a[c] = std::min(a[c], x); b[c] = std::max(b[c], x); }
                            }
                            bool near_ = true;
                            for (int c = 0; c < 3; ++c) if (b[c] < lo[c] - 0.002f || a[c] > hi[c] + 0.002f) near_ = false;
                            if (near_) soup.tris.push_back(tr);
                        }
                    }
                };
                for (auto& p : m.parts) add(p, false, nullptr, "");
                for (int k = 0; k < 2; ++k) for (auto& p : m.wheel) add(p, m.wheels[k].leftSide, m.wheels[k].pos, "Teker:");
                auto r = isect::count(soup, 0.03f, 0.0005f, false);
                for (auto& h : r.hits) {
                    const std::string &a = soup.names[h.a], &b = soup.names[h.b];
                    auto mine = [](const std::string& n) { return isLamp(n) || isGrille(n) || (isFascia(n) && !isTrim(n)); };
                    bool ma = mine(a), mb = mine(b);
                    if ((isTrim(a) && isFascia(b)) || (isTrim(b) && isFascia(a))) continue;
                    if ((!ma && !mb) || (isLamp(a) && isLamp(b))) continue;     // inside the lamp: checked by lamptest
                    std::string key = ma ? a + " x " + b : b + " x " + a;
                    found[key]++;
                    if (detail && found[key] <= 3) {
                        const auto& T = soup.tris[h.ta];
                        std::lock_guard<std::mutex> g(mtx);
                        const auto& U = soup.tris[h.tb];
                        std::printf("    %s %s @ %.4f %.4f %.4f\n", j.name.c_str(), key.c_str(), h.p.x, h.p.y, h.p.z);
                        for (auto* q : {&T, &U}) std::printf("        (%.4f %.4f %.4f) (%.4f %.4f %.4f) (%.4f %.4f %.4f)\n", q->v[0].x, q->v[0].y, q->v[0].z, q->v[1].x, q->v[1].y, q->v[1].z, q->v[2].x, q->v[2].y, q->v[2].z);
                    }
                }
            }
            std::lock_guard<std::mutex> g(mtx);
            msMax = std::max(msMax, ms); msSum += ms;
            if (!mounted || !grille || !e.empty()) { ++unmounted; std::printf("  TAKILMADI %-8s %s: %s\n", kitBodyName(*kit, j.body), j.name.c_str(), e.c_str()); }
            if (!found.empty()) {
                ++crossing;
                for (auto& f : found) { auto& p = pairs[std::string(kitBodyName(*kit, j.body)) + ": " + f.first]; p.first++; p.second += f.second; }
                if (detail) for (auto& f : found) std::printf("  KESİŞME %-8s %s: %s (%zu)\n", kitBodyName(*kit, j.body), j.name.c_str(), f.first.c_str(), f.second);
            }
        }
    };
    unsigned nth = std::max(1u, std::min(5u, std::thread::hardware_concurrency()));
    if (const char* t = std::getenv("FIT_THREADS")) nth = std::max(1, std::atoi(t));
    std::vector<std::thread> th;
    for (unsigned i = 0; i < nth; ++i) th.emplace_back(work);
    for (auto& t : th) t.join();
    std::vector<std::pair<size_t, std::string>> v;
    for (auto& p : pairs) v.push_back({p.second.first, p.first + "  (" + std::to_string(p.second.second) + " üçgen)"});
    std::sort(v.rbegin(), v.rend());
    for (size_t i = 0; i < v.size() && i < 40; ++i) std::printf("  %3zu araçta %s\n", v[i].first, v[i].second.c_str());
    std::printf("fittest: %zu araç, %zu takılmayan, %zu kesişen, kurma ort. %.0f ms, en çok %.0f ms\n", jobs.size(), unmounted, crossing, msSum / std::max<size_t>(1, jobs.size()), msMax);
    return (unmounted || crossing) ? 1 : 0;
}
