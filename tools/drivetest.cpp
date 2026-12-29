// Exercise the assembled tyre, not a nominal cylinder. +Y up, +Z forward.
#include "../core/vehgen.h"
#include "../core/vk_damage.h"
#include "isect.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

using namespace vg;

// A plate wider than the tyre, with no vertex over the tread. The nearest
// point is in the middle of an edge after clipping to the tread width.
static bool travelTest() {
    VehicleMesh m{};
    m.wheels[0].front = true;
    if (wheelBumpLimit(m,0,0) || wheelBumpLimit(m,-1,0) || wheelBumpLimit(m,4,0)) return false;
    m.materials.resize(1);
    m.materials[0].name = "Tyre_Rubber";
    m.wheel.resize(1);
    m.wheel[0].verts = {{{-0.1f,0.3f,0}}, {{0.1f,0.3f,0}}, {{0.1f,0,0.3f}}};
    m.wheel[0].indices = {0,1,2};
    m.wheel[0].submeshes = {{0,0,3}};
    m.parts.resize(1);
    auto& plate = m.parts[0];
    plate.verts = {{{-1,0.36f,-1}}, {{1,0.36f,-1}}, {{1,0.36f,1}}};
    plate.indices = {0,1,2};
    if (std::abs(wheelBumpLimit(m,0,0) - 0.057f) > 1e-5f ||
        wheelBumpLimit(m,0,0,0.04f) != 0.04f || wheelBumpLimit(m,0,0,0.1f,-0.1f)) return false;
    for (auto& v : plate.verts) v.pos[1] = 0.29f;
    if (wheelBumpLimit(m,0,0)) return false;
    for (auto& v : plate.verts) v.pos[1] = -0.40f;
    return wheelBumpLimit(m,0,0) == 0.1f;
}

static bool clearance(const VehicleMesh& m, int wheelIndex, int design) {
    const auto& hub = m.wheels[wheelIndex];
    isect::Soup soup;
    const int body = soup.addObject("body"), tyre = soup.addObject("tyre");
    std::vector<const char*> names;
    std::vector<isect::Tri> rubber;
    const auto& wheel = hub.front ? m.wheel : m.wheelRear;
    for (const auto& p : wheel) for (const auto& sm : p.submeshes) {
        if (m.materials.at(sm.material).name != "Tyre_Rubber") continue;
        for (unsigned i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; i += 3) {
            isect::Tri t;
            t.obj = tyre;
            for (int j = 0; j < 3; ++j) {
                const float* v = p.verts.at(p.indices.at(i+j)).pos;
                t.v[j] = {hub.leftSide ? -v[0] : v[0], v[1], v[2]};
            }
            rubber.push_back(t);
        }
    }
    if (rubber.empty()) return false;
    float extent = 0;
    for (const auto& t : rubber) for (auto v : t.v)
        extent = std::max(extent, std::sqrt(v.x*v.x + v.z*v.z));
    extent = std::max(extent, (hub.front ? m.wheelRadius : m.wheelRadiusRear) + 0.10f) + 0.005f;
    for (const auto& p : m.parts) if (!axlePart(p)) for (size_t i = 0; i < p.indices.size(); i += 3) {      // arms and springs go along with the wheel: harekettest looks at them
        isect::Tri t;
        t.obj = body;
        for (int j = 0; j < 3; ++j) {
            const float* v = p.verts.at(p.indices.at(i+j)).pos;
            t.v[j] = {v[0]-hub.pos[0], v[1]-hub.pos[1], v[2]-hub.pos[2]};
        }
        // Reject only if all three vertices are outside the same plane.
        auto outside = [&](float a, float b, float c) {
            return std::min({a,b,c}) > extent || std::max({a,b,c}) < -extent;
        };
        auto& v = t.v;
        if (outside(v[0].x,v[1].x,v[2].x) || outside(v[0].y,v[1].y,v[2].y) || outside(v[0].z,v[1].z,v[2].z)) continue;
        soup.tris.push_back(t);
        names.push_back(p.name.c_str());
    }
    if (names.empty()) return false;
    struct Pose { int degrees, mm; };
    std::vector<Pose> poses = {{0,0}, {15,0}, {-30,0}, {30,0}, {0,50}, {30,50}, {-30,50}};
    bool ok = true;
    // straight ahead a low car has 6 to 10 cm of travel, as real ones do: the mesh itself says how much, and nothing may touch up to there
    for (int deg : {0,-30,30}) {
        if (deg && !hub.front) continue;
        const float limit = wheelBumpLimit(m,wheelIndex,deg * 0.017453293f);
        if (!(limit >= (deg ? 0.05f : 0.06f) && limit <= 0.10f)) {
            std::printf("S%02d wheel %d, %d deg travel %.4f m\n",design,wheelIndex,deg,limit);
            ok = false;
        } else poses.push_back({deg,int(1000*limit)});
    }
    for (auto pose : poses) {
        if (!hub.front && pose.degrees) continue;
        soup.tris.resize(names.size());
        const float angle = pose.degrees * 0.017453293f, c = std::cos(angle), s = std::sin(angle);
        for (auto t : rubber) {
            for (auto& v : t.v) v = {v.x*c+v.z*s, v.y+pose.mm*0.001f, v.z*c-v.x*s};
            soup.tris.push_back(t);
        }
        const auto hits = isect::count(soup, 0.03f, 0.0005f, false);
        if (hits.crossPairs) {
            std::printf("S%02d %c%c %d deg +%d mm, %zu crossings, first %s\n", design, hub.front ? 'F':'R', hub.leftSide ? 'L':'R',
                pose.degrees, pose.mm, hits.crossPairs, names.at(hits.hits.front().ta));
            ok = false;
        }
    }
    return ok;
}

// Intersect the actual transparent triangles with a horizontal line through
// both panes. Separate bounding boxes can overlap on a raked B-pillar.
struct WindowSpan {
    float lo = 1e6f, hi = -1e6f;
    void add(float v) { lo = std::min(lo,v); hi = std::max(hi,v); }
    float width() const { return hi - lo; }
};

static WindowSpan windowSpan(const VehicleMesh& m, const char* name, float height = -1) {
    WindowSpan span;
    for (const auto& p : m.parts) if (p.name == name) {
        for (const auto& sm : p.submeshes) {
            const auto& mat = m.materials.at(sm.material).name;
            if (mat != "Glass_Side" && mat != "Glass_Privacy") continue;
            for (auto i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; i += 3) {
                for (int k = 0; k < 3; ++k) {
                    const auto& a = p.verts[p.indices[i+k]].pos;
                    if (height < 0) { span.add(a[1]); continue; }
                    const auto& b = p.verts[p.indices[i+(k+1)%3]].pos;
                    if ((a[1] <= height) == (b[1] <= height)) continue;
                    span.add(a[2] + (height-a[1]) * (b[2]-a[2]) / (b[1]-a[1]));
                }
            }
        }
    }
    return span;
}

static bool cabinGlass(const VehicleMesh& m, int design) {
    bool open = true;      // no roof lining: an open car has no side glass to measure
    for (const auto& p : m.parts) for (const auto& sm : p.submeshes) if (sm.indexCount && m.materials.at(sm.material).name.rfind("Headliner",0) == 0) open = false;
    if (open) return true;
    const bool van = design == 9;
    const bool tall = van || design == 8 || design == 21;
    for (const auto side : {"_L","_R"}) {
        const auto front = std::string("Door_F") + side;
        const auto rear = std::string("Door_R") + side;
        const auto f = windowSpan(m,front.c_str()), r = windowSpan(m,rear.c_str());
        const float height = m.bmax[1] - m.bmin[1];
        if (f.width() < 0.16f || f.width() > height * 0.36f) return false;
        const bool four = std::any_of(m.parts.begin(),m.parts.end(),[&](const Part& p){ return p.name == rear; });
        if (tall && !four) return false;
        if (!four) continue;
        const float lo = std::max(f.lo,r.lo), hi = std::min(f.hi,r.hi);
        if (hi - lo < 0.20f || r.width() > height * 0.36f) return false;
        for (float t : {0.35f,0.50f,0.65f}) {
            const float y = lo + t * (hi - lo);
            const auto a = windowSpan(m,front.c_str(),y), b = windowSpan(m,rear.c_str(),y);
            const float gap = a.lo - b.hi; // two ceramic borders plus the post
            if (a.width() < 0.38f || b.width() < 0.30f || gap < (tall ? 0.12f : 0.075f) || gap > 0.18f) {
                std::printf("S%02d%s glass at %.3f m, front %.3f rear %.3f post + frit %.3f\n",
                            design,side,y,a.width(),b.width(),gap);
                return false;
            }
        }
    }
    return true;
}

static bool lights(const VehicleMesh& m, bool hidden = false) {
    int signals = 0, beams = 0;
    for (const auto& p : m.parts) {
        if (p.name.rfind("Lamp_",0) && p.name.rfind("Headlamp_",0)) continue;
        const bool left = p.name.back() == 'L';
        const int bit = left ? 1 : 2;
        for (const auto& sm : p.submeshes) {
            const auto flags = m.materials.at(sm.material).flags;
            if ((flags & MF_LIGHT_INDICATOR) && sm.indexCount) signals |= bit;
            if (!(flags & MF_LIGHT_HEAD) || p.name.rfind(hidden ? "Headlamp_Hidden_" : "Lamp_Low_",0)) continue;
            for (const auto& socket : m.sockets) {
                if (socket.name != (left ? "SKT_Light_Headlamp_L" : "SKT_Light_Headlamp_R")) continue;
                if (left != (socket.pos[0] > 0)) return false;
                for (int k = 0; k < 3; ++k) {
                    float lo = 1e9f, hi = -1e9f;
                    for (unsigned i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; ++i) {
                        const float x = p.verts.at(p.indices.at(i)).pos[k];
                        lo = std::min(lo,x); hi = std::max(hi,x);
                    }
                    if (socket.pos[k] < lo || socket.pos[k] > hi) return false;
                }
                beams |= bit;
            }
        }
    }
    return beams == 3 && (hidden || signals == 3);
}

static double mass(const VehicleMesh& m, float target = 0) {
    DamageOptions opt;
    opt.curbMassKg = target;
    double kg = 0;
    for (const auto& piece : buildDamage(m,opt)) {
        if (!(piece.mass > 0)) return -1;
        kg += piece.mass;
    }
    return kg;
}

static int repeaters(const VehicleMesh& m) {
    int sides = 0;
    for (const auto& p : m.parts) if (p.name.rfind("Mirror_",0) == 0)
        for (const auto& sm : p.submeshes) if (sm.indexCount && (m.materials.at(sm.material).flags & MF_LIGHT_INDICATOR))
            sides |= p.name.back() == 'L' ? 1 : 2;
    return sides;
}

int main(int argc, char** argv) {
    const bool file = argc == 3;      // drivetest kit car.vveh: that car alone
    if (argc < 2 || argc > 4) return 1;      // drivetest kit [part parts]: every parts-th design only, for running side by side
    const int part = argc == 4 ? std::atoi(argv[2]) : 0, parts = argc == 4 ? std::max(1, std::atoi(argv[3])) : 1;
    const auto kit = loadKitFile(argv[1]);
    if (!kit) return 1;
    GenOptions o;
    o.runtimeBody = true;
    int failures = 0;
    if (!travelTest()) { std::puts("wheel travel geometry"); ++failures; }
    Spec own; if (file && !loadSpecFile(argv[2], own)) return 1;
    for (int i = part; i < (file ? 1 : designCount()); i += parts) {
        o.lod = 1;
        const auto spec = file ? own : randomSpec(*kit,20261223,i);
        const auto m = assemble(*kit,spec,o);
        int wheels = 0;
        for (int k = 0; k < 4; ++k) {
            const auto& w = m.wheels[k];
            wheels |= 1 << ((w.front ? 0 : 2) + (w.leftSide ? 0 : 1));
            if (!clearance(m,k,i)) ++failures;
        }
        if (wheels != 15 || !lights(m)) { std::printf("S%02d wheels or lights\n", i); ++failures; }
        if (!cabinGlass(m,i)) { std::printf("S%02d cabin glass\n", i); ++failures; }
        if (i == 0 || i == 8 || i == 17 || i == 22 || i == 24 || i == 25) {
            const double kg = mass(m);
            size_t lod2Detail = 0, lod2Total = 0;
            for (int lod : {0,2,3}) {
                o.lod = lod;
                const auto other = assemble(*kit,spec,o);
                if (!lights(other) || repeaters(m) != repeaters(other) || !(kg > 0 && std::abs(kg-mass(other)) < 0.01)) {
                    std::printf("S%02d LOD%d mass or lights\n",i,lod); ++failures;
                }
                size_t detail = 0;
                for (const auto& p : other.parts)
                    if (p.name.rfind("Bumper_F_",0) == 0 || p.name.rfind("Bumper_R_",0) == 0) detail += p.indices.size();
                if (lod == 2) { lod2Detail = detail; lod2Total = other.triangleCount(); }
                if (lod == 3 && other.triangleCount() >= lod2Total) { std::printf("S%02d traffic mesh\n",i); ++failures; }
                if (!file && lod == 3 && (!detail || detail > lod2Detail)) { std::printf("S%02d bumper detail\n",i); ++failures; }
            }
            if (i == 0) {
                if (std::abs(mass(m,1450)-1450) > 0.01) ++failures;
                const auto data = bakeVMesh(m);
                VehicleMesh restored;
                if (!loadVMesh(data.data(),data.size(),restored) || std::abs(kg-mass(restored)) > 0.01) ++failures;
                restored.curbMassKg = 0;
                const auto old = bakeVMesh(restored);
                if (!loadVMesh(old.data(),old.size(),restored) || restored.curbMassKg != 0) ++failures;
            }
        }
        std::fflush(stdout);
    }
    if (file) { std::printf("%d failures\n", failures); return failures ? 1 : 0; }
    // A strongly swept outline can have no rim in the lower outer quadrant.
    o.lod = 3;
    for (uint32_t seed : {2454034692u, 321995064u, 4174713066u}) {
        if (!lights(assemble(*kit,randomSpec(*kit,seed),o))) {
            std::printf("swept lamp seed %u\n", unsigned(seed)); ++failures;
        }
    }
    auto legacy = designSpec(*kit,17);
    legacy.seti(P_GRILLE,20);
    if (!lights(assemble(*kit,legacy,o),true)) { std::puts("hidden lamp sockets"); ++failures; }
    std::printf("%d designs, %d failures\n",designCount(),failures);
    return failures ? 2 : 0;
}
