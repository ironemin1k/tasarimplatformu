// vk_damage.cpp - pieces, attachment points, collision hulls and glass shards of a generated car.
#include "vk_damage.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <random>
#include <thread>
#include <unordered_map>

namespace vg {
float wheelBumpLimit(const VehicleMesh& m, int wheel, float steerRadians, float maxTravel, float margin) {
    if (wheel < 0 || wheel >= 4 || !std::isfinite(steerRadians) ||
        !std::isfinite(maxTravel) || maxTravel <= 0 || !std::isfinite(margin) || margin < 0) return 0;
    const auto& hub = m.wheels[size_t(wheel)];
    float left = 1e9f, right = -1e9f, outer = 0;
    auto rubber = [&](auto visit) {
        for (const auto& p : (hub.front ? m.wheel : m.wheelRear)) for (const auto& sm : p.submeshes) {
            if (m.materials[sm.material].name != "Tyre_Rubber") continue;
            for (unsigned i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; i+=3) {
                for (unsigned j = 0; j < 3; ++j) {
                    const auto* v = p.verts[p.indices[i+j]].pos;
                    visit(hub.leftSide ? -v[0] : v[0], std::hypot(v[1],v[2]), j);
                }
            }
        }
    };
    rubber([&](float x, float r, unsigned) {
        left = std::min(left,x);
        right = std::max(right,x);
        outer = std::max(outer,r);
    });
    if (outer <= 0 || left >= right) return 0;
    // Enclose each strip of the rotating tread, including triangles that
    // straddle a strip. Rounding the shoulders matters at partial steering.
    constexpr int bands = 16;
    const float width = (right-left)/bands;
    float radii[bands] = {};
    auto band = [&](float x) { return int(std::clamp((x-left)/width,0.f,float(bands-1))); };
    float lo = 0, hi = 0, peak = 0;
    rubber([&](float x, float r, unsigned j) {
        lo = j ? std::min(lo,x) : x;
        hi = j ? std::max(hi,x) : x;
        peak = j ? std::max(peak,r) : r;
        if (j == 2) for (int k = band(lo); k <= band(hi); ++k) radii[k] = std::max(radii[k],peak);
    });
    outer += margin;
    const float c = std::cos(steerRadians), s = std::sin(steerRadians);
    struct Point { float x, y, z; };
    // Clip each body triangle to the tyre's axial slab. Long floor and
    // firewall triangles can span the slab without a single vertex inside.
    auto clip = [](const Point* in, int n, Point* out, float plane, float sign) {
        int count = 0;
        for (int i = 0; i < n; ++i) {
            const auto &a = in[i], &b = in[(i+1)%n];
            const float da = sign*(a.x-plane), db = sign*(b.x-plane);
            if (da >= 0) out[count++] = a;
            if ((da < 0 && db > 0) || (da > 0 && db < 0)) {
                const float t = da/(da-db);
                out[count++] = {plane, a.y+t*(b.y-a.y), a.z+t*(b.z-a.z)};
            }
        }
        return count;
    };
    auto contact = [&](const Point* tri, int k, float limit) {
        const float radius = radii[k]+margin;
        Point poly[5], tmp[4];
        const int count = clip(tri, 3, tmp, left+k*width-margin, 1);
        const int n = clip(tmp, count, poly, left+(k+1)*width+margin, -1);
        // In the YZ plane, contact heights form one interval (convex polygon
        // plus disk). Its lower bound is min(y - sqrt(r²-z²)), reached on an
        // edge. Evaluate at the tangent, clamped to the edge's z range. The
        // reflected problem gives the upper bound so we can skip low parts.
        float first = 1e9f, last = -1e9f;
        for (int j = 0; j < n; ++j) {
            auto a = poly[j], b = poly[(j+1)%n];
            if (a.z > b.z) std::swap(a,b);
            if (b.z < -radius || a.z > radius) continue;
            const float dz = b.z-a.z, dy = b.y-a.y;
            auto gap = [&](float sign) {
                float z = a.z, y = std::min(sign*a.y, sign*b.y);
                if (dz > 0) {
                    z = std::clamp(-radius*sign*dy/std::hypot(dy,dz), a.z, b.z);
                    y = sign*(a.y + dy*((z-a.z)/dz));
                }
                return y-std::sqrt(std::max(0.f, radius*radius-z*z));
            };
            first = std::min(first, gap(1));
            last = std::max(last, -gap(-1));
        }
        return last >= 0 ? std::min(limit,first) : limit;
    };
    float limit = maxTravel;
    for (const auto& p : m.parts) if (!axlePart(p)) for (size_t i = 0; i+2 < p.indices.size(); i += 3) {
        Point tri[3];
        for (int j = 0; j < 3; ++j) {
            const auto* v = p.verts[p.indices[i+j]].pos;
            const float dx = v[0]-hub.pos[0], dz = v[2]-hub.pos[2];
            tri[j] = {dx*c-dz*s, v[1]-hub.pos[1], dx*s+dz*c};
        }
        const float x0 = std::min({tri[0].x,tri[1].x,tri[2].x})-margin;
        const float x1 = std::max({tri[0].x,tri[1].x,tri[2].x})+margin;
        if (x0 > right || x1 < left || std::min({tri[0].y,tri[1].y,tri[2].y}) > outer+limit ||
            std::max({tri[0].y,tri[1].y,tri[2].y}) < -outer ||
            std::min({tri[0].z,tri[1].z,tri[2].z}) > outer ||
            std::max({tri[0].z,tri[1].z,tri[2].z}) < -outer) continue;
        for (int k = band(x0); k <= band(x1); ++k) {
            limit = contact(tri,k,limit);
            if (limit <= 0) return 0;
        }
    }
    return limit;
}

DamageState::DamageState(const std::vector<DamagePiece>& pieces) {
    links.reserve(pieces.size());
    for (const auto& p : pieces) {
        links.push_back({p.parent, thresholds.size(), p.attach.size(), p.attach.size()});
        for (const auto& joint : p.attach) thresholds.push_back(joint.breakForce);
    }
    broken.resize(thresholds.size());
}
void DamageState::reset() {
    for (auto& link : links) link.remaining = link.count;
    std::fill(broken.begin(), broken.end(), 0);
}
bool DamageState::intact(int piece, int joint) const {
    return size_t(piece) < links.size() && size_t(joint) < links[piece].count &&
           !broken[links[piece].first + joint];
}
bool DamageState::connectedToShell(int piece) const {
    for (size_t depth = 0; depth < links.size() && size_t(piece) < links.size(); ++depth) {
        const auto& link = links[piece];
        if (piece == 0) return link.parent == -1;
        if (!link.remaining) break;
        piece = link.parent;
    }
    return false;
}
BreakEvent DamageState::applyImpulse(int piece, int joint, float magnitudeNs, float stepSeconds) {
    if (!intact(piece, joint) || !std::isfinite(stepSeconds) || stepSeconds <= 0 ||
        !std::isfinite(magnitudeNs) || magnitudeNs <= 0) return BreakEvent::Unchanged;
    auto& link = links[piece];
    const size_t i = link.first + joint;
    if (!(thresholds[i] > 0 && magnitudeNs >= thresholds[i] * stepSeconds)) return BreakEvent::Unchanged;
    broken[i] = 1;
    return --link.remaining ? BreakEvent::Broken : BreakEvent::Detached;
}

namespace {
struct D3 { double x, y, z; };
D3 operator+(D3 a, D3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
D3 operator-(D3 a, D3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
D3 operator*(D3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(D3 a, D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
D3 cross(D3 a, D3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double len(D3 a) { return std::sqrt(dot(a, a)); }
D3 unit(D3 a) { double l = len(a); return l > 1e-15 ? a * (1.0 / l) : D3{0, 1, 0}; }
D3 P(const Part& p, uint32_t i) { const float* q = p.verts[i].pos; return {q[0], q[1], q[2]}; }
void put(float* o, D3 a) { o[0] = float(a.x); o[1] = float(a.y); o[2] = float(a.z); }
bool starts(const std::string& s, const char* p) { return s.compare(0, std::strlen(p), p) == 0; }

// ---------------------------------------------------------------- convex hull
// Quickhull that always adds the point farthest outside, so it can stop early with a small, known error.
struct Face { int v[3]; D3 n; double d; std::vector<int> out; bool dead = false; };
bool makeHull(const std::vector<D3>& pts, int maxPts, double tol, Hull& h) {
    if (pts.size() < 4) return false;
    int a = 0, b = 0;
    for (int i = 0; i < int(pts.size()); ++i) if (pts[size_t(i)].x + 1e-3 * pts[size_t(i)].z < pts[size_t(a)].x + 1e-3 * pts[size_t(a)].z) a = i;
    auto far = [&](const std::function<double(D3)>& f) { int m = 0; double w = -1; for (int i = 0; i < int(pts.size()); ++i) { double q = f(pts[size_t(i)]); if (q > w) { w = q; m = i; } } return std::make_pair(m, w); };
    D3 A = pts[size_t(a)];
    b = far([&](D3 p) { return len(p - A); }).first;
    D3 u = unit(pts[size_t(b)] - A);
    auto c = far([&](D3 p) { return len(cross(p - A, u)); });
    D3 n = unit(cross(u, pts[size_t(c.first)] - A));
    auto d = far([&](D3 p) { return std::fabs(dot(p - A, n)); });
    if (c.second < 1e-4 || d.second < 1e-4) return false;
    int t[4] = {a, b, c.first, d.first};
    D3 mid = (pts[size_t(t[0])] + pts[size_t(t[1])] + pts[size_t(t[2])] + pts[size_t(t[3])]) * 0.25;
    std::vector<Face> F;
    auto face = [&](int i, int j, int k) {
        Face f; f.v[0] = i; f.v[1] = j; f.v[2] = k;
        f.n = unit(cross(pts[size_t(j)] - pts[size_t(i)], pts[size_t(k)] - pts[size_t(i)])); f.d = dot(f.n, pts[size_t(i)]);
        return f;
    };
    for (auto& q : {std::array<int, 3>{0, 1, 2}, std::array<int, 3>{0, 1, 3}, std::array<int, 3>{0, 2, 3}, std::array<int, 3>{1, 2, 3}}) {
        Face f = face(t[q[0]], t[q[1]], t[q[2]]);
        if (dot(f.n, mid) > f.d) f = face(t[q[0]], t[q[2]], t[q[1]]);
        F.push_back(f);
    }
    auto give = [&](int i, size_t from) {
        double best = 1e-7; int w = -1;
        for (size_t k = from; k < F.size(); ++k) if (!F[k].dead) { double q = dot(F[k].n, pts[size_t(i)]) - F[k].d; if (q > best) { best = q; w = int(k); } }
        if (w >= 0) F[size_t(w)].out.push_back(i);
    };
    for (int i = 0; i < int(pts.size()); ++i) give(i, 0);
    int used = 4;
    double err = 0;
    for (;;) {
        err = 0; int pi = -1;
        for (auto& f : F) if (!f.dead) for (int i : f.out) { double q = dot(f.n, pts[size_t(i)]) - f.d; if (q > err) { err = q; pi = i; } }
        if (pi < 0 || err < tol || used >= maxPts) break;
        D3 p = pts[size_t(pi)];
        std::map<std::pair<int, int>, bool> edge;
        std::vector<int> orphans;
        for (auto& f : F) if (!f.dead && dot(f.n, p) - f.d > 1e-9) {
            f.dead = true;
            for (int k = 0; k < 3; ++k) edge[{f.v[k], f.v[(k + 1) % 3]}] = true;
            orphans.insert(orphans.end(), f.out.begin(), f.out.end());
            f.out.clear();
        }
        size_t from = F.size();
        for (auto& e : edge) if (!edge.count({e.first.second, e.first.first})) F.push_back(face(e.first.first, e.first.second, pi));
        for (int i : orphans) if (i != pi) give(i, from);
        ++used;
    }
    std::map<int, uint32_t> id;
    h = Hull();
    for (auto& f : F) if (!f.dead) for (int k = 0; k < 3; ++k) {
        auto it = id.find(f.v[k]);
        if (it == id.end()) {
            it = id.emplace(f.v[k], uint32_t(id.size())).first;
            D3 q = pts[size_t(f.v[k])];
            for (double c2 : {q.x, q.y, q.z}) h.points.push_back(float(c2));
        }
        h.indices.push_back(it->second);
    }
    double vol = 0; D3 cen{0, 0, 0};
    for (auto& f : F) if (!f.dead) {
        D3 x = pts[size_t(f.v[0])] - mid, y = pts[size_t(f.v[1])] - mid, z = pts[size_t(f.v[2])] - mid;
        double v = dot(x, cross(y, z)) / 6; vol += v; cen = cen + (x + y + z) * (v / 4);
    }
    h.volume = float(vol); h.error = float(err);
    put(h.center, vol > 1e-12 ? mid + cen * (1.0 / vol) : mid);
    return true;
}

struct HalfSpace { D3 n; double d; };   // keeps n.p <= d
// the corners of the triangles cut to a region: their hull is the region's piece of the shell
void clipInto(const VehicleMesh& m, const std::vector<int>& parts, const std::vector<HalfSpace>& R, std::vector<D3>& out) {
    std::vector<D3> poly, q;
    for (int pi : parts) {
        const Part& p = m.parts[size_t(pi)];
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            poly = {P(p, p.indices[i]), P(p, p.indices[i + 1]), P(p, p.indices[i + 2])};
            for (auto& h : R) {
                q.clear();
                for (size_t k = 0; k < poly.size(); ++k) {
                    D3 a = poly[k], b = poly[(k + 1) % poly.size()];
                    double da = dot(h.n, a) - h.d, db = dot(h.n, b) - h.d;
                    if (da <= 0) q.push_back(a);
                    if ((da < 0) != (db < 0) && da != db) q.push_back(a + (b - a) * (da / (da - db)));
                }
                poly.swap(q);
                if (poly.empty()) break;
            }
            out.insert(out.end(), poly.begin(), poly.end());
        }
    }
}

double areaOf(const Part& p, D3* c) {
    double A = 0; D3 s{0, 0, 0};
    for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
        D3 a = P(p, p.indices[i]), b = P(p, p.indices[i + 1]), d = P(p, p.indices[i + 2]);
        double w = 0.5 * len(cross(b - a, d - a)); A += w; s = s + (a + b + d) * (w / 3);
    }
    *c = A > 0 ? s * (1.0 / A) : s;
    return A;
}
std::string side(const std::string& n) { return n.size() > 2 && n[n.size() - 2] == '_' && (n.back() == 'L' || n.back() == 'R') ? n.substr(n.size() - 2) : ""; }
// the piece a part belongs to; empty = the shell
std::string pieceOf(const Part& p) {
    const std::string& n = p.name;
    if (starts(n, "Headlamp_") || starts(n, "Lamp_")) return "Headlamp" + side(n);
    if (starts(n, "Trunk_Tail")) return "Trunk_Taillamp";
    if (starts(n, "Taillamp_") && p.kind == PK_STATIC) return "Taillamp" + side(n);
    for (const char* t : {"Tail_Light", "Tail_Brake", "Tail_Turn", "Tail_Reverse"}) if (starts(n, t)) return "Taillamp" + side(n);
    if (starts(n, "Grille_") || starts(n, "Bay_Grille")) return "Grille";
    if (starts(n, "Bumper_F_") || starts(n, "Bumper_Cover_F") || n == "Bumper_Blade_F") return "Bumper_F";
    if (starts(n, "Bumper_R_") || starts(n, "Bumper_Cover_R") || n == "Bumper_Blade_R" || n == "Bumper_Skid_R") return "Bumper_R";
    if (n == "Hood_L" || n == "Hood_R") return "Hood";
    if (n == "Trunk_Lid_L" || n == "Trunk_Lid_R") return "Trunk_Lid";
    if (n == "Taillamp_Bar_L" || n == "Taillamp_Bar_R") return n;
    // welded, or part of the body's own inside: the pocket a lamp sits in stays when the lamp goes
    if (cabinPart(n)) return "";
    for (const char* t : {"Body", "Underbody", "Crash_", "Chassis_", "Engine", "Bed", "Body_L", "Body_R", "Quarter", "Quarter_L", "Quarter_R", "Wheelhouse_L", "Wheelhouse_R", "Bay_Headlamp_L", "Bay_Headlamp_R", "Roll_Hoop"}) if (n == t || (t[0] == 'C' && starts(n, t))) return "";
    return n;
}
const float kSheet = 6.3f;   // kg per m2 of 0.8 mm steel
}  // namespace

namespace { bool isPanel(const DamagePiece& q) { return q.name == "Hood" || q.name == "Trunk_Lid" || q.name == "Tailgate" || q.name == "Engine_Cover" || starts(q.name, "Door_"); } }

std::vector<DamagePiece> groupPieces(const VehicleMesh& m) {
    std::vector<DamagePiece> D(1);
    D[0].name = "Shell";
    std::map<std::string, int> idx;
    // one lamp from side to side: what glows behind its lens belongs to it, whichever side it is on
    bool wide[2] = {}, halves[2] = {}; for (auto& p : m.parts) for (int e = 0; e < 2; ++e) { const std::string l = e ? "Taillamp_" : "Headlamp_"; if (p.name == l + "Lens" || p.name == l + "Housing") wide[e] = true; if (p.name == l + "Lens_L" || p.name == l + "Lens_R") halves[e] = true; }
    for (int i = 0; i < int(m.parts.size()); ++i) {
        const Part& p = m.parts[size_t(i)];
        if (p.indices.empty()) continue;
        std::string k = pieceOf(p); for (int e = 0; e < 2; ++e) { const std::string l = e ? "Taillamp" : "Headlamp"; if (wide[e] && !halves[e] && (k == l + "_L" || k == l + "_R")) k = l; }
        if (k.empty()) { D[0].parts.push_back(i); continue; }
        auto it = idx.find(k);
        if (it == idx.end()) { it = idx.emplace(k, int(D.size())).first; D.emplace_back(); D.back().name = k; D.back().parent = 0; }
        D[size_t(it->second)].parts.push_back(i);
    }
    // small parts that open with a panel hang on it (mirror on its door, scoop on the bonnet, wing on the boot lid)
    for (auto& q : D) if (q.parent == 0 && !isPanel(q)) {
        const Part& p = m.parts[size_t(q.parts[0])];
        if (p.kind == PK_STATIC) continue;
        double best = 1e30;
        for (int j = 1; j < int(D.size()); ++j) if (isPanel(D[size_t(j)]) && m.parts[size_t(D[size_t(j)].parts[0])].kind == p.kind) {
            const Part& r = m.parts[size_t(D[size_t(j)].parts[0])];
            double e = len(D3{p.pivot[0] - r.pivot[0], p.pivot[1] - r.pivot[1], p.pivot[2] - r.pivot[2]});
            if (e < best) { best = e; q.parent = j; }
        }
    }
    // the grille sits in the bumper cover, or in the shell when the bumper is a separate bar below it
    {
        int gr = -1, bu = -1; for (int j = 1; j < int(D.size()); ++j) { if (D[size_t(j)].name == "Grille") gr = j; if (D[size_t(j)].name == "Bumper_F") bu = j; }
        if (gr > 0 && bu > 0) {
            double y0 = 0, y1 = -1e9; size_t n = 0;
            for (int i : D[size_t(gr)].parts) for (auto& v : m.parts[size_t(i)].verts) { y0 += v.pos[1]; ++n; }
            for (int i : D[size_t(bu)].parts) if (m.parts[size_t(i)].name == "Bumper_Cover_F") for (auto& v : m.parts[size_t(i)].verts) if (std::fabs(v.pos[0]) < 0.5f) y1 = std::max(y1, double(v.pos[1]));
            if (n && y1 > y0 / double(n)) D[size_t(gr)].parent = bu;
        }
    }
    return D;
}

std::vector<DamagePiece> buildDamage(const VehicleMesh& m, const DamageOptions& o) {
    std::vector<DamagePiece> D = groupPieces(m);
    for (auto& q : D) {
        double M = 0; D3 c{0, 0, 0};
        for (int i : q.parts) {
            const Part& p = m.parts[size_t(i)];
            D3 pc; double A = areaOf(p, &pc);
            // both faces of a sheet are in the mesh; the shell also carries engine, axles and frame
            double k = axlePart(p) || (cabinPart(p.name) && p.name != "Interior") ? 0.0 : cabinPart(p.name) ? 11.0 : p.name == "Underbody" ? 55.0 : p.name == "Crash_Structure" ? 6.0 : p.name == "Engine" ? 40.0 : (p.name == "Body" || p.name == "Bed") ? 1.9 * kSheet
                       : starts(q.name, "Door_") ? 1.7 * kSheet : q.name == "Hood" ? 0.7 * kSheet : isPanel(q) ? 1.0 * kSheet
                       : starts(q.name, "Fender_") ? 4.0 : starts(q.name, "Bumper_") ? 3.2 : 2.0;
            M += k * A; c = c + pc * (k * A);
        }
        q.mass = float(M);
        put(q.center, M > 0 ? c * (1.0 / M) : c);
    }
    // ---- hulls
    auto hullOf = [&](DamagePiece& q, const std::vector<D3>& pts) { Hull h; if (makeHull(pts, o.hullPoints, o.hullTol, h) && h.volume > 1e-6f) q.hulls.push_back(std::move(h)); };
    for (size_t k = 1; k < D.size(); ++k) {
        DamagePiece& q = D[k];
        // covers and fenders wrap around the car: one hull would fill the hollow behind them, so they get several
        bool cover = q.name == "Bumper_F" || q.name == "Bumper_R", fender = starts(q.name, "Fender_");
        if (cover || fender) {
            int ax = cover ? 0 : 2; double lo = 1e9, hi = -1e9;
            for (int i : q.parts) for (auto& v : m.parts[size_t(i)].verts) { lo = std::min(lo, double(v.pos[ax])); hi = std::max(hi, double(v.pos[ax])); }
            const int n = cover ? 5 : 4;
            for (int i = 0; i < n; ++i) { std::vector<D3> pts; D3 u = ax ? D3{0, 0, 1} : D3{1, 0, 0}; clipInto(m, q.parts, {{u, lo + (hi - lo) * (i + 1) / n}, {u * -1, -(lo + (hi - lo) * i / n)}}, pts); hullOf(q, pts); }
            continue;
        }
        std::vector<D3> pts; for (int i : q.parts) for (auto& v : m.parts[size_t(i)].verts) pts.push_back({v.pos[0], v.pos[1], v.pos[2]});
        hullOf(q, pts);
    }
    {
        std::vector<int> body, bed;
        for (int i : D[0].parts) { if (m.parts[size_t(i)].name == "Body") body.push_back(i); if (m.parts[size_t(i)].name == "Bed") bed.push_back(i); }
        D3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
        for (int i : body) for (auto& v : m.parts[size_t(i)].verts) { lo = {std::min(lo.x, double(v.pos[0])), std::min(lo.y, double(v.pos[1])), std::min(lo.z, double(v.pos[2]))}; hi = {std::max(hi.x, double(v.pos[0])), std::max(hi.y, double(v.pos[1])), std::max(hi.z, double(v.pos[2]))}; }
        // the belt line: where the lowest side glass starts
        double belt = lo.y + 0.62 * (hi.y - lo.y), glass = 1e9;
        for (auto& p : m.parts) if (p.kind == PK_DOOR) for (auto& s : p.submeshes) if (m.materials[size_t(s.material)].role == R_GLASS) for (uint32_t i = 0; i < s.indexCount; ++i) glass = std::min(glass, double(p.verts[p.indices[s.firstIndex + i]].pos[1]));
        if (glass < hi.y) belt = glass;
        auto slab = [&](double z0, double z1, bool upper) {
            std::vector<D3> pts;
            clipInto(m, body, {{{0, 0, 1}, z1}, {{0, 0, -1}, -z0}, upper ? HalfSpace{{0, -1, 0}, -belt} : HalfSpace{{0, 1, 0}, belt}}, pts);
            hullOf(D[0], pts);
        };
        const int nl = 6, nu = 4;
        for (int i = 0; i < nl; ++i) slab(lo.z + (hi.z - lo.z) * i / nl, lo.z + (hi.z - lo.z) * (i + 1) / nl, false);
        double u0 = 1e9, u1 = -1e9;
        { std::vector<D3> pts; clipInto(m, body, {{{0, -1, 0}, -(belt + 0.05)}}, pts); for (auto& q : pts) { u0 = std::min(u0, q.z); u1 = std::max(u1, q.z); } }
        for (int i = 0; i < nu && u1 > u0; ++i) slab(u0 + (u1 - u0) * i / nu, u0 + (u1 - u0) * (i + 1) / nu, true);
        if (!bed.empty()) {   // a load bed stays open: two sides, the front wall and the floor
            double x1 = 0, z0 = 1e9, z1 = -1e9, y1 = -1e9, A = 0, S = 0;
            for (int i : bed) for (auto& v : m.parts[size_t(i)].verts) { x1 = std::max(x1, std::fabs(double(v.pos[0]))); z0 = std::min(z0, double(v.pos[2])); z1 = std::max(z1, double(v.pos[2])); y1 = std::max(y1, double(v.pos[1])); }
            for (int i : bed) { const Part& p = m.parts[size_t(i)]; for (size_t k = 0; k + 2 < p.indices.size(); k += 3) {
                D3 a = P(p, p.indices[k]), n = cross(P(p, p.indices[k + 1]) - a, P(p, p.indices[k + 2]) - a); double w = len(n);
                if (n.y > 0.95 * w && std::fabs(a.x) < 0.5 * x1 && a.y < y1 - 0.15) { A += w; S += w * a.y; } } }
            double yf = A > 0 ? S / A : y1 - 0.45, in = x1 - 0.22;
            const std::vector<std::vector<HalfSpace>> R = {{{{-1, 0, 0}, -in}}, {{{1, 0, 0}, -in}},
                {{{0, 0, -1}, -(z1 - 0.12)}, {{1, 0, 0}, in}, {{-1, 0, 0}, in}},
                {{{0, 1, 0}, yf + 0.02}, {{0, 0, 1}, z1 - 0.12}, {{1, 0, 0}, in}, {{-1, 0, 0}, in}}};
            for (auto& r : R) { std::vector<D3> pts; clipInto(m, bed, r, pts); hullOf(D[0], pts); }
        }
    }
    // ---- attachments
    for (size_t k = 1; k < D.size(); ++k) {
        DamagePiece& q = D[k];
        const Part& p0 = m.parts[size_t(q.parts[0])];
        if (isPanel(q)) {
            D3 o0{p0.pivot[0], p0.pivot[1], p0.pivot[2]}, ax = unit({p0.axis[0], p0.axis[1], p0.axis[2]});
            double t0 = 1e9, t1 = -1e9, far = -1; D3 latch = o0;
            for (int pass = 0; pass < 6 && t1 - t0 < 0.15; ++pass)   // the stretch of the panel that lies on the hinge line
                for (auto& v : p0.verts) { D3 r = D3{v.pos[0], v.pos[1], v.pos[2]} - o0; double t = dot(r, ax); if (len(r - ax * t) < 0.10 + 0.06 * pass) { t0 = std::min(t0, t); t1 = std::max(t1, t); } }
            if (t1 < t0) t0 = t1 = 0;
            double tm = 0; for (auto& v : p0.verts) tm += dot(D3{v.pos[0], v.pos[1], v.pos[2]} - o0, ax) / double(p0.verts.size());
            // the latch: farthest from the hinge, at the middle of the panel
            for (auto& v : p0.verts) { D3 w{v.pos[0], v.pos[1], v.pos[2]}, r = w - o0; double t = dot(r, ax), e = len(r - ax * t) - 0.6 * std::fabs(t - tm); if (e > far) { far = e; latch = w; } }
            for (double s : {0.12, 0.88}) { Attachment a; a.kind = AK_HINGE; put(a.pos, o0 + ax * (t0 + (t1 - t0) * s)); put(a.axis, ax); a.breakForce = p0.kind == PK_DOOR ? 11000.f : 6000.f; q.attach.push_back(a); }
            Attachment a; a.kind = AK_LATCH; put(a.pos, latch); put(a.axis, unit(latch - D3{q.center[0], q.center[1], q.center[2]})); a.breakForce = p0.kind == PK_DOOR ? 9000.f : 5000.f;
            q.attach.push_back(a);
            continue;
        }
        // bolted parts: up to four well spread points where the piece touches what carries it
        const double cell = 0.05;
        auto key = [&](D3 p, int a, int b, int c) { return (int64_t(std::floor(p.x / cell) + a) * 73856093) ^ (int64_t(std::floor(p.y / cell) + b) * 19349663) ^ (int64_t(std::floor(p.z / cell) + c) * 83492791); };
        std::unordered_map<int64_t, std::vector<D3>> grid;
        for (int i : D[size_t(q.parent)].parts) for (auto& v : m.parts[size_t(i)].verts) { D3 w{v.pos[0], v.pos[1], v.pos[2]}; grid[key(w, 0, 0, 0)].push_back(w); }
        std::vector<D3> touch; std::vector<double> dist;
        D3 nearest{q.center[0], q.center[1], q.center[2]}; double nd = 1e9;
        for (int i : q.parts) for (auto& v : m.parts[size_t(i)].verts) {
            D3 w{v.pos[0], v.pos[1], v.pos[2]}; double b2 = 1e9;
            for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) for (int c = -1; c <= 1; ++c) { auto it = grid.find(key(w, a, b, c)); if (it != grid.end()) for (auto& g : it->second) b2 = std::min(b2, dot(g - w, g - w)); }
            if (b2 < cell * cell) { touch.push_back(w); dist.push_back(std::sqrt(b2)); }
            if (b2 < nd) { nd = b2; nearest = w; }
        }
        double lim = 0.012;
        std::vector<D3> cand;
        for (; cand.size() < 4 && lim < cell; lim *= 1.6) { cand.clear(); for (size_t i = 0; i < touch.size(); ++i) if (dist[i] < lim) cand.push_back(touch[i]); }
        if (cand.empty()) cand.push_back(nearest);
        std::vector<D3> pick;
        D3 c0{q.center[0], q.center[1], q.center[2]};
        for (int n = 0; n < 4; ++n) {
            double w = -1; D3 b{0, 0, 0};
            for (auto& c : cand) { double e = n == 0 ? len(c - c0) : 1e9; for (auto& s : pick) e = std::min(e, len(c - s)); if (e > w) { w = e; b = c; } }
            if (n && w < 0.02) break;
            pick.push_back(b);
        }
        float f = starts(q.name, "Bumper") ? 1800.f : starts(q.name, "Fender_") ? 3000.f : starts(q.name, "Headlamp") || starts(q.name, "Taillamp") ? 900.f : starts(q.name, "Mirror") ? 700.f : 500.f;
        for (auto& w : pick) { Attachment a; put(a.pos, w); put(a.axis, unit(w - D3{0, w.y, 0.8 * w.z})); a.breakForce = f; q.attach.push_back(a); }
    }
    // ---- wheels
    for (int k = 0; k < 4; ++k) {
        const WheelInstance& w = m.wheels[k];
        const auto& wp = w.front ? m.wheel : m.wheelRear;
        if (wp.empty()) continue;
        DamagePiece q; q.name = std::string("Wheel_") + (w.front ? "F_" : "R_") + (w.leftSide ? "L" : "R"); q.wheel = k; q.parent = 0;
        double x0 = 1e9, x1 = -1e9, R = w.front ? m.wheelRadius : m.wheelRadiusRear;
        for (auto& p : wp) if (p.kind == PK_WHEEL_ROT) for (auto& v : p.verts) { x0 = std::min(x0, double(v.pos[0])); x1 = std::max(x1, double(v.pos[0])); }
        if (w.leftSide) { std::swap(x0, x1); x0 = -x0; x1 = -x1; }
        std::vector<D3> pts;
        for (int i = 0; i < 20; ++i) for (double x : {x0, x1}) { double a = 6.283185307179586 * i / 20; pts.push_back({w.pos[0] + x, w.pos[1] + R * std::sin(a), w.pos[2] + R * std::cos(a)}); }
        Hull h; if (makeHull(pts, 40, 0.0, h)) q.hulls.push_back(h);
        q.mass = float(22.0 * (R / 0.33) * (R / 0.33)); put(q.center, {w.pos[0] + 0.5 * (x0 + x1), w.pos[1], w.pos[2]});
        Attachment a; a.kind = AK_WHEEL; put(a.pos, {w.pos[0], w.pos[1], w.pos[2]}); put(a.axis, {w.leftSide ? 1.0 : -1.0, 0, 0}); a.breakForce = 40000.f; q.attach.push_back(a);
        D.push_back(q);
    }
    // Wheels and bolt-on panels already have their own mass estimates. The
    // remaining sprung mass belongs to the shell (including drivetrain).
    // Unspecified meshes keep the area-based fallback. For an unusually low
    // explicit target scale every piece rather than making the shell negative.
    const double target = o.curbMassKg > 0 ? o.curbMassKg : m.curbMassKg;
    if (target > 0 && std::isfinite(target)) {
        double attached = 0;
        for (size_t i = 1; i < D.size(); ++i) attached += D[i].mass;
        if (target > attached) D[0].mass = float(target - attached);
        else {
            const double scale = target / (attached + D[0].mass);
            for (auto& q : D) q.mass = float(q.mass * scale);
        }
    }
    return D;
}

bool convexHull(const std::vector<float>& points, int maxPoints, float tolerance, Hull& out) {
    std::vector<D3> p; for (size_t i = 0; i + 2 < points.size(); i += 3) p.push_back({points[i], points[i + 1], points[i + 2]});
    return makeHull(p, maxPoints, tolerance, out);
}

// ---------------------------------------------------------------- glass
namespace {
// runs f(0..n-1) on a few threads; every index writes only its own result, so the outcome does not depend on them
template <class F> void spread(size_t n, F f) {
    size_t k = std::min<size_t>({4, std::max(1u, std::thread::hardware_concurrency()), n / 16 + 1});
    std::vector<std::thread> th;
    auto run = [&](size_t a) { for (size_t i = a; i < n; i += k) f(i); };
    for (size_t a = 1; a < k; ++a) th.emplace_back(run, a);
    run(0);
    for (auto& t : th) t.join();
}
struct Weld {   // merges points closer than 4 micrometres
    std::unordered_map<int64_t, std::vector<int>> g; std::vector<D3> p;
    int add(D3 q) {
        const double c = 2e-5;
        double fx = q.x / c, fy = q.y / c, fz = q.z / c;
        int64_t i = int64_t(std::floor(fx)), j = int64_t(std::floor(fy)), k = int64_t(std::floor(fz));
        auto key = [](int64_t a, int64_t b, int64_t d) { return (a * 73856093) ^ (b * 19349663) ^ (d * 83492791); };
        for (int a = (fx - double(i) < 0.25 ? -1 : 0); a <= (fx - double(i) > 0.75 ? 1 : 0); ++a)
            for (int b = (fy - double(j) < 0.25 ? -1 : 0); b <= (fy - double(j) > 0.75 ? 1 : 0); ++b)
                for (int d = (fz - double(k) < 0.25 ? -1 : 0); d <= (fz - double(k) > 0.75 ? 1 : 0); ++d) {
                    auto it = g.find(key(i + a, j + b, k + d));
                    if (it != g.end()) for (int n : it->second) if (len(p[size_t(n)] - q) < 4e-6) return n;
                }
        p.push_back(q); g[key(i, j, k)].push_back(int(p.size()) - 1);
        return int(p.size()) - 1;
    }
};
}  // namespace

std::vector<GlassPane> findPanes(const VehicleMesh& m) {
    std::vector<GlassPane> out;
    for (int pi = 0; pi < int(m.parts.size()); ++pi) {
        const Part& p = m.parts[size_t(pi)];
        if (!(p.name == "Body" || p.name == "Body_L" || p.name == "Body_R" || p.kind == PK_DOOR || p.kind == PK_TRUNK) || starts(p.name, "Mirror") || starts(p.name, "Taillamp")) continue;
        struct T { uint32_t i; int a; bool glass; };
        std::vector<T> ts; std::vector<int> par; Weld w; bool any = false;
        std::function<int(int)> root = [&](int a) { while (par[size_t(a)] != a) a = par[size_t(a)] = par[size_t(par[size_t(a)])]; return a; };
        for (auto& s : p.submeshes) {
            const Material& mt = m.materials[size_t(s.material)];
            bool gl = mt.role == R_GLASS;
            if (!gl && mt.name != "Plastic_Black_Gloss") continue;   // the black edge printed on the glass
            any |= gl;
            for (uint32_t i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) {
                if (p.indices[i] == p.indices[i + 1] && p.indices[i] == p.indices[i + 2]) continue;   // a window taken out
                int v[3];
                for (int k = 0; k < 3; ++k) { v[k] = w.add(P(p, p.indices[i + uint32_t(k)])); while (int(par.size()) < int(w.p.size())) par.push_back(int(par.size())); }
                par[size_t(root(v[0]))] = root(v[1]); par[size_t(root(v[1]))] = root(v[2]);
                ts.push_back({i, v[0], gl});
            }
        }
        if (!any) continue;
        std::map<int, bool> glass;
        for (auto& t : ts) if (t.glass) glass[root(t.a)] = true;
        std::map<int, GlassPane> pane;
        for (auto& t : ts) if (glass.count(root(t.a))) {
            GlassPane& g = pane[root(t.a)]; g.part = pi; g.tris.push_back(t.i);
            D3 a = P(p, p.indices[t.i]), b = P(p, p.indices[t.i + 1]), c = P(p, p.indices[t.i + 2]);
            double A = 0.5 * len(cross(b - a, c - a)); g.area += float(A);
            D3 s = (a + b + c) * (A / 3); g.center[0] += float(s.x); g.center[1] += float(s.y); g.center[2] += float(s.z);
        }
        for (auto& g : pane) { if (g.second.area < 0.004f) continue; for (float& c : g.second.center) c /= g.second.area; out.push_back(g.second); }
    }
    return out;
}

std::vector<Shard> shatterPane(const VehicleMesh& m, const GlassPane& g, const ShatterOptions& o) {
    std::vector<Shard> out;
    const Part& p = m.parts[size_t(g.part)];
    if (g.tris.empty()) return out;
    std::mt19937 rng(o.seed);
    auto U = [&] { return double(rng()) / 4294967296.0; };
    struct T { D3 p[3], n[3]; int mat; double acc; };
    std::vector<T> ts; double A = 0; int glassMat = -1;
    // one normal per position: the inner face then stays closed where the mesh has split normals
    Weld w; std::vector<D3> nr; std::vector<std::array<int, 3>> ids;
    for (uint32_t i : g.tris) {
        T t; std::array<int, 3> id;
        t.mat = 0; for (auto& s : p.submeshes) if (i >= s.firstIndex && i < s.firstIndex + s.indexCount) t.mat = s.material;
        if (m.materials[size_t(t.mat)].role == R_GLASS) glassMat = t.mat;
        for (int k = 0; k < 3; ++k) {
            const Vertex& v = p.verts[p.indices[i + uint32_t(k)]];
            t.p[k] = {v.pos[0], v.pos[1], v.pos[2]}; id[size_t(k)] = w.add(t.p[k]); t.p[k] = w.p[size_t(id[size_t(k)])];
            if (nr.size() < w.p.size()) nr.push_back({0, 0, 0});
            nr[size_t(id[size_t(k)])] = nr[size_t(id[size_t(k)])] + D3{v.nrm[0], v.nrm[1], v.nrm[2]};
        }
        A += 0.5 * len(cross(t.p[1] - t.p[0], t.p[2] - t.p[0])); t.acc = A;
        ts.push_back(t); ids.push_back(id);
    }
    for (size_t i = 0; i < ts.size(); ++i) for (int k = 0; k < 3; ++k) ts[i].n[k] = unit(nr[size_t(ids[i][size_t(k)])]);
    // ---- cell centres: spread evenly, closer together near the hit
    D3 hit{o.impact[0], o.impact[1], o.impact[2]};
    double size = std::max(0.012, double(o.size));
    auto radius = [&](D3 q) { double k = o.hasImpact ? std::min(1.6, 0.30 + 3.2 * len(q - hit)) : 1.0; return 0.72 * size * k; };
    std::vector<D3> site;
    const double gc = 0.72 * size * 1.6;   // the largest distance two centres ever need
    std::unordered_map<int64_t, std::vector<int>> sg;
    auto sk = [&](D3 q, int a, int b, int c) { return (int64_t(std::floor(q.x / gc) + a) * 73856093) ^ (int64_t(std::floor(q.y / gc) + b) * 19349663) ^ (int64_t(std::floor(q.z / gc) + c) * 83492791); };
    int tries = int(std::min(24000.0, 40.0 * A / (size * size) * (o.hasImpact ? 3.0 : 1.0))) + 40;
    if (o.web && o.hasImpact) {      // cell centres on rays and rings: their borders are the cracks
        D3 N{0, 0, 0}; double far = 0; for (auto& t : ts) { N = N + cross(t.p[1] - t.p[0], t.p[2] - t.p[0]); for (auto& q : t.p) far = std::max(far, len(q - hit)); } N = unit(N); const D3 X = unit(std::fabs(N.y) < .8 ? cross(D3{0, 1, 0}, N) : cross(D3{1, 0, 0}, N)), Y = cross(N, X);
        std::vector<double> ray; const int spokes = std::max(3, o.spokes); const double turn = 2 * 3.14159265358979; for (int k = 0; k < spokes; ++k) ray.push_back(turn * (k + .8 * (U() - .5)) / spokes);
        auto drop = [&](D3 c) { double best = 1e9, h = 0; for (size_t i = 0; i < ts.size(); i += 1 + ts.size() / 1500) { const D3 g0 = ts[i].p[0] - c; const double hh = dot(g0, N), d2 = dot(g0, g0) - hh * hh; if (d2 < best) { best = d2; h = hh; } } if (best < .05 * .05 + size * size) site.push_back(c + N * h); };
        // each sector breaks across at its own distances, so the rings do not close; far out they split in two
        for (int k = 0; k < spokes; ++k) { const double a0 = ray[size_t(k)], a1 = ray[size_t((k + 1) % spokes)] + (k + 1 == spokes ? turn : 0); for (double r = (.25 + .35 * U()) * size * o.rings; r < far + size;) { const int sub = r * (a1 - a0) > 3.2 * size ? 2 : 1; for (int q = 0; q < sub; ++q) { const double a = a0 + (a1 - a0) * (q + .5 + .3 * (U() - .5)) / sub, e = r * (1 + (sub > 1 ? .35 : .1) * (U() - .5)); drop(hit + X * (e * std::cos(a)) + Y * (e * std::sin(a))); }
            const double next = r * (1.35 + .55 * U() + .6 * std::min(1.0, r / .5)) * (.45 + .55 * o.rings); r = o.rings > 1 ? std::min(next, r + .10 + .07 * U()) : next; } }
        // a lens as wide as the car breaks across again and again, far from the hit too
        if (o.rings > 1 && far > .30) for (int i = 0; i < 500; ++i) { const double w0 = U() * A; size_t k = 0; while (k + 1 < ts.size() && ts[k].acc < w0) ++k; double a = U(), b = U(); if (a + b > 1) { a = 1 - a; b = 1 - b; } const D3 q = ts[k].p[0] + (ts[k].p[1] - ts[k].p[0]) * a + (ts[k].p[2] - ts[k].p[0]) * b; if (len(q - hit) < .20) continue; bool free = true; for (auto& c : site) free = free && len(c - q) > .115; if (free) site.push_back(q); }
        tries = 0;
    }
    for (int i = 0; i < tries && site.size() < 1200; ++i) {
        double r = U() * A;
        const T& t = *std::lower_bound(ts.begin(), ts.end(), r, [](const T& a, double v) { return a.acc < v; });
        double u = std::sqrt(U()), v = U();
        D3 q = t.p[0] * (1 - u) + t.p[1] * (u * (1 - v)) + t.p[2] * (u * v);
        double rq = radius(q); bool ok = true;
        for (int a = -1; a <= 1 && ok; ++a) for (int b = -1; b <= 1 && ok; ++b) for (int c = -1; c <= 1 && ok; ++c) {
            auto it = sg.find(sk(q, a, b, c));
            if (it != sg.end()) for (int s : it->second) { D3 e = site[size_t(s)] - q; if (dot(e, e) < rq * rq) { ok = false; break; } }
        }
        if (ok) { sg[sk(q, 0, 0, 0)].push_back(int(site.size())); site.push_back(q); }
    }
    // ---- cut every triangle by the cells around it
    struct V { D3 p, n; };
    struct Poly { std::vector<V> v; int mat; };
    std::vector<std::vector<Poly>> cell(site.size());
    std::vector<std::vector<std::pair<int, Poly>>> cuts(ts.size());
    spread(ts.size(), [&](size_t ti) {
        const T& t = ts[ti];
        thread_local std::vector<V> cur, nxt;
        thread_local std::vector<double> sd;
        sd.resize(site.size());
        D3 c = (t.p[0] + t.p[1] + t.p[2]) * (1.0 / 3);
        double rad = std::max({len(t.p[0] - c), len(t.p[1] - c), len(t.p[2] - c)}), dm = 1e9;
        for (size_t i = 0; i < site.size(); ++i) { D3 e = site[i] - c; sd[i] = dot(e, e); dm = std::min(dm, sd[i]); }
        double lim = std::sqrt(dm) + 2 * rad + 1e-6;
        std::vector<int> near;
        for (int i = 0; i < int(site.size()); ++i) if (sd[size_t(i)] <= lim * lim) near.push_back(i);
        std::sort(near.begin(), near.end(), [&](int a, int b) { return sd[size_t(a)] != sd[size_t(b)] ? sd[size_t(a)] < sd[size_t(b)] : a < b; });   // the nearest cut most: cells that miss the triangle drop out at once
        for (int i : near) {
            cur.clear(); for (int k = 0; k < 3; ++k) cur.push_back({t.p[k], t.n[k]});
            for (int j : near) if (j != i) {
                // the bisector is always taken from the lower index, so both cells cut at exactly the same points
                int a = std::min(i, j), b = std::max(i, j);
                D3 n = site[size_t(b)] - site[size_t(a)]; double d = dot(n, (site[size_t(a)] + site[size_t(b)]) * 0.5), sg = i == a ? 1.0 : -1.0;
                nxt.clear();
                for (size_t k = 0; k < cur.size(); ++k) {
                    const V &x = cur[k], &y = cur[(k + 1) % cur.size()];
                    double dx = sg * (dot(n, x.p) - d), dy = sg * (dot(n, y.p) - d);
                    if (dx <= 0) nxt.push_back(x);
                    if ((dx < 0 && dy > 0) || (dx > 0 && dy < 0)) { double q = dx / (dx - dy); nxt.push_back({x.p + (y.p - x.p) * q, x.n + (y.n - x.n) * q}); }
                }
                cur.swap(nxt);
                if (cur.size() < 3) break;
            }
            if (cur.size() >= 3) cuts[ti].push_back({i, {cur, t.mat}});
        }
    });
    for (auto& c : cuts) for (auto& q : c) cell[size_t(q.first)].push_back(std::move(q.second));
    std::vector<Shard> made(cell.size());
    // ---- close each cell: outer face, inner face, rim
    spread(cell.size(), [&](size_t ci) {
        auto& polys = cell[ci];
        if (polys.empty()) return;
        Weld q; std::vector<D3> n; std::vector<std::array<int, 4>> f; std::map<std::pair<int, int>, int> edges;
        double area = 0; D3 cen{0, 0, 0};
        for (auto& po : polys) {
            std::vector<int> id;
            for (auto& v : po.v) { int a = q.add(v.p); if (n.size() < q.p.size()) n.push_back({0, 0, 0}); n[size_t(a)] = n[size_t(a)] + unit(v.n); if (id.empty() || (id.back() != a && id.front() != a)) id.push_back(a); }
            for (size_t k = 1; k + 1 < id.size(); ++k) f.push_back({id[0], id[k], id[k + 1], po.mat});
        }
        for (auto& t : f) {
            for (int k = 0; k < 3; ++k) ++edges[{t[size_t(k)], t[size_t((k + 1) % 3)]}];
            D3 a = q.p[size_t(t[0])], b = q.p[size_t(t[1])], c = q.p[size_t(t[2])]; double w2 = 0.5 * len(cross(b - a, c - a));
            area += w2; cen = cen + (a + b + c) * (w2 / 3);
        }
        if (area < 1e-7) return;
        for (auto& v : n) v = unit(v);
        Shard s; s.area = float(area); s.mass = float(area * o.thickness * 2500.0); cen = cen * (1.0 / area);
        Part& M = s.mesh; M.name = p.name + "_Shard"; M.kind = PK_STATIC;
        auto vert = [&](D3 a, D3 nn) { Vertex v{}; put(v.pos, a); put(v.nrm, nn); v.uv[1] = p.verts[p.indices[g.tris[0]]].uv[1]; M.verts.push_back(v); return uint32_t(M.verts.size() - 1); };
        const uint32_t N = uint32_t(q.p.size()); s.faceVerts = N;
        auto inner = [&](int i) { return q.p[size_t(i)] - n[size_t(i)] * double(o.thickness); };
        for (uint32_t i = 0; i < N; ++i) vert(q.p[i], n[i]);
        for (uint32_t i = 0; i < N; ++i) vert(inner(int(i)), n[i] * -1.0);
        std::map<int, std::vector<uint32_t>> by;
        for (auto& t : f) {
            for (int k = 0; k < 3; ++k) by[t[3]].push_back(uint32_t(t[size_t(k)]));
            for (int k : {0, 2, 1}) by[t[3]].push_back(N + uint32_t(t[size_t(k)]));
        }
        auto& rim = by[glassMat >= 0 ? glassMat : f[0][3]];
        for (auto& e : edges) {
            int a = e.first.first, b = e.first.second;
            auto it = edges.find({b, a});
            int open = e.second - (it == edges.end() ? 0 : it->second);
            for (int r = 0; r < open; ++r) {
                D3 nn = unit(cross(q.p[size_t(b)] - q.p[size_t(a)], n[size_t(a)] + n[size_t(b)]));
                uint32_t v0 = vert(q.p[size_t(a)], nn), v1 = vert(q.p[size_t(b)], nn), v2 = vert(inner(b), nn), v3 = vert(inner(a), nn);
                for (uint32_t i : {v1, v0, v3, v1, v3, v2}) rim.push_back(i);
            }
        }
        for (auto& b : by) { M.submeshes.push_back({b.first, uint32_t(M.indices.size()), uint32_t(b.second.size())}); M.indices.insert(M.indices.end(), b.second.begin(), b.second.end()); }
        put(s.center, cen);
        made[ci] = std::move(s);
    });
    for (auto& s : made) if (!s.mesh.indices.empty()) out.push_back(std::move(s));
    return out;
}

std::shared_ptr<const GlassSet> prepareGlass(const VehicleMesh& m, const ShatterOptions& o) {
    auto prepared = std::make_shared<GlassSet>();
    auto panes = findPanes(m);
    prepared->reserve(panes.size());
    for (auto& pane : panes) {
        auto shards = shatterPane(m, pane, o);
        prepared->push_back({std::move(pane), std::move(shards)});
    }
    return prepared;
}
GlassState::GlassState(std::shared_ptr<const GlassSet> prepared)
    : panes(std::move(prepared)), broken(panes ? panes->size() : 0) {}
bool GlassState::intact(size_t index) const {
    return index < broken.size() && !broken[index];
}
const PreparedPane* GlassState::breakPane(size_t index) {
    if (!intact(index) || (*panes)[index].shards.empty()) return nullptr;
    broken[index] = 1;
    return &(*panes)[index];
}
void GlassState::reset() {
    std::fill(broken.begin(), broken.end(), 0);
}

void removePane(VehicleMesh& m, const GlassPane& g) {
    // the triangles collapse in place: every index keeps its position, so other panes and GPU offsets stay valid
    Part& p = m.parts[size_t(g.part)];
    for (uint32_t i : g.tris) if (size_t(i) + 2 < p.indices.size()) p.indices[i + 1] = p.indices[i + 2] = p.indices[i];
}

// ---------------------------------------------------------------- even panels
void refinePanels(VehicleMesh& m, float maxEdge) {
    maxEdge = std::max(0.005f, maxEdge);
    for (auto& p : m.parts) {
        if (!(p.name == "Body" || p.name == "Bed" || p.name == "Hood" || p.name == "Trunk_Lid" || p.name == "Tailgate" ||
              p.name == "Engine_Cover" || starts(p.name, "Door_") || starts(p.name, "Fender_") || starts(p.name, "Bumper_Cover_"))) continue;
        for (int round = 0; round < 12; ++round) {
            // an edge is split by its length alone: triangles on both sides of it, also in another part, agree
            std::unordered_map<uint64_t, uint32_t> mids; bool any = false; std::vector<uint32_t> idx; idx.reserve(p.indices.size() * 2);
            auto mid = [&](uint32_t a, uint32_t b) -> uint32_t {
                uint64_t key = (uint64_t(std::min(a, b)) << 32) | std::max(a, b);
                auto it = mids.find(key); if (it != mids.end()) return it->second;
                Vertex v = p.verts[a]; const Vertex& w = p.verts[b]; float d2 = 0, l = 0;
                for (int c = 0; c < 3; ++c) d2 += (v.pos[c] - w.pos[c]) * (v.pos[c] - w.pos[c]);
                if (d2 <= maxEdge * maxEdge) return mids[key] = UINT32_MAX;
                for (int c = 0; c < 3; ++c) { v.pos[c] = 0.5f * (v.pos[c] + w.pos[c]); v.nrm[c] += w.nrm[c]; l += v.nrm[c] * v.nrm[c]; }
                l = std::sqrt(l); if (l > 1e-6f) for (float& c : v.nrm) c /= l; else std::memcpy(v.nrm, w.nrm, sizeof(v.nrm));
                if (!p.restPos.empty()) for (size_t c = 0; c < 3; ++c) p.restPos.push_back(0.5f * (p.restPos[3 * a + c] + p.restPos[3 * b + c]));
                p.verts.push_back(v); any = true;
                return mids[key] = uint32_t(p.verts.size() - 1);
            };
            for (auto& s : p.submeshes) {
                uint32_t first = uint32_t(idx.size());
                for (uint32_t i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) {
                    uint32_t v[3] = {p.indices[i], p.indices[i + 1], p.indices[i + 2]}, e[3]; int n = 0;
                    for (int k = 0; k < 3; ++k) { e[k] = mid(v[k], v[(k + 1) % 3]); n += e[k] != UINT32_MAX; }
                    auto T = [&](uint32_t a, uint32_t b, uint32_t c) { idx.push_back(a); idx.push_back(b); idx.push_back(c); };
                    if (n == 0) T(v[0], v[1], v[2]);
                    else if (n == 3) { T(v[0], e[0], e[2]); T(e[0], v[1], e[1]); T(e[2], e[1], v[2]); T(e[0], e[1], e[2]); }
                    else {
                        int k = 0; if (n == 1) while (e[k] == UINT32_MAX) ++k; else while (e[k] != UINT32_MAX) ++k;
                        uint32_t a = v[k], b = v[(k + 1) % 3], c = v[(k + 2) % 3];
                        if (n == 1) { T(a, e[k], c); T(e[k], b, c); } else { uint32_t x = e[(k + 1) % 3], y = e[(k + 2) % 3]; T(a, b, x); T(a, x, y); T(y, x, c); }
                    }
                }
                s.firstIndex = first; s.indexCount = uint32_t(idx.size()) - first;
            }
            p.indices.swap(idx);
            if (!any) break;
        }
    }
}

}  // namespace vg
