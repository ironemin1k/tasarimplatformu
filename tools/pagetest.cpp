// pagetest.cpp - builds every car drawn in the built-in pages with every alternative of its lamp, grille, bumpers and
// tail lamp, and a few mixtures of them, and lists what does not hold: a line that cannot be read, a lamp that finds no
// room on its nose or had to move far to find it, a grille or a tail lamp that is missing, a light that is not there.
//
//   pagetest valtorre.vkit [lod] [mixtures per page] [first page] [last page]
#include "../core/vehgen.h"
#include "../core/vk_pages.h"
#include "../core/vk_fascia.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>
using namespace vg;

int main(int argc, char** argv) {
    auto kit = loadKitFile(argc > 1 ? argv[1] : "valtorre.vkit");
    if (!kit) { std::fprintf(stderr, "kit yok\n"); return 2; }
    const int lod = argc > 2 ? std::atoi(argv[2]) : 2, mix = argc > 3 ? std::atoi(argv[3]) : 4, p0 = argc > 4 ? std::atoi(argv[4]) : 1, p1 = argc > 5 ? std::atoi(argv[5]) : pageCount() - 1;
    static const char* const part[PG_PARTS] = {"far", "ızgara", "ön", "arka", "stop"};
    struct Job { int page; int alt[PG_PARTS]; std::string what; };
    std::vector<Job> jobs;
    for (int p = p0; p <= p1; ++p) {
        jobs.push_back({p, {0, 0, 0, 0, 0}, "ilk"});
        for (int t = 0; t < PG_PARTS; ++t) for (int a = 1; a < pageAlternatives(p, t); ++a) { Job j{p, {0, 0, 0, 0, 0}, std::string(part[t]) + " " + std::to_string(a + 1)}; j.alt[t] = a; jobs.push_back(j); }
        std::mt19937 rng(unsigned(p) * 7919u);
        for (int k = 0; k < mix; ++k) { Job j{p, {0, 0, 0, 0, 0}, "karışık"}; for (int t = 0; t < PG_PARTS; ++t) { j.alt[t] = int(rng() % unsigned(pageAlternatives(p, t))); j.what += " " + std::to_string(j.alt[t] + 1); } jobs.push_back(j); }
    }
    std::atomic<size_t> next{0}; std::atomic<int> bad{0}, moved{0}, lost{0}; std::mutex mx;
    auto work = [&] {
        for (size_t i; (i = next++) < jobs.size();) {
            const Job& j = jobs[i]; Spec s;
            if (!pageSpec(j.page, s)) { ++bad; continue; }
            for (int t = 0; t < PG_PARTS; ++t) s.seti(pageParam(t), 255 - j.alt[t]);
            GenOptions o; o.lod = lod; o.runtimeBody = true; std::string err; o.lampError = &err;
            const VehicleMesh m = assemble(*kit, s, o);
            bool lamp = false, tail = false, grille = false;
            for (auto& p : m.parts) { lamp |= p.name.rfind("Headlamp", 0) == 0 || p.name.rfind("Lamp_", 0) == 0; tail |= p.name.rfind("Taillamp", 0) == 0; grille |= p.name.rfind("Grille", 0) == 0; }
            // every light the car needs has to be there on both sides: beam and turn signal in front; tail, brake, turn and reverse behind
            int seen[6] = {0, 0, 0, 0, 0, 0};
            for (auto& p : m.parts) {
                const bool back = p.name.rfind("Taillamp", 0) == 0, front = p.name.rfind("Headlamp", 0) == 0 || p.name.rfind("Lamp_", 0) == 0;
                if (!back && !front) continue;
                const int side = p.name.back() == 'L' ? 1 : p.name.back() == 'R' ? 2 : 0;
                for (auto& sm : p.submeshes) if (sm.indexCount) {
                    const auto fl = m.materials[size_t(sm.material)].flags;
                    if (front) { if (fl & MF_LIGHT_HEAD) seen[0] |= side; if (fl & MF_LIGHT_INDICATOR) seen[1] |= side; }
                    else { if (fl & MF_LIGHT_TAIL) seen[2] |= side; if (fl & MF_LIGHT_BRAKE) seen[3] |= side; if (fl & MF_LIGHT_INDICATOR) seen[4] |= side; if (fl & MF_LIGHT_REVERSE) seen[5] |= side; }
                }
            }
            static const char* const light[6] = {"far huzmesi", "ön sinyal", "arka park", "fren", "arka sinyal", "geri vites"};
            std::string dark; for (int k = 0; k < 6; ++k) if (seen[k] != 3) dark += std::string(" | ") + light[k] + " yok";
            if (!dark.empty()) { ++bad; std::lock_guard<std::mutex> g(mx); std::printf("IŞIK  %-12s %s%s\n", pageNames()[j.page], j.what.c_str(), dark.c_str()); }
            const Drawing* d = drawn(s);
            const bool noLamp = !lamp, noTail = !tail, noGrille = d && d->hasGrille && !d->grille.o.empty() && !grille;
            const bool shifted = lamp && !err.empty();
            if (d) for (const FasciaDesign* f : {&d->front, &d->rear}) for (auto& w : takeLostOpenings(f)) { ++lost; std::lock_guard<std::mutex> g(mx); std::printf("DELİK %-12s %s | %s\n", pageNames()[j.page], j.what.c_str(), w.c_str()); }
            if (noLamp || noTail || noGrille) ++bad; else if (shifted) ++moved; else continue;
            std::lock_guard<std::mutex> g(mx);
            std::printf("%s %-12s %s%s%s%s %s\n", noLamp || noTail || noGrille ? "HATA" : "not ", pageNames()[j.page], j.what.c_str(), noLamp ? " | far yok" : "", noTail ? " | stop yok" : "", noGrille ? " | ızgara yok" : "", err.c_str());
        }
    };
    std::vector<std::thread> th; for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency()); ++k) th.emplace_back(work);
    for (auto& t : th) t.join();
    std::printf("%zu araç: %d hatalı, %d farı yer değiştirdi, %d tampon açıklığı kesilemedi, %d okunamayan satır\n", jobs.size(), bad.load(), moved.load(), lost.load(), pageFaults());
    return bad || lost || pageFaults() ? 1 : 0;
}
