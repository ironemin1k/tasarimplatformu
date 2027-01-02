// crushtest - does the crush of every car hold together?  crushtest kit car.vveh... [--random count firstSeed] [--lod n] [--all-lods]
// Per car: seven impacts. The same impact gives the same wreck bit for bit, nothing is NaN, the car takes up no more energy than it brought, the
// far end has not moved, dents are as deep as in real crash tests, sheet stays joined, pieces that came off carry a hull, an unhit car stays
// exactly itself, a second impact adds to the first and reset() brings the new car back. And the crashes do not repeat: with other luck the same
// impact leaves another wreck, though the dent stays about as deep; from a slant and off the middle it crushes as well. What hangs stays off the
// road, on its wires and at rest in the end; the litter is whole.
#include "../editor/wreck_play.h"
#include "../core/vk_motion.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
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
    {      // arms and springs still hold what they held, and move from where they are now
        Rig rig(w.car); for (auto& l : w.car.links) for (size_t i = 0; i < w.car.parts.size(); ++i) { const Part& p = w.car.parts[i]; if (p.name != l.part) continue; for (int k = 0; k < 12; ++k) if (!(std::fabs(rig.part[i][size_t(k)] - (k == 0 || k == 4 || k == 8 ? 1.f : 0.f)) < 2e-3f)) return "kol yerinde durmuyor: " + p.name; float lo[3] = {9, 9, 9}, hi[3] = {-9, -9, -9}; for (auto& v : p.verts) for (int k = 0; k < 3; ++k) { if (!std::isfinite(v.pos[k])) return "bozuk nokta: " + p.name; lo[k] = std::min(lo[k], v.pos[k]); hi[k] = std::max(hi[k], v.pos[k]); } for (int k = 0; k < 3; ++k) if (l.a[k] < lo[k] - .12f || l.a[k] > hi[k] + .12f) return "kol baglantisindan ayrildi: " + p.name;
            if (p.name.find("Upright") != std::string::npos && !w.wheelOff[l.wheel]) { float d = 0; for (int k = 0; k < 3; ++k) d += (l.b[k] - w.car.wheels[l.wheel].pos[k]) * (l.b[k] - w.car.wheels[l.wheel].pos[k]); if (d > .02f * .02f) return "aks basi tekerden ayrildi: " + p.name; } }
    }
    auto bad = [&](const Part& p, size_t materials) -> std::string {
        for (auto& v : p.verts) { for (float x : v.pos) if (!std::isfinite(x)) return "NaN"; const float n = v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]; if (!(n > .98f && n < 1.02f)) return "normal"; }
        for (uint32_t i : p.indices) if (i >= p.verts.size()) return "indis"; for (auto& s : p.submeshes) if (s.material < 0 || size_t(s.material) >= materials || size_t(s.firstIndex) + s.indexCount > p.indices.size()) return "malzeme"; return "";
    };
    float lo[3] = {9, 9, 9}, hi[3] = {-9, -9, -9}; for (auto& p : m.parts) for (auto& v : p.verts) for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], v.pos[a]); hi[a] = std::max(hi[a], v.pos[a]); }
    std::vector<uint8_t> swings(w.car.parts.size(), 0); for (auto& h : w.hanging) for (int i : h.parts) if (i >= 0 && size_t(i) < swings.size()) swings[size_t(i)] = 1;      // an open door reaches further out
    for (size_t i = 0; i < w.car.parts.size(); ++i) { const Part& p = w.car.parts[i]; const float far = swings[i] ? 1.25f : .45f; { const std::string e = bad(p, w.car.materials.size()); if (!e.empty()) return p.name + " " + e; } if (!w.paint[i].empty() && w.paint[i].size() != p.verts.size()) return p.name + " boya sayisi"; for (auto& v : p.verts) for (int a = 0; a < 3; ++a) if (v.pos[a] < lo[a] - far || v.pos[a] > hi[a] + far) return p.name + " firlamis"; }
    size_t off = 0; for (size_t k = 1; k < car.pieces.size(); ++k) off += (car.pieces[k].state == PieceState::Off) + car.pieces[k].lost.size(); if (off < w.off.size()) return "kopan parca sayisi";
    for (auto& q : w.off) { if (q.parts.empty()) return "bos kopan parca"; if (q.hulls.empty() && q.mass > .3f) return car.model->pieces[size_t(q.piece)].name + " govdesiz"; if (!(q.mass > 0 && q.mass < 120)) return "kopan parca kutlesi"; for (auto& p : q.parts) { const std::string e = bad(p, w.car.materials.size()); if (!e.empty()) return p.name + " (kopan) " + e; } }
    for (auto& h : w.hanging) {      // a hanging piece is held somewhere, stays off the road and does not drift away
        if (h.parts.empty()) return "bos sallanan parca"; float low = 9; for (int i : h.parts) { if (i < 0 || size_t(i) >= w.car.parts.size()) return "sallanan parca indisi"; const Part& p = w.car.parts[size_t(i)]; for (size_t t = 0; t + 2 < p.indices.size(); t += 3) if (p.indices[t] != p.indices[t + 1]) for (int e = 0; e < 3; ++e) low = std::min(low, p.verts[p.indices[t + size_t(e)]].pos[1]); }      // what is drawn: a lamp that went its own way leaves its points behind, without triangles
        if (low < -.035f) return car.model->pieces[size_t(h.piece)].name + " yola batti " + std::to_string(int(low * 1000)) + " mm";
        if (!(h.swing.rate > 0 && h.swing.damp > 0)) return "salinim sayilari"; }
    for (size_t k = 1; k < car.pieces.size(); ++k) if (car.pieces[k].harm == Harm::OnWires && !w.paint.empty()) {      // the plug is where the wire ends
        const std::string name = "Crash_Wires_" + car.model->pieces[k].name; const Part* wire = nullptr; for (auto& p : w.car.parts) if (p.name == name) wire = &p; if (!wire) continue; float best = 9; for (auto& h : w.hanging) if (h.piece == int(k)) for (int i : h.parts) if (&w.car.parts[size_t(i)] != wire) for (auto& a : w.car.parts[size_t(i)].verts) for (size_t e = 0; e < wire->verts.size(); e += 3) { float d = 0; for (int c = 0; c < 3; ++c) d += (a.pos[c] - wire->verts[e].pos[c]) * (a.pos[c] - wire->verts[e].pos[c]); best = std::min(best, d); } if (best > .02f * .02f) return name + " lambaya varmiyor " + std::to_string(int(std::sqrt(best) * 1000)) + " mm"; }
    { const Part& p = w.litter; const std::string e = bad(p, w.car.materials.size()); if (!e.empty()) return "kirinti " + e; std::set<uint32_t> keys; for (auto& b : w.bits) { if (size_t(b.vertex) + b.vertices > p.verts.size() || size_t(b.index) + b.indices > p.indices.size() || !b.vertices) return "kirinti araligi"; for (uint32_t i = b.index; i < b.index + b.indices; ++i) if (p.indices[i] < b.vertex || p.indices[i] >= b.vertex + b.vertices) return "kirinti indisi"; if (!keys.insert(b.key).second) return "iki kirinti ayni anahtar"; if (!(b.half > 0 && b.half < .4f)) { std::string e2 = "kirinti boyu "; return e2 + std::to_string(b.half) + " " + car.model->pieces[size_t(b.piece)].name; } } }
    { Sway y; y.start(w, 1.5f); const float push[3] = {6, 2, -9}, still[3] = {0, 0, 0}; for (int i = 0; i < 900; ++i) { y.step(1 / 60.f, i < 30 ? push : still, still); for (auto& q : y.pose) for (float x : q) if (!std::isfinite(x)) return "salinim NaN"; } if (y.step(1 / 60.f, still, still)) return "salinim durulmadi"; }
    // the sheets of the shell are still joined where they were: points that lay on each other lie on each other
    std::unordered_map<int64_t, std::pair<const float*, const float*>> at; size_t open = 0; float gap = 0; const CrushField F(car.crush);
    for (size_t i = 0; i < m.parts.size(); ++i) if (m.parts[i].name == "Body" || m.parts[i].name.rfind("Quarter", 0) == 0) { const Part &p = m.parts[i], &q = w.car.parts[i]; if (q.verts.size() < p.verts.size()) continue; for (auto& s : p.submeshes) if (m.materials[size_t(s.material)].role == R_PAINT) for (uint32_t t = 0; t < s.indexCount; ++t) { const uint32_t v = p.indices[s.firstIndex + t]; const float* x = p.verts[v].pos; if (F.at(x, 0).squeeze > .25f) continue; const int64_t k = (int64_t(std::lround(x[0] * 20000)) * 73856093) ^ (int64_t(std::lround(x[1] * 20000)) * 19349663) ^ (int64_t(std::lround(x[2] * 20000)) * 83492791); auto it = at.find(k); if (it == at.end()) at[k] = {x, q.verts[v].pos}; else { float a = 0, b = 0; for (int c = 0; c < 3; ++c) { a = std::max(a, std::fabs(it->second.first[c] - x[c])); b = std::max(b, std::fabs(it->second.second[c] - q.verts[v].pos[c])); } if (a < 1e-5f) { gap = std::max(gap, b); open += b > .002f; } } } }
    if (open > 12) return "acilan sac dikisi " + std::to_string(open) + " (" + std::to_string(gap * 1000) + " mm)";
    return "";
}

static std::string fate(const CrashCar& c) {      // how every piece ended up
    std::string s; for (auto& p : c.pieces) { s += char('A' + int(p.harm)); s += char('0' + int(p.state)); s += char('0' + int(p.lost.size())); } return s;
}
static bool alike(const CrashCar& a, const CrashCar& b) {      // to the last bit
    if (a.crush.pos != b.crush.pos || a.crush.scrape != b.crush.scrape || fate(a) != fate(b)) return false; for (size_t k = 0; k < a.pieces.size(); ++k) { const auto &p = a.pieces[k], &q = b.pieces[k]; if (p.seed != q.seed || p.chips != q.chips || p.bends.size() != q.bends.size() || p.gashes.size() != q.gashes.size() || p.broken != q.broken || (!p.bends.empty() && std::memcmp(p.bends.data(), q.bends.data(), p.bends.size() * sizeof(PieceBend))) || std::memcmp(p.wires.root, q.wires.root, 36)) return false; } return true;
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
            if (!alike(one, two) || e1.size() != e2.size()) say("ayni carpma iki ayri sonuc"); if (t.test == CT_OFFSET && !same(wreckMesh(one, lods[size_t(lod)], lod).car, wreckMesh(two, lods[size_t(lod)], lod).car)) say("ayni carpma iki ayri mesh"); for (float x : one.crush.pos) if (!std::isfinite(x)) { say("NaN"); break; }
            const Crushed& r = one.last; std::snprintf(b, sizeof(b), " %s %.2f/%.0fg", name.c_str(), r.depth, r.peakG); row += b; if (r.depth < t.least || r.depth > t.most) { std::snprintf(b, sizeof(b), "ezik %.2f m, beklenen %.2f-%.2f", r.depth, t.least, t.most); say(b); } if (r.peakG > t.peak) say("ivme " + std::to_string(int(r.peakG)) + " g");
            double kin = 0; for (int a = 0; a < 3; ++a) { kin += .5 * model->crush->mass * h.velocity[a] * h.velocity[a]; kin += .5 * h.obstacles[0].mass * h.obstacles[0].velocity[a] * h.obstacles[0].velocity[a]; } if (r.energy > 1.02 * kin) say("enerji fazla"); slow = std::max(slow, double(r.ms));
            if (t.test == CT_FRONT || t.test == CT_REAR) { const float z = t.test == CT_FRONT ? f.rear + .4f : f.front - .4f; for (float x : {-.4f, .0f, .4f}) for (float y : {.35f, .6f, .85f}) { const float p[3] = {x, y, z}; const CrushPoint q = CrushField(one.crush).at(p); if (std::memcmp(q.pos, p, 12)) { say("uzak uc kimildadi"); x = 9; break; } } }
            for (int l = 0; l < 4; ++l) if (!lods[size_t(l)].parts.empty()) { const CrashMesh w = wreckMesh(one, lods[size_t(l)], l); if (l == lod) mesh = std::max(mesh, double(w.ms)); const std::string c = check(w, lods[size_t(l)], one); if (!c.empty()) say("LOD" + std::to_string(l) + " " + c); if (t.test == CT_FRONT && l == lod) for (auto& p : w.car.parts) memory += p.verts.size() * (sizeof(Vertex) + 4) + p.indices.size() * 4; }
            if (t.test == CT_FRONT) { const float d = one.last.depth; const double e = one.crush.energy; one.hit(crashTest(f, CT_REAR, 30)); if (one.crush.hits != 2 || one.crush.energy <= e || d <= 0) say("ikinci carpma birikmedi"); one.reset(); if (one.crush.hits || !same(wreckMesh(one, lods[size_t(lod)], lod).car, lods[size_t(lod)])) say("reset yeni araba vermedi"); }
        }
        // the same impact with other luck, and other places and angles
        for (auto& t : {Limits{CT_OFFSET, 45, 0, 0, 0}, Limits{CT_REAR, 35, 0, 0, 0}, Limits{CT_FRONT, 25, 0, 0, 0}}) {
            std::vector<CrashCar> cars2(12, CrashCar(model)); { std::vector<std::thread> th; for (int k = 0; k < 4; ++k) th.emplace_back([&, k] { for (size_t i = size_t(k); i < cars2.size(); i += 4) { cars2[i].seed = uint32_t(i + 1); cars2[i].hit(crashTest(f, t.test, t.kmh)); } }); for (auto& q : th) q.join(); }
            std::set<std::string> ends; float least = 9, most = 0; int off = 0; for (auto& q : cars2) { ends.insert(fate(q)); least = std::min(least, q.last.depth); most = std::max(most, q.last.depth); for (size_t k = 1; k < q.pieces.size(); ++k) off += model->pieces[k].name == "Bumper_F" && q.pieces[k].state == PieceState::Off; }
            const std::string name = kCrashTestKey[t.test]; if (t.kmh > 30 && ends.size() < 6) why.push_back(name + ": 12 carpmadan yalniz " + std::to_string(ends.size()) + " ayri sonuc"); if (most > 1.45f * least + .06f) { std::snprintf(b, sizeof(b), "%s: sansla ezik %.2f-%.2f m", name.c_str(), least, most); why.push_back(b); } if (t.test == CT_FRONT && off > 4) why.push_back("25 km/s'te on tampon 12 carpmanin " + std::to_string(off) + " tanesinde koptu");
            std::snprintf(b, sizeof(b), " %s:%zu/12", name.c_str(), ends.size()); row += b; if (t.test == CT_FRONT) continue; const std::string c = check(wreckMesh(cars2[4], lods[size_t(lod)], lod), lods[size_t(lod)], cars2[4]); if (!c.empty()) why.push_back(name + " (5): " + c);
        }
        for (const auto& t : {std::array<float, 4>{CT_FRONT, 45, 30, 0}, std::array<float, 4>{CT_OFFSET, 45, -20, .5f}, std::array<float, 4>{CT_POLE, 35, 20, .6f}, std::array<float, 4>{CT_SIDE_POLE, 32, -25, -.6f}, std::array<float, 4>{CT_SIDE_CAR, 50, 25, .7f}, std::array<float, 4>{CT_REAR, 40, -30, 0}}) {
            const Impact h = crashTest(*model->crush, int(t[0]), t[1], t[2], t[3]); CrashCar one(model); one.seed = 7; one.hit(h); double kin = 0; for (int a = 0; a < 3; ++a) { kin += .5 * model->crush->mass * h.velocity[a] * h.velocity[a]; kin += .5 * h.obstacles[0].mass * h.obstacles[0].velocity[a] * h.obstacles[0].velocity[a]; } const std::string name = std::string(kCrashTestKey[int(t[0])]) + " capraz";
            if (one.last.energy < .06 * kin || one.last.energy > 1.02 * kin) { std::snprintf(b, sizeof(b), "%s: enerji %.0f / %.0f kJ", name.c_str(), one.last.energy * .001, kin * .001); why.push_back(b); } const std::string c = check(wreckMesh(one, lods[size_t(lod)], lod), lods[size_t(lod)], one); if (!c.empty()) why.push_back(name + ": " + c);
        }
        // rubbing along: a light touch only scratches, a heavy one dents as far as its force goes and then stands; the other side does not notice
        {
            const float y = .55f * f.beltY + .5f * f.sillY; const auto side = [&](float force, float slide) { Rub r; r.pos[0] = f.wide - .02f; r.pos[1] = y; r.pos[2] = .5f * (f.firewall + f.pillarB); r.normal[0] = -1; r.slide[2] = slide; r.force = force; r.width = .13f; r.seconds = 1.f / 60; return r; };
            CrashCar light(model), heavy(model), twin(model); const std::vector<float> rest = light.crush.pos; for (int i = 0; i < 60; ++i) light.rub(side(900, -6)); float moved = 0, worn = 0; for (size_t i = 0; i < rest.size(); ++i) moved = std::max(moved, std::fabs(light.crush.pos[i] - rest[i])); for (float x : light.crush.scrape) worn = std::max(worn, x);
            if (moved > .002f || worn < .2f) { std::snprintf(b, sizeof(b), "hafif surtunme: %.1f mm ezik, %.2f cizik", moved * 1000, worn); why.push_back(b); }
            const auto deep = [&](const CrashCar& q) { const float p[3] = {f.wide - .03f, y, .5f * (f.firewall + f.pillarB)}; const CrushPoint at = CrushField(q.crush).at(p, 0); return p[0] - at.pos[0]; }; int meshes = 0; for (int i = 0; i < 40; ++i) { bool n = false; heavy.rub(side(45000, -2), &n); meshes += n; twin.rub(side(45000, -2)); } const float d1 = deep(heavy); if (!alike(heavy, twin)) why.push_back("ayni surtunme iki ayri sonuc"); for (int i = 0; i < 40; ++i) heavy.rub(side(45000, -2)); const float d2 = deep(heavy);
            if (d1 < .008f || d1 > .30f || d2 > 1.25f * d1 + .01f || meshes < 1) { std::snprintf(b, sizeof(b), "agir surtunme: %.0f mm, sonra %.0f mm, %d mesh", d1 * 1000, d2 * 1000, meshes); why.push_back(b); } float far = 0; const auto& M = *model->crush; for (size_t i = 0; i < M.solid; ++i) if (M.nodes[i].rest[0] < -.2f) for (size_t k = 0; k < 3; ++k) far = std::max(far, std::fabs(heavy.crush.pos[3 * i + k] - M.nodes[i].rest[k])); if (far > .002f) why.push_back("surtunme obur yani oynatti");
            const std::string c = check(wreckMesh(heavy, lods[size_t(lod)], lod), lods[size_t(lod)], heavy); if (!c.empty()) why.push_back("surtunme: " + c); std::snprintf(b, sizeof(b), " surtunme %.0f mm", d2 * 1000); row += b;
            // the wreck as a rigid body
            const WreckBody whole = wreckBody(CrashCar(model)); CrashCar hit(model); hit.hit(crashTest(f, CT_FRONT, 70)); const WreckBody w = wreckBody(hit); const auto nose = [](const WreckBody& q) { float z = -9; for (auto& h : q.hulls) for (size_t i = 2; i < h.points.size(); i += 3) z = std::max(z, h.points[i]); return z; }; float off = 0; for (int k = 0; k < 3; ++k) off = std::max(off, std::fabs(whole.com[k] - M.com[k]));
            if (std::fabs(whole.mass - M.mass) > .01f || off > 1e-3f || whole.hulls.empty()) why.push_back("saglam govde kutlesi degisti"); if (nose(w) > nose(whole) - .20f || w.mass > whole.mass + .01f || w.mass < .6f * whole.mass || w.com[2] > whole.com[2] || !(w.inertia[0] > 0 && w.inertia[1] > 0 && w.inertia[2] > 0) || w.inertia[1] > whole.inertia[1]) { std::snprintf(b, sizeof(b), "ezik govde: burun %.2f -> %.2f, kutle %.0f -> %.0f, agirlik merkezi %.3f -> %.3f", nose(whole), nose(w), whole.mass, w.mass, whole.com[2], w.com[2]); why.push_back(b); }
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
