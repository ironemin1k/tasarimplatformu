// damagetest - checks the damage output (core/vk_damage) on every archetype and every body style.
//   damagetest <kit.vkit> [lod = 1] [body | car.vveh]
// Glass: shards cover their pane exactly and are closed. Hulls: convex, closed, the mesh inside them. Pieces: every part
// belongs to one, every piece is held. Panels: no edge longer than asked, the surface area unchanged.
#include "../core/vk_damage.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
using namespace vg;

static double area(const Part& p, float* longest = nullptr) {
    double A = 0;
    for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
        const float *a = p.verts[p.indices[i]].pos, *b = p.verts[p.indices[i + 1]].pos, *c = p.verts[p.indices[i + 2]].pos;
        double u[3], v[3];
        for (int k = 0; k < 3; ++k) { u[k] = double(b[k]) - a[k]; v[k] = double(c[k]) - a[k]; }
        double x = u[1] * v[2] - u[2] * v[1], y = u[2] * v[0] - u[0] * v[2], z = u[0] * v[1] - u[1] * v[0];
        A += 0.5 * std::sqrt(x * x + y * y + z * z);
        if (longest) for (auto e : {std::make_pair(a, b), std::make_pair(b, c), std::make_pair(c, a)}) *longest = std::max(*longest, std::sqrt((e.first[0] - e.second[0]) * (e.first[0] - e.second[0]) + (e.first[1] - e.second[1]) * (e.first[1] - e.second[1]) + (e.first[2] - e.second[2]) * (e.first[2] - e.second[2])));
    }
    return A;
}
// edges (by position) not used once in each direction, and the enclosed volume
static int openEdges(const std::vector<std::array<float, 3>>& P, const std::vector<uint32_t>& I, double* vol) {
    std::map<std::array<float, 3>, int> id; std::vector<int> m;
    for (auto& p : P) m.push_back(id.emplace(p, int(id.size())).first->second);
    std::map<std::pair<int, int>, int> e; *vol = 0;
    for (size_t i = 0; i + 2 < I.size(); i += 3) {
        const auto &a = P[I[i]], &b = P[I[i + 1]], &c = P[I[i + 2]];
        const auto& o = P[0];
        double u[3], v[3], w[3]; for (size_t k = 0; k < 3; ++k) { u[k] = double(a[k]) - o[k]; v[k] = double(b[k]) - o[k]; w[k] = double(c[k]) - o[k]; }
        *vol += (u[0] * (v[1] * w[2] - v[2] * w[1]) + u[1] * (v[2] * w[0] - v[0] * w[2]) + u[2] * (v[0] * w[1] - v[1] * w[0])) / 6;
        int t[3] = {m[I[i]], m[I[i + 1]], m[I[i + 2]]};
        for (int k = 0; k < 3; ++k) if (t[k] != t[(k + 1) % 3]) { ++e[{t[k], t[(k + 1) % 3]}]; --e[{t[(k + 1) % 3], t[k]}]; }
    }
    int bad = 0; for (auto& x : e) if (x.second > 0) ++bad;
    return bad;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: damagetest <kit.vkit> [lod] [body]\n"); return 0; }
    std::string err; auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("kit: %s\n", err.c_str()); return 1; }
    int lod = argc > 2 ? std::atoi(argv[2]) : 1, only = argc > 3 ? std::atoi(argv[3]) : -1, bad = 0, cars = 0;
    auto now = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    Spec own; const bool file = argc > 3 && std::strstr(argv[3], ".vveh");
    if (file) { if (!loadSpecFile(argv[3], own, &err)) { std::printf("%s: %s\n", argv[3], err.c_str()); return 1; } only = own.geti(P_BODY); }
    for (int b = 0; b < kitBodyCount(*kit); ++b) {
        if (only >= 0 && b != only) continue;
        for (int st = 0; st < paramInfo(P_STYLE).enumCount; ++st) {
            if (file && st) break;
            if (!file && st && (st - 1) % kitBodyCount(*kit) != b) continue;   // each style once, spread over the bodies
            Spec s = file ? own : factorySpec(*kit, b); if (!file) s.seti(P_STYLE, st);
            GenOptions o; o.lod = lod; o.runtimeBody = true;
            VehicleMesh m = assemble(*kit, s, o); ++cars;
            std::vector<std::string> why; char t[200];
            double t0 = now();
            auto D = buildDamage(m);
            double tD = now() - t0;
            DamageState state(D);
            if (D.empty() || state.connectedToShell(-1) || state.intact(0, 0))
                why.push_back("gecersiz sasi");
            for (int i = 1; i < int(D.size()); ++i) {
                state.reset();
                if (!state.connectedToShell(i)) why.push_back(D[i].name + " kopuk basladi");
                const int count = int(D[i].attach.size());
                for (int j = 0; j < count; ++j) {
                    constexpr float dt = 1.f / 120;
                    const float limit = D[i].attach[j].breakForce * dt;
                    const bool last = j + 1 == count;
                    if (!state.intact(i,j) || state.applyImpulse(i,j,limit,0) != BreakEvent::Unchanged ||
                        state.applyImpulse(i,j,0.9f*limit,dt) != BreakEvent::Unchanged ||
                        state.applyImpulse(i,j,1.1f*limit,dt) != (last ? BreakEvent::Detached : BreakEvent::Broken) ||
                        state.intact(i,j) || state.applyImpulse(i,j,2*limit,dt) != BreakEvent::Unchanged ||
                        state.connectedToShell(i) == last) why.push_back(D[i].name + " kopma esigi");
                }
                for (int child = 1; child < int(D.size()); ++child)
                    if (D[child].parent == i && (state.connectedToShell(child) || !state.intact(child,0)))
                        why.push_back(D[child].name + " yanlis tasiyici");
            }
            std::vector<int> seen(m.parts.size(), 0); size_t hulls = 0; float worst = 0; double mass = 0;
            for (auto& q : D) {
                mass += q.mass; hulls += q.hulls.size();
                for (int i : q.parts) ++seen[size_t(i)];
                if (q.parent >= 0 && q.attach.empty()) why.push_back(q.name + " baglantisiz");
                if (q.hulls.empty()) why.push_back(q.name + " carpisma govdesiz");
                for (auto& h : q.hulls) {
                    worst = std::max(worst, h.error);
                    std::vector<std::array<float, 3>> P; for (size_t i = 0; i < h.points.size(); i += 3) P.push_back({h.points[i], h.points[i + 1], h.points[i + 2]});
                    double v; if (openEdges(P, h.indices, &v)) why.push_back(q.name + " govdesi acik");
                    if (v <= 0) why.push_back(q.name + " govdesi ters");
                    for (size_t i = 0; i + 2 < h.indices.size(); i += 3) {   // convex: no point above any face
                        auto &a = P[h.indices[i]], &c = P[h.indices[i + 1]], &d = P[h.indices[i + 2]]; double u[3], w[3], n[3];
                        for (size_t k = 0; k < 3; ++k) { u[k] = double(c[k]) - a[k]; w[k] = double(d[k]) - a[k]; }
                        n[0] = u[1] * w[2] - u[2] * w[1]; n[1] = u[2] * w[0] - u[0] * w[2]; n[2] = u[0] * w[1] - u[1] * w[0]; double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                        if (l < 1e-9) continue;
                        for (auto& p : P) if ((n[0] * (double(p[0]) - a[0]) + n[1] * (double(p[1]) - a[1]) + n[2] * (double(p[2]) - a[2])) / l > 2e-4) { why.push_back(q.name + " govdesi disbukey degil"); i = h.indices.size(); break; }
                    }
                }
            }
            for (size_t i = 0; i < seen.size(); ++i) if (seen[i] != 1 && !m.parts[i].indices.empty()) why.push_back(m.parts[i].name + " bir parcaya ait degil");
            if (worst > 0.03f) { std::snprintf(t, sizeof(t), "sac govdeden %.0f mm tasiyor", double(worst * 1000)); why.push_back(t); }
            auto panes = findPanes(m); size_t shards = 0; double tSmax = 0;
            ShatterOptions pattern; pattern.seed = 7;
            double start = now();
            auto ready = prepareGlass(m, pattern);
            const double prepareMs = now() - start;
            GlassState first(ready), second(ready);
            if (ready->size() != panes.size() || first.breakPane(panes.size())) {
                std::printf("cam tablosu bozuk\n"); return 2;
            }
            size_t activations = 0;
            start = now();
            for (int pass = 0; pass < 10000; ++pass) {
                first.reset();
                for (size_t i = 0; i < panes.size(); ++i)
                    activations += first.breakPane(i) != nullptr;
            }
            const double activateUs = (now() - start) * 1000 / 10000;
            if (activations != 10000 * panes.size()) why.push_back("eksik cam etkinlestirme");
            std::printf("glass load %.2f ms, reset + activate all %.3f us (CPU state only)\n",prepareMs,activateUs);
            bool roof = false; for (const auto& p : m.parts) for (const auto& sm : p.submeshes) if (sm.indexCount && m.materials[sm.material].name.rfind("Headliner",0) == 0) roof = true;      // an open car has its windscreen only
            if (panes.size() < (roof ? 4u : 1u)) why.push_back("cam eksik");
            for (auto& g : panes) for (int hit = 0; hit < 2; ++hit) {
                ShatterOptions so; so.seed = 7 + unsigned(hit); so.hasImpact = hit == 1; for (int k = 0; k < 3; ++k) so.impact[k] = g.center[k];
                const size_t index = size_t(&g - panes.data());
                if (!hit && (first.breakPane(index) || !second.intact(index) ||
                    second.breakPane(index) != &(*ready)[index] || second.intact(index) ||
                    (*ready)[index].pane.tris != g.tris)) why.push_back("cam durumu paylasildi");
                double t1 = now();
                std::vector<Shard> dynamic;
                if (hit) dynamic = shatterPane(m, g, so);
                const auto& S = hit ? dynamic : (*ready)[index].shards;
                tSmax = std::max(tSmax, now() - t1);
                double A = 0; int open = 0, flipped = 0;
                for (auto& x : S) {
                    A += x.area; ++shards;
                    std::vector<std::array<float, 3>> P; for (auto& v : x.mesh.verts) P.push_back({v.pos[0], v.pos[1], v.pos[2]});
                    double v; open += openEdges(P, x.mesh.indices, &v) != 0; flipped += v < 0 && x.area > 1e-5;
                }
                if (std::fabs(A - g.area) > 2e-4 * g.area + 1e-6) { std::snprintf(t, sizeof(t), "cam alani %.5f yerine %.5f", double(g.area), A); why.push_back(t); }
                if (open) { std::snprintf(t, sizeof(t), "%d acik kirik (%zu)", open, S.size()); why.push_back(t); }
                if (flipped) { std::snprintf(t, sizeof(t), "%d ters kirik", flipped); why.push_back(t); }
            }
            double A0 = 0, A1 = 0; float e1 = 0; size_t T0 = m.triangleCount();
            auto panel = [](const Part& p) {
                return p.name == "Body" || p.name == "Hood" || p.name == "Trunk_Lid" || p.name == "Tailgate" ||
                       p.name == "Bed" || p.name == "Engine_Cover" || p.name.rfind("Door_", 0) == 0 ||
                       p.name.rfind("Fender_", 0) == 0 || p.name.rfind("Bumper_Cover_", 0) == 0;
            };
            for (auto& p : m.parts) if (panel(p)) A0 += area(p);
            // windows go one after the other: none may be left and nothing else may be touched
            {
                VehicleMesh c = m; double before = 0, after = 0, gone = 0;
                for (auto& p : c.parts) before += area(p);
                for (auto& g : panes) { gone += g.area; removePane(c, g); }
                for (auto& p : c.parts) after += area(p);
                if (!findPanes(c).empty()) why.push_back("sokulen cam duruyor");
                if (std::fabs(before - gone - after) > 1e-3 * before) why.push_back("cam sokulurken baska yuzey gitti");
            }
            refinePanels(m, 0.03f);
            for (auto& p : m.parts) if (panel(p)) A1 += area(p, &e1);
            if (e1 > 0.0301f || std::fabs(A1 - A0) > 1e-4 * A0) { std::snprintf(t, sizeof(t), "siklastirma: kenar %.1f mm, alan %.4f -> %.4f", double(e1 * 1000), A0, A1); why.push_back(t); }
            std::printf("%-8s stil %2d: %2zu parca, %3zu govde (sapma %4.1f mm), %4.0f kg, %.0f ms | %zu cam, %zu kirik, en uzun %.0f ms | 3 cm panel %zu -> %zu ucgen%s\n", kitBodyName(*kit, b), s.geti(P_STYLE),
                        D.size(), hulls, double(worst * 1000), mass, tD, panes.size(), shards, tSmax, T0, m.triangleCount(), why.empty() ? "" : "  HATA");
            for (size_t i = 0; i < why.size() && i < 12; ++i) std::printf("     %s\n", why[i].c_str());
            bad += !why.empty(); std::fflush(stdout);
        }
    }
    std::printf("%d araba, %d hatali\n", cars, bad);
    return bad ? 2 : 0;
}
