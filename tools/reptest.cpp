// reptest - the same recipe must always give the same car: a game sends the recipe, not the mesh. Builds a set of
// cars once in order, then again in other orders with several at a time, and compares every part bit by bit.
//   reptest <kit.vkit> [body] [lod = 0] [rounds = 2] [threads = 4]
#include "../core/vehgen.h"
#include "../core/vk_lamp.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>
using namespace vg;

static uint64_t fnv(uint64_t h, const void* d, size_t n) { auto* p = static_cast<const unsigned char*>(d); for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull; return h; }
using Sig = std::vector<std::pair<std::string, uint64_t>>;
static Sig signature(const VehicleMesh& m) {
    Sig s;
    for (auto& p : m.parts) {
        uint64_t h = 1469598103934665603ull;
        for (auto& v : p.verts) { h = fnv(h, v.pos, sizeof v.pos); h = fnv(h, v.nrm, sizeof v.nrm); }
        h = fnv(h, p.indices.data(), p.indices.size() * sizeof p.indices[0]);
        s.push_back({p.name, h});
    }
    return s;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: reptest <kit.vkit> [body] [lod] [rounds] [threads]\n"); return 0; }
    std::string err; auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("kit: %s\n", err.c_str()); return 1; }
    const int body = argc > 2 ? std::atoi(argv[2]) : 0, lod = argc > 3 ? std::atoi(argv[3]) : 0, rounds = argc > 4 ? std::atoi(argv[4]) : 2, nth = argc > 5 ? std::atoi(argv[5]) : 4;
    std::vector<Spec> cars;
    for (int k = 0; k < 24; ++k) {
        Spec s = factorySpec(*kit, body); std::mt19937 rng(unsigned(100 * body + k)); auto u = [&]() { return float(rng() % 2001) / 1000.f - 1.f; };
        s.seti(P_HEADLAMP, k % lampTemplateCount()); s.set(P_HEAD_SIZE, u()); s.set(P_HEAD_X, u()); s.set(P_HEAD_SLANT, u());
        s.seti(P_GRILLE, k % kitModCount(*kit, MS_GRILLE)); s.set(P_GRILLE_W, u()); s.set(P_GRILLE_H, u());
        s.seti(P_BUMPER_F, k % kitModCount(*kit, MS_BUMPER_F)); s.set(P_INTAKE, u());
        if (k % 2) { s.set(P_WHEELBASE, 0.5f * u()); s.set(P_WIDTH, 0.5f * u()); s.seti(P_STYLE, 1 + k % 11); }
        cars.push_back(s);
    }
    std::vector<Sig> ref(cars.size()); std::map<std::string, int> bad; std::mutex mtx; int wrong = 0;
    for (int r = 0; r <= rounds; ++r) {
        std::vector<size_t> order(cars.size()); for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        if (r) std::shuffle(order.begin(), order.end(), std::mt19937(unsigned(r)));
        std::atomic<size_t> next{0};
        auto work = [&]() {
            for (size_t i; (i = next++) < order.size();) {
                GenOptions o; o.lod = lod; o.runtimeBody = true;
                Sig s = signature(assemble(*kit, cars[order[i]], o));
                if (!r) { ref[order[i]] = std::move(s); continue; }
                const Sig& a = ref[order[i]];
                if (a == s) continue;
                std::lock_guard<std::mutex> l(mtx); ++wrong; std::string d;
                for (size_t p = 0; p < std::max(a.size(), s.size()); ++p) if (p >= a.size() || p >= s.size() || a[p] != s[p]) { std::string n = p < a.size() ? a[p].first : s[p].first; ++bad[n]; if (d.size() < 150) d += " " + n; }
                std::printf("  FARKLI tur %d arac %zu:%s\n", r, order[i], d.c_str());
            }
        };
        std::vector<std::thread> th; for (int t = 0; t < (r ? nth : 1); ++t) th.emplace_back(work);
        for (auto& t : th) t.join();
    }
    // one recipe again and again: nothing kept, sheets kept, several at once; other recipes in between push it out of the body cache
    for (int k = 0; k < 4 * rounds; ++k) {
        const size_t c = size_t(k % 2 ? 3 : 0);
        std::vector<std::thread> t2;
        for (int j = 0; j < 9; ++j) t2.emplace_back([&, j] { GenOptions o; o.lod = 3; o.runtimeBody = true; Spec q = cars[1]; q.set(P_WHEELBASE, -1.f + 0.02f * float(9 * k + j)); assemble(*kit, q, o); if (j == 4) clearAssembleCache(); });
        for (auto& t : t2) t.join();
        for (int warm = 0; warm < 2; ++warm) {
            GenOptions o; o.lod = lod; o.runtimeBody = true; Sig s = signature(assemble(*kit, cars[c], o));
            if (s == ref[c]) continue;
            ++wrong; for (size_t p = 0; p < std::min(s.size(), ref[c].size()); ++p) if (s[p] != ref[c][p]) ++bad[s[p].first];
            std::printf("  FARKLI ayni tarif, tekrar %d (%s)\n", k, warm ? "onbellekten" : "bastan");
        }
    }
    for (auto& b : bad) std::printf("  %4d kez %s\n", b.second, b.first.c_str());
    std::printf("reptest: govde %d, %zu arac x %d tur, %d farkli\n", body, cars.size(), rounds, wrong);
    return wrong ? 1 : 0;
}
