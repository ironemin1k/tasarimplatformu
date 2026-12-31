// harekettest - does everything on a car move cleanly? (vk_motion, vk_chassis)
//   harekettest valtorre.vkit [hand|design|random N [first]] [--lod n]
// For every car: the arms, springs, hoses and uprights stay clear of the turning wheel over the whole travel and lock; every link stays joined to
// what it holds; the steering wheel turns without cutting through the dash; the pedals stay off the floor; the wipers follow the glass.
#include "../core/vehgen.h"
#include "../core/vk_drivesim.h"
#include "../core/vk_motion.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
using namespace vg;
namespace {
struct F { float x, y, z; };
F operator-(F a, F b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
F operator+(F a, F b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
F operator*(F a, float s) { return {a.x * s, a.y * s, a.z * s}; }
F cross(F a, F b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float dot(F a, F b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
F v3(const float* p) { return {p[0], p[1], p[2]}; }
F go(const Rig::Matrix& m, F v) { return {m[0] * v.x + m[1] * v.y + m[2] * v.z + m[9], m[3] * v.x + m[4] * v.y + m[5] * v.z + m[10], m[6] * v.x + m[7] * v.y + m[8] * v.z + m[11]}; }
F back(const Rig::Matrix& m, F v) { v = v - F{m[9], m[10], m[11]}; return {m[0] * v.x + m[3] * v.y + m[6] * v.z, m[1] * v.x + m[4] * v.y + m[7] * v.z, m[2] * v.x + m[5] * v.y + m[8] * v.z}; }      // for a pure turn
bool cuts(F p, F q, const F* t) {      // does the piece from p to q pass through the triangle
    const F d = q - p, e1 = t[1] - t[0], e2 = t[2] - t[0], h = cross(d, e2); const float a = dot(e1, h); if (std::fabs(a) < 1e-14f) return false; const float f = 1 / a; const F s = p - t[0]; const float u = f * dot(s, h); if (u < 0 || u > 1) return false; const F r = cross(s, e1); const float v = f * dot(d, r); if (v < 0 || u + v > 1) return false; const float k = f * dot(e2, r); return k > 0 && k < 1;
}
struct Tri { F p[3]; int part; };
struct Grid {      // triangles that stand still, by cells
    float c = .03f; std::vector<Tri> t; std::map<long long, std::vector<int>> at;
    static long long key(int x, int y, int z) { return ((long long)(x + 4096) << 40) | ((long long)(y + 4096) << 20) | (long long)(z + 4096); }
    void add(const Tri& q) { const int id = int(t.size()); t.push_back(q); int lo[3], hi[3]; for (int k = 0; k < 3; ++k) { const auto g = [&](int i) { return k == 0 ? q.p[i].x : k == 1 ? q.p[i].y : q.p[i].z; }; lo[k] = int(std::floor(std::min({g(0), g(1), g(2)}) / c)); hi[k] = int(std::floor(std::max({g(0), g(1), g(2)}) / c)); } for (int x = lo[0]; x <= hi[0]; ++x) for (int y = lo[1]; y <= hi[1]; ++y) for (int z = lo[2]; z <= hi[2]; ++z) at[key(x, y, z)].push_back(id); }
    // how many edges of q pass through something, and what it was
    int hit(const Tri& q, int& who, F* where = nullptr) const { int n = 0; for (int e = 0; e < 3; ++e) { const F a = q.p[e], b = q.p[(e + 1) % 3]; const F lo{std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}, hi{std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; bool done = false;
            for (int x = int(std::floor(lo.x / c)); x <= int(std::floor(hi.x / c)) && !done; ++x) for (int y = int(std::floor(lo.y / c)); y <= int(std::floor(hi.y / c)) && !done; ++y) for (int z = int(std::floor(lo.z / c)); z <= int(std::floor(hi.z / c)) && !done; ++z) { const auto it = at.find(key(x, y, z)); if (it == at.end()) continue; for (int i : it->second) if (cuts(a, b, t[size_t(i)].p)) { who = t[size_t(i)].part; if (where) *where = (a + b) * .5f; ++n; done = true; break; } } }
        return n; }
};
struct Report { std::vector<std::string> bad; std::string line; void say(const char* f, ...); };
void Report::say(const char* f, ...) { char b[400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); bad.push_back(b); }

void wheels(const VehicleMesh& m, Rig& rig, const DriveSpec& d, Report& R) {
    for (int w = 0; w < 4; ++w) {
        const auto& W = w > 1 && !m.wheelRear.empty() ? m.wheelRear : m.wheel; constexpr float cell = .003f; constexpr int NR = 180, NX = 140; std::vector<uint8_t> full(size_t(NR * NX), 0); const auto cl = [&](float x, float r) { const int i = int((x + .21f) / cell), j = int(r / cell); return i < 0 || i >= NX || j >= NR ? -1 : j * NX + i; };
        Grid still; still.c = .02f; for (size_t pi = 0; pi < W.size(); ++pi) { const Part& p = W[pi]; for (size_t t = 0; t + 2 < p.indices.size(); t += 3) { Tri q; q.part = int(pi); for (int k = 0; k < 3; ++k) q.p[k] = v3(p.verts[p.indices[t + size_t(k)]].pos); if (p.kind == PK_WHEEL_FIXED) { still.add(q); continue; } const F e1 = q.p[1] - q.p[0], e2 = q.p[2] - q.p[0]; const int n = 1 + int(std::sqrt(std::max(dot(e1, e1), dot(e2, e2))) / cell); if (n > 200) continue; for (int i = 0; i <= n; ++i) for (int j = 0; i + j <= n; ++j) { const F x = q.p[0] + e1 * (float(i) / float(n)) + e2 * (float(j) / float(n)); const int c = cl(x.x, std::hypot(x.y, x.z)); if (c >= 0) full[size_t(c)] = 1; } } }
        const float side = m.wheels[w].leftSide ? -1.f : 1.f, lock = w < 2 ? d.steering.lock : 0; const float up = std::min(.055f, d.axle[w > 1].upTurned), down = -std::min(.06f, d.axle[w > 1].down);
        std::map<std::string, std::pair<int, F>> worst; std::map<std::string, int> all;
        for (float tr : {down, 0.f, up}) for (float st : {-lock, 0.f, lock}) { if (w > 1 && st != 0) continue; if (lock == 0 && st != 0) continue; MotionState s; s.travel[w] = tr; s.travel[w ^ 1] = tr; s.steer[w] = st; s.steer[w ^ 1] = st; rig.pose(s);
            for (auto& l : m.links) { if (l.wheel != w && l.wheel2 != w) continue; for (size_t pi = 0; pi < m.parts.size(); ++pi) if (m.parts[pi].name == l.part) { const Part& p = m.parts[pi]; int n = 0; F at{}; const bool upright = l.part.find("Upright") != std::string::npos;
                    for (auto& v : p.verts) { F x = back(rig.hub[w], go(rig.part[pi], v3(v.pos))); x.x *= side; if (upright && std::hypot(x.y, x.z) < .086f) continue; const int c = cl(x.x, std::hypot(x.y, x.z)); if (c >= 0 && full[size_t(c)]) { ++n; at = x; } }
                    all[l.part]++; if (n) { auto& o = worst[l.part]; if (n > o.first) o = {n, at}; } } } }
        for (auto& q : worst) if (q.second.first > 3) R.say("%s: %d nokta donen tekerin icinde (ic %.3f yari cap %.3f, y %.3f z %.3f)", q.first.c_str(), q.second.first, q.second.second.x, std::hypot(q.second.second.y, q.second.second.z), q.second.second.y, q.second.second.z);
        rig.pose(MotionState());
    }
    for (auto& l : m.links) { bool found = false; for (auto& p : m.parts) found |= p.name == l.part && !p.indices.empty(); if (!found) R.say("%s: baglantinin parcasi yok", l.part.c_str()); }
    // the joints: a link's end and the upright it holds have to stay together
    MotionState s; for (int w = 0; w < 4; ++w) { s.travel[w] = .04f; if (w < 2) s.steer[w] = d.steering.lock; } rig.pose(s);
    // The upper damper mount stays on the body, even at full lock and compression.
    for (const auto& l : m.links) {
        if (l.part.find("_Damper_Rod") == std::string::npos) continue;
        for (size_t i = 0; i < m.parts.size(); ++i) if (m.parts[i].name == l.part) {
            const F top = v3(l.a), shift = go(rig.part[i], top) - top;
            if (dot(shift, shift) > .001f * .001f)
                R.say("%s: ust baglanti %.1f mm kaydi", l.part.c_str(), 1000 * std::sqrt(dot(shift, shift)));
        }
    }
    for (auto& l : m.links) { if (l.kb < 1 || l.stretch || l.ka > 0 || l.part.find("Damper") != std::string::npos || l.part.find("Shaft") != std::string::npos || l.part.find("Trailing") != std::string::npos || l.part.find("Radius") != std::string::npos) continue; for (size_t i = 0; i < m.parts.size(); ++i) if (m.parts[i].name == l.part) for (size_t k = 0; k < m.parts.size(); ++k) if (m.parts[k].name == l.part.substr(0, 11) + "Upright") { const F a = go(rig.part[i], v3(l.b)), b = go(rig.part[k], v3(l.b)); const F e = a - b; if (dot(e, e) > .021f * .021f) R.say("%s: ucu aks basindan %.0f mm ayriliyor", l.part.c_str(), 1000 * std::sqrt(dot(e, e))); } }
    rig.pose(MotionState());
}

void cabin(const VehicleMesh& m, Rig& rig, Report& R) {
    Grid g; for (size_t pi = 0; pi < m.parts.size(); ++pi) { const Part& p = m.parts[pi]; if (p.kind >= PK_STEER && p.kind <= PK_WIPER) continue; if (!cabinPart(p.name) && p.kind != PK_DOOR) continue; for (size_t t = 0; t + 2 < p.indices.size(); t += 3) { Tri q; q.part = int(pi); for (int k = 0; k < 3; ++k) q.p[k] = v3(p.verts[p.indices[t + size_t(k)]].pos); g.add(q); } }
    int wheel = 0, needles = 0, pedals = 0, wipers = 0; std::string arc;
    for (size_t pi = 0; pi < m.parts.size(); ++pi) { const Part& p = m.parts[pi]; if (p.kind < PK_STEER || p.kind > PK_PEDAL || p.indices.empty()) continue; wheel += p.kind == PK_STEER; needles += p.kind == PK_NEEDLE; pedals += p.kind == PK_PEDAL; if (p.kind == PK_NEEDLE) continue;
        const auto far = [&](F q) { const F d = q - v3(p.pivot); return std::sqrt(dot(d, d)); }; float arm = 0; for (auto& v : p.verts) arm = std::max(arm, far(v3(v.pos)));
        const auto count = [&](const MotionState& s, int& who, F& at) { rig.pose(s); int n = 0; for (size_t t = 0; t + 2 < p.indices.size(); t += 3) { Tri q; q.part = 0; for (int k = 0; k < 3; ++k) q.p[k] = go(rig.part[pi], v3(p.verts[p.indices[t + size_t(k)]].pos)); int w = 0; F a{}; if (p.kind == PK_PEDAL && std::min({far(q.p[0]), far(q.p[1]), far(q.p[2])}) < .4f * arm) continue; if (g.hit(q, w, &a)) { ++n; who = w; at = a; } } return n; };      // a pedal's foot stands in the carpet
        int who = 0, none = 0; F at{}, a0{}; const int rest = count(MotionState(), none, a0);
        if (p.kind == PK_STEER) { int worst = 0; float deg = 0; for (int k = 1; k < 12; ++k) { MotionState s; s.steeringWheel = float(k) * .5236f; int w = 0; F a{}; const int n = count(s, w, a); if (n - rest > worst) { worst = n - rest; deg = float(k) * 30; who = w; at = a; } } if (worst > 20) R.say("direksiyon %.0f derecede %d ucgenle %s icinden geciyor (%.2f %.2f %.2f)", deg, worst, m.parts[size_t(who)].name.c_str(), at.x, at.y, at.z); }
        else { MotionState s; s.throttle = s.brake = s.clutch = 1; const int n = count(s, who, at); float way = 0; for (auto& v : p.verts) { const F d = go(rig.part[pi], v3(v.pos)) - v3(v.pos); way = std::max(way, std::sqrt(dot(d, d))); } if (way < .015f) R.say("%s yalniz %.0f mm iniyor", p.name.c_str(), 1000 * way); if (n - rest > 12) R.say("%s basilinca %d ucgenle %s icine giriyor (%.2f %.2f %.2f)", p.name.c_str(), n - rest, m.parts[size_t(who)].name.c_str(), at.x, at.y, at.z); } }
    rig.pose(MotionState());
    // wipers: never through the glass or the bonnet, never far off the glass
    Grid o; o.c = .05f; std::vector<Tri> glass; for (size_t pi = 0; pi < m.parts.size(); ++pi) { const Part& p = m.parts[pi]; if (p.kind != PK_STATIC && p.kind != PK_HOOD) continue; if (cabinPart(p.name)) continue; for (auto& s : p.submeshes) { const Material& mt = m.materials[size_t(s.material)]; const bool gl = mt.role == R_GLASS || (mt.flags & MF_TRANSPARENT); for (uint32_t t = s.firstIndex; t + 2 < s.firstIndex + s.indexCount; t += 3) { Tri q; q.part = int(pi); for (int k = 0; k < 3; ++k) q.p[k] = v3(p.verts[p.indices[t + uint32_t(k)]].pos); if (std::max({q.p[0].y, q.p[1].y, q.p[2].y}) < .55f) continue; o.add(q); if (gl) glass.push_back(q); } } }
    for (size_t pi = 0; pi < m.parts.size(); ++pi) { const Part& p = m.parts[pi]; if (p.kind != PK_WIPER || p.indices.empty()) continue; ++wipers; int rest = 0, worst = 0, who = 0; float far = 0, q0 = 0, q1 = 0; F wh{};
        const F axis = v3(p.axis), piv = v3(p.pivot); std::vector<int> pts; float reach = 0; for (auto& v : p.verts) { const F d = v3(v.pos) - piv; reach = std::max(reach, std::sqrt(dot(d, d))); } for (size_t i = 0; i < p.verts.size(); i += std::max<size_t>(1, p.verts.size() / 400)) { const F d = v3(p.verts[i].pos) - piv; if (std::sqrt(dot(d, d)) > .5f * reach) pts.push_back(int(i)); }
        const auto low = [&]() { float b = 1e9f; for (int i : pts) { const F x = go(rig.part[pi], v3(p.verts[size_t(i)].pos)); for (auto& t : glass) { const F q = x - axis * .3f; const F e1 = t.p[1] - t.p[0], e2 = t.p[2] - t.p[0], h = cross(axis, e2); const float a = dot(e1, h); if (std::fabs(a) < 1e-12f) continue; const float f = 1 / a; const F s = q - t.p[0]; const float u = f * dot(s, h); if (u < 0 || u > 1) continue; const F r = cross(s, e1); const float v = f * dot(axis, r); if (v < 0 || u + v > 1) continue; const float k = f * dot(e2, r); if (k > 0 && k < .6f) b = std::min(b, .3f - k); } } return b; };
        float gap0 = 0; for (int k = 0; k <= 8; ++k) { MotionState s; s.wipers = float(k) / 8; rig.pose(s); int n = 0, w = 0; F at{}; for (size_t t = 0; t + 2 < p.indices.size(); t += 3) { Tri q; q.part = 0; for (int e = 0; e < 3; ++e) q.p[e] = go(rig.part[pi], v3(p.verts[p.indices[t + size_t(e)]].pos)); F a{}; const F root = (q.p[0] + q.p[1] + q.p[2]) * (1 / 3.f) - piv; if (dot(root, root) < .06f * .06f) continue; if (o.hit(q, w, &a)) { ++n; who = w; at = a; } } const float gp = low(); if (!k) { rest = n; gap0 = gp; } if (n - rest > worst) { worst = n - rest; q0 = s.wipers; wh = at; } if (gp < 1 && gp - gap0 > far) { far = gp - gap0; q1 = s.wipers; } }
        { MotionState e; e.wipers = 1; rig.pose(e); const auto& M = rig.part[pi]; const float deg = 57.2958f * std::acos(std::clamp(.5f * (M[0] + M[4] + M[8] - 1), -1.f, 1.f)); arc += " " + std::to_string(int(deg)); if (deg < 40) R.say("%s yalniz %.0f derece suruyor", p.name.c_str(), deg); }
        if (worst > 10) R.say("%s %.2f yolda %d ucgenle %s icinden geciyor (%.2f %.2f %.2f)", p.name.c_str(), q0, worst, m.parts[size_t(who)].name.c_str(), wh.x, wh.y, wh.z); if (far > .012f) R.say("%s %.2f yolda camdan %.0f mm kalkiyor", p.name.c_str(), q1, 1000 * far); }
    rig.pose(MotionState());
    char b[160]; std::snprintf(b, sizeof b, "direksiyon %d ibre %d pedal %d silecek %d (%s derece) baglanti %zu", wheel, needles, pedals, wipers, arc.c_str(), m.links.size()); R.line = b;
    if (wheel != 1) R.say("direksiyon sayisi %d", wheel); if (pedals < 2) R.say("pedal sayisi %d", pedals); if (needles < 1) { bool screen = !m.screens.empty(); if (!screen) R.say("ne ibre ne ekran var"); }
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2; std::string err, mode = argc > 2 ? argv[2] : "hand"; auto kit = loadKitFile(argv[1], &err); if (!kit) { std::printf("%s\n", err.c_str()); return 2; } int lod = 1, N = 20, first = 5000; for (int a = 3; a < argc; ++a) { if (!std::strcmp(argv[a], "--lod")) lod = std::atoi(argv[++a]); else if (a == 3) N = std::atoi(argv[a]); else if (a == 4) first = std::atoi(argv[a]); }
    struct Job { std::string name; Spec s; Report r; }; std::vector<Job> jobs; const auto add = [&](const std::string& n, const Spec& s) { Job j; j.name = n; j.s = s; jobs.push_back(j); };
    if (mode == "hand") { for (int i = 1; i < 64; ++i) { Spec s; if (!handSpec(i, s)) break; add("elle " + std::to_string(i), s); } } else if (mode == "design") { for (int i = 0; i < designCount(); ++i) add("tasarim " + std::to_string(i), designSpec(*kit, i)); } else if (mode == "random") { for (int i = 0; i < N; ++i) add("rastgele " + std::to_string(first + i), randomSpec(*kit, uint32_t(first + i))); } else { Spec s; if (mode[0] == 'd') s = designSpec(*kit, std::atoi(mode.c_str() + 1)); else if (mode[0] == 'r') s = randomSpec(*kit, uint32_t(std::atoi(mode.c_str() + 1))); else handSpec(std::atoi(mode.c_str()), s); add(mode, s); }
    std::mutex mu; size_t next = 0; std::vector<std::thread> T; for (unsigned k = 0; k < std::min(4u, std::max(1u, std::thread::hardware_concurrency())); ++k) T.emplace_back([&] { for (;;) { size_t i; { std::lock_guard<std::mutex> l(mu); if (next >= jobs.size()) return; i = next++; } Job& j = jobs[i]; GenOptions g; g.runtimeBody = true; g.lod = lod; const VehicleMesh m = assemble(*kit, j.s, g); Rig rig(m); const DriveSpec d = driveSpec(j.s, m); wheels(m, rig, d, j.r); cabin(m, rig, j.r); } }); for (auto& t : T) t.join();
    int bad = 0; for (auto& j : jobs) { std::printf("%-14s %s %s\n", j.name.c_str(), j.r.line.c_str(), j.r.bad.empty() ? "temiz" : ""); for (auto& b : j.r.bad) std::printf("    HATA %s\n", b.c_str()); bad += !j.r.bad.empty(); }
    std::printf("%zu araba, %d kusurlu\n", jobs.size(), bad); return bad ? 1 : 0;
}
