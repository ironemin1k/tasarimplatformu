// crushtest - does the crush of every car hold together?  crushtest kit car.vveh... [--random count firstSeed] [--lod n] [--all-lods]
// Per car: seven impacts. The same impact gives the same wreck bit for bit, nothing is NaN, the car takes up no more energy than it brought, the
// far end has not moved, dents are as deep as in real crash tests, sheet stays joined, pieces that came off carry a hull, an unhit car stays
// exactly itself, a second impact adds to the first and reset() brings the new car back.
#include "../editor/wreck_play.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>
#include <unordered_map>
using namespace vg;
static double now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct Limits { int test; float kmh, least, most, peak; };
static const Limits kTests[] = {{CT_FRONT, 50, .28f, .95f, 60}, {CT_OFFSET, 64, .50f, 1.55f, 65}, {CT_POLE, 40, .35f, 1.10f, 45}, {CT_SIDE_POLE, 32, .15f, .95f, 35}, {CT_SIDE_CAR, 50, .08f, .60f, 70}, {CT_REAR, 40, .25f, 1.25f, 50}, {CT_ROOF, 15, .05f, .65f, 25}};

static bool same(const VehicleMesh& a, const VehicleMesh& b) {
    if (a.parts.size() != b.parts.size()) return false;
    for (size_t i = 0; i < a.parts.size(); ++i) { const Part &p = a.parts[i], &q = b.parts[i]; if (p.verts.size() != q.verts.size() || p.indices != q.indices || std::memcmp(p.verts.data(), q.verts.data(), p.verts.size() * sizeof(Vertex))) return false; }
    return true;
}
// what is wrong with the mesh of a wreck, empty if nothing
static std::string check(const CrashMesh& w, const VehicleMesh& m, const CrashCar& car) {
    auto bad = [&](const Part& p, size_t materials) -> std::string {
        for (auto& v : p.verts) { for (float x : v.pos) if (!std::isfinite(x)) return "NaN"; const float n = v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]; if (!(n > .98f && n < 1.02f)) return "normal"; }
        for (uint32_t i : p.indices) if (i >= p.verts.size()) return "indis"; for (auto& s : p.submeshes) if (s.material < 0 || size_t(s.material) >= materials || size_t(s.firstIndex) + s.indexCount > p.indices.size()) return "malzeme"; return "";
    };
    float lo[3] = {9, 9, 9}, hi[3] = {-9, -9, -9}; for (auto& p : m.parts) for (auto& v : p.verts) for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], v.pos[a]); hi[a] = std::max(hi[a], v.pos[a]); }
    for (size_t i = 0; i < w.car.parts.size(); ++i) { const Part& p = w.car.parts[i]; { const std::string e = bad(p, w.car.materials.size()); if (!e.empty()) return p.name + " " + e; } if (!w.paint[i].empty() && w.paint[i].size() != p.verts.size()) return p.name + " boya sayisi"; for (auto& v : p.verts) for (int a = 0; a < 3; ++a) if (v.pos[a] < lo[a] - .45f || v.pos[a] > hi[a] + .45f) return p.name + " firlamis"; }
    size_t off = 0; for (size_t k = 1; k < car.pieces.size(); ++k) off += car.pieces[k].state == PieceState::Off; if (off < w.off.size()) return "kopan parca sayisi";
    for (auto& q : w.off) { if (q.parts.empty()) return "bos kopan parca"; if (q.hulls.empty() && q.mass > .3f) return car.model->pieces[size_t(q.piece)].name + " govdesiz"; if (!(q.mass > 0 && q.mass < 120)) return "kopan parca kutlesi"; for (auto& p : q.parts) { const std::string e = bad(p, w.car.materials.size()); if (!e.empty()) return p.name + " (kopan) " + e; } }
    // the sheets of the shell are still joined where they were: points that lay on each other lie on each other
    std::unordered_map<int64_t, std::pair<const float*, const float*>> at; size_t open = 0; float gap = 0; const CrushField F(car.crush);
    for (size_t i = 0; i < m.parts.size(); ++i) if (m.parts[i].name == "Body" || m.parts[i].name.rfind("Quarter", 0) == 0) { const Part &p = m.parts[i], &q = w.car.parts[i]; if (q.verts.size() < p.verts.size()) continue; for (auto& s : p.submeshes) if (m.materials[size_t(s.material)].role == R_PAINT) for (uint32_t t = 0; t < s.indexCount; ++t) { const uint32_t v = p.indices[s.firstIndex + t]; const float* x = p.verts[v].pos; if (F.at(x, 0).squeeze > .25f) continue; const int64_t k = (int64_t(std::lround(x[0] * 20000)) * 73856093) ^ (int64_t(std::lround(x[1] * 20000)) * 19349663) ^ (int64_t(std::lround(x[2] * 20000)) * 83492791); auto it = at.find(k); if (it == at.end()) at[k] = {x, q.verts[v].pos}; else { float a = 0, b = 0; for (int c = 0; c < 3; ++c) { a = std::max(a, std::fabs(it->second.first[c] - x[c])); b = std::max(b, std::fabs(it->second.second[c] - q.verts[v].pos[c])); } if (a < 1e-5f) { gap = std::max(gap, b); open += b > .002f; } } } }
    if (open > 12) return "acilan sac dikisi " + std::to_string(open) + " (" + std::to_string(gap * 1000) + " mm)";
    return "";
}

int main(int argc, char** argv) {
    if (argc < 3) return 2; std::string err; auto kit = loadKitFile(argv[1], &err); if (!kit) { std::printf("%s\n", err.c_str()); return 1; } int bad = 0, lod = 1; bool every = false; std::vector<std::string> cars; for (int a = 2; a < argc; ++a) { const std::string o = argv[a]; if (o == "--lod") lod = atoi(argv[++a]); else if (o == "--all-lods") every = true; else if (o == "--random") { const int n = atoi(argv[++a]), first = atoi(argv[++a]); for (int i = 0; i < n; ++i) cars.push_back("#" + std::to_string(first + i)); } else cars.push_back(o); }
    for (auto& file : cars) {
        Spec s; if (file[0] == '#') s = randomSpec(*kit, uint32_t(atoi(file.c_str() + 1))); else if (!loadSpecFile(file.c_str(), s, &err)) { std::printf("%s\n", err.c_str()); return 1; } GenOptions g; g.runtimeBody = true; g.lod = 1; const VehicleMesh base = assemble(*kit, s, g); std::vector<VehicleMesh> lods; for (int l = 0; l < 4; ++l) if (every || l == lod) { g.lod = l; lods.push_back(l == 1 ? base : assemble(*kit, s, g)); } else lods.emplace_back();
        double t0 = now(); auto model = CrashModel::build(base); const double tm = now() - t0; std::vector<std::string> why; double slow = 0, mesh = 0; size_t memory = 0; const CarFrame& f = model->crush->frame;
        { CrashCar fresh(model); const CrashMesh w = wreckMesh(fresh, lods[size_t(lod)], lod); if (!same(w.car, lods[size_t(lod)]) || !w.off.empty()) why.push_back("carpmamis araba degisti"); }
        std::string row; char b[160];
        for (auto& t : kTests) {
            const Impact h = crashTest(f, t.test, t.kmh); CrashCar one(model), two(model); std::vector<CrashEvent> e1, e2; std::thread th([&] { e1 = one.hit(h); }); e2 = two.hit(h); th.join(); const std::string name = kCrashTestKey[t.test]; auto say = [&](const std::string& x) { why.push_back(name + ": " + x); };
            if (one.crush.pos != two.crush.pos || e1.size() != e2.size()) say("ayni carpma iki ayri sonuc"); for (float x : one.crush.pos) if (!std::isfinite(x)) { say("NaN"); break; }
            const Crushed& r = one.last; std::snprintf(b, sizeof(b), " %s %.2f/%.0fg", name.c_str(), r.depth, r.peakG); row += b; if (r.depth < t.least || r.depth > t.most) { std::snprintf(b, sizeof(b), "ezik %.2f m, beklenen %.2f-%.2f", r.depth, t.least, t.most); say(b); } if (r.peakG > t.peak) say("ivme " + std::to_string(int(r.peakG)) + " g");
            double kin = 0; for (int a = 0; a < 3; ++a) { kin += .5 * model->crush->mass * h.velocity[a] * h.velocity[a]; kin += .5 * h.obstacles[0].mass * h.obstacles[0].velocity[a] * h.obstacles[0].velocity[a]; } if (r.energy > 1.02 * kin) say("enerji fazla"); slow = std::max(slow, double(r.ms));
            if (t.test == CT_FRONT || t.test == CT_REAR) { const float z = t.test == CT_FRONT ? f.rear + .4f : f.front - .4f; for (float x : {-.4f, .0f, .4f}) for (float y : {.35f, .6f, .85f}) { const float p[3] = {x, y, z}; const CrushPoint q = CrushField(one.crush).at(p); if (std::memcmp(q.pos, p, 12)) { say("uzak uc kimildadi"); x = 9; break; } } }
            for (int l = 0; l < 4; ++l) if (!lods[size_t(l)].parts.empty()) { const CrashMesh w = wreckMesh(one, lods[size_t(l)], l); if (l == lod) mesh = std::max(mesh, double(w.ms)); const std::string c = check(w, lods[size_t(l)], one); if (!c.empty()) say("LOD" + std::to_string(l) + " " + c); if (t.test == CT_FRONT && l == lod) for (auto& p : w.car.parts) memory += p.verts.size() * (sizeof(Vertex) + 4) + p.indices.size() * 4; }
            if (t.test == CT_FRONT) { const float d = one.last.depth; const double e = one.crush.energy; one.hit(crashTest(f, CT_REAR, 30)); if (one.crush.hits != 2 || one.crush.energy <= e || d <= 0) say("ikinci carpma birikmedi"); one.reset(); if (one.crush.hits || !same(wreckMesh(one, lods[size_t(lod)], lod).car, lods[size_t(lod)])) say("reset yeni araba vermedi"); }
        }
        // car against car, the same car twice: nose to nose at 40 km/h each, and nose into the side at 50
        for (int k = 0; k < 2; ++k) {
            const float gap = .01f, v = k ? 13.9f : 11.1f, zero[3] = {0, 0, 0}, A[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}, B[12] = {k ? 0.f : -1.f, 0, k ? -1.f : 0.f, 0, 1, 0, k ? 1.f : 0.f, 0, k ? 0.f : -1.f, k ? f.wide + f.front + gap : 0.f, 0, k ? -.1f : 2 * f.front + gap}, va[3] = {0, 0, k ? 0.f : v}, vb[3] = {k ? -v : 0.f, 0, k ? 0.f : -v};
            CrashCar one(model), two(model); Impact ia, ib; carsMeet(one, A, va, zero, two, B, vb, zero, ia, ib); one.hit(ia); two.hit(ib); const double m = model->crush->mass, all = k ? .25 * m * v * v : m * v * v, took = double(one.last.energy) + two.last.energy; std::snprintf(b, sizeof(b), " %s %.2f/%.2f", k ? "yandan-araba" : "kafa", one.last.depth, two.last.depth); row += b;
            if (took > 1.05 * all || took < .35 * all) { std::snprintf(b, sizeof(b), "iki araba %d: enerji %.0f / %.0f kJ", k, took / 1000, all / 1000); why.push_back(b); } const float least = k ? .05f : .22f, most = k ? .55f : .85f; for (float d : {one.last.depth, two.last.depth}) if (d < least || d > most) { std::snprintf(b, sizeof(b), "iki araba %d: ezik %.2f m", k, d); why.push_back(b); }
            const std::string c = check(wreckMesh(one, lods[size_t(lod)], lod), lods[size_t(lod)], one); if (!c.empty()) why.push_back("iki araba: " + c);
        }
        const size_t slash = file.find_last_of("/\\"); std::printf("%-4s %-16s hazirlik %.0f ms, carpma en cok %.0f ms, mesh %.0f ms, %.0f MB;%s\n", why.empty() ? "ok" : "HATA", file.substr(slash == std::string::npos ? 0 : slash + 1).c_str(), tm, slow, mesh, double(memory) / 1e6, row.c_str()); for (auto& w : why) std::printf("     - %s\n", w.c_str()); bad += !why.empty(); std::fflush(stdout);
    }
    std::printf("%zu araba, %d hatali\n", cars.size(), bad); return bad ? 1 : 0;
}
