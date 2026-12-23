// isect_kit - counts parts passing through each other in assembled cars:
// factory look, extreme proportions and every rim design on every body.
//   isect_kit <kit.vkit> [body] [--visible]
//   isect_kit <kit.vkit> --lamps [lamp.vfar]    mounted lamps on baked and generated bodies
//   isect_kit <kit.vkit> <car.vveh> [...]     the generated body of saved cars: every pair that can be seen crossing
#include "../core/vehgen.h"
#include "../core/vk_lampfit.h"
#include "isect.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <set>
#include <algorithm>
#include <vector>
#include <map>
#include <cstdlib>
using namespace vg;

static isect::Soup soupOf(const VehicleMesh& m, float minZ = -1.e9f) {
    isect::Soup soup;
    auto add = [&](const Part& p, bool mir, const float* off, const std::string& tag) {
        for (auto& sm : p.submeshes) {
            int ob = soup.addObject(tag + p.name + "/" + m.materials[sm.material].name);
            for (uint32_t i = 0; i < sm.indexCount; i += 3) {
                isect::Tri t; t.obj = ob;
                for (int k = 0; k < 3; ++k) {
                    const Vertex& v = p.verts[p.indices[sm.firstIndex + i + k]];
                    t.v[k] = {mir ? -v.pos[0] : v.pos[0], v.pos[1], v.pos[2]};
                    if (off) { t.v[k].x += off[0]; t.v[k].y += off[1]; t.v[k].z += off[2]; }
                }
                if (std::max({t.v[0].z,t.v[1].z,t.v[2].z})>=minZ) soup.tris.push_back(t);
            }
        }
    };
    for (auto& p : m.parts) add(p, false, nullptr, "");
    static const char* wn[4] = {"WFL:", "WFR:", "WRL:", "WRR:"};
    for (int k = 0; k < 4; ++k)
        for (auto& p : (m.wheels[k].front || m.wheelRear.empty()) ? m.wheel : m.wheelRear) add(p, m.wheels[k].leftSide, m.wheels[k].pos, wn[k]);
    return soup;
}

struct Count { std::map<std::string, size_t> visPairs; std::vector<char> visFlags; size_t all = 0, wheel = 0, rimCal = 0, vis = 0, body = 0, wb = 0, wbVis = 0; isect::Result r; isect::Soup s; };
static Count measure(const Kit& kit, const Spec& s, bool vis, bool runtime = false) {
    Count c;
    GenOptions o; o.runtimeBody = runtime;
    VehicleMesh m = assemble(kit, s, o);
    c.s = soupOf(m);
    c.r = isect::count(c.s, 0.03f, 0.0005f, false);
    c.all = c.r.crossPairs;
    for (auto& h : c.r.hits) {
        bool wa = c.s.names[h.a][0] == 'W' && c.s.names[h.a][3] == ':', wb = c.s.names[h.b][0] == 'W' && c.s.names[h.b][3] == ':';
        if (wa && wb && c.s.names[h.a].substr(0, 4) == c.s.names[h.b].substr(0, 4)) {             // inside one wheel
            c.wheel++;
            const std::string &na = c.s.names[h.a], &nb = c.s.names[h.b];
            bool rimA = na.find(":Rim/") != std::string::npos, rimB = nb.find(":Rim/") != std::string::npos;
            bool calA = na.find("Caliper") != std::string::npos, calB = nb.find("Caliper") != std::string::npos;
            if ((rimA && calB) || (rimB && calA)) c.rimCal++;
        }
        else if (wa || wb) c.wb++;                                                                   // wheel vs body / other wheel
        else c.body++;
    }
    if (vis) {
        std::vector<char> see(c.s.names.size(), 0);
        for (size_t i = 0; i < see.size(); ++i) {
            const std::string& n = c.s.names[i];
            see[i] = n.find("/Glass") != std::string::npos || n.find("Lens") != std::string::npos;
        }
        for (auto& mt : m.materials) (void)mt;
        auto v = isect::visible(c.s, c.r.hits, see);
        c.visFlags = v;
        for (size_t i = 0; i < v.size(); ++i) {
            const std::string &na = c.s.names[c.r.hits[i].a], &nb = c.s.names[c.r.hits[i].b];
            bool wa = na[3] == ':', wb2 = nb[3] == ':';
            if (!v[i]) continue;
            if (wa && wb2 && na.substr(0, 4) == nb.substr(0, 4)) continue;   // tyre seated on rim etc.
            if (wa || wb2) c.wbVis++; else { c.vis++; c.visPairs[na < nb ? na + " x " + nb : nb + " x " + na]++; }
        }
    }
    return c;
}

// Check actual installed LOD0 meshes. Unlike the visibility diagnostic this
// must also catch missing optics, missed cuts and hidden penetrations.
static bool checkMount(const Kit& kit, const Spec& spec, bool generated, const LampBuild& src) {
    GenOptions opt;
    opt.runtimeBody = generated;
    opt.lod = 0;
    std::string error;
    opt.lampError = &error;
    VehicleMesh m = assemble(kit, spec, opt);
    if (!error.empty()) { std::printf("  mount error: %s\n",error.c_str()); return false; }
    std::map<std::string,const Part*> parts;
    for (const auto& p:m.parts) parts.emplace(p.name,&p);

    // Every workshop part must occur on both sides. Compare actual indices
    // and winding too: a reflected position with the old winding disappears
    // with back-face culling. LOD0 keeps the workshop's original vertex order.
    const Part *pocket=nullptr, *left=nullptr, *right=nullptr;
    std::set<std::string> lampNames;
    float mirror=0, gap=0, minZ=1.e9f;
    size_t rimPoints=0;
    for (const Part& p:src.mesh.parts) {
        std::string other=p.name;
        if (other.size()<2 || other.substr(other.size()-2)!="_L") return false;
        other.back()='R';
        lampNames.insert(p.name); lampNames.insert(other);
        const auto *a=parts[p.name], *b=parts[other];
        if (!a || !b || a->indices.empty() || a->indices.size()!=b->indices.size() ||
            a->verts.size()!=b->verts.size() || a->verts.size()!=p.verts.size()) {
            std::printf("  missing or changed geometry: %s\n",p.name.c_str());
            return false;
        }
        for (size_t i=0; i<a->verts.size(); ++i) {
            const auto &u=a->verts[i], &v=b->verts[i];
            minZ=std::min({minZ,u.pos[2],v.pos[2]});
            if (!(u.pos[0]>0 && v.pos[0]<0)) return false;
            mirror=std::max(mirror,std::hypot(u.pos[0]+v.pos[0],u.pos[1]-v.pos[1],u.pos[2]-v.pos[2]));
        }
        for (size_t i=0; i<a->indices.size(); i+=3) {
            if (a->indices[i]!=b->indices[i] || a->indices[i+1]!=b->indices[i+2] || a->indices[i+2]!=b->indices[i+1]) {
                std::printf("  winding: %s\n",p.name.c_str()); return false;
            }
        }
        if (p.name=="Bay_Headlamp_L") { pocket=&p; left=a; right=b; }
    }
    if (!pocket || src.cutLines.empty()) return false;

    // Locate the workshop rim vertices by their original cut-line positions.
    // Check both installed copies against referenced vertices of the painted
    // exterior, including panels split off after the cut.
    std::vector<const float*> skin;
    for (const auto& p:m.parts) if (!lampNames.count(p.name)) {
        for (auto& sm:p.submeshes) if (m.materials[sm.material].flags & MF_PAINT)
            for (uint32_t j=0; j<sm.indexCount; ++j)
                skin.push_back(p.verts[p.indices[sm.firstIndex+j]].pos);
    }
    std::sort(skin.begin(),skin.end(),[](auto a,auto b){return a[0]<b[0];});
    for (auto& loop:src.cutLines) for (auto& q:loop) {
        size_t i=0;
        while (i<pocket->verts.size()) {
            const float* v=pocket->verts[i].pos;
            if (std::hypot(v[0]-q[0],v[1]-q[1],v[2]-q[2])<1e-5f) break;
            ++i;
        }
        if (i==pocket->verts.size()) { std::puts("  missing cut vertex"); return false; }
        for (auto p:{left,right}) {
            const float* v=p->verts[i].pos;
            float best=1.f;
            auto it=std::lower_bound(skin.begin(),skin.end(),v[0]-0.001f,
                [](const float* pos,float x){return pos[0]<x;});
            for (; it!=skin.end() && (*it)[0]<=v[0]+0.001f; ++it) {
                const auto u=*it;
                best=std::min(best,std::hypot(v[0]-u[0],v[1]-u[1],v[2]-u[2]));
            }
            // If the aperture is broken, the closest point may be
            // outside the 1 mm search slab. Report a true 3D distance.
            if (best>0.001f) for (auto u:skin)
                best=std::min(best,std::hypot(v[0]-u[0],v[1]-u[1],v[2]-u[2]));
            gap=std::max(gap,best);
            ++rimPoints;
        }
    }
    // Include hidden hardware. Only triangles wholly behind both lights
    // can be discarded. Coalesce materials per part as lamptest does.
    auto soup=soupOf(m,minZ-0.001f);
    std::vector<int> ids;
    std::map<std::string,int> unique;
    for (auto& name:soup.names) {
        auto part=name.substr(0,name.find('/'));
        ids.push_back(unique.emplace(part,int(ids.size())).first->second);
        name=part;
    }
    for (auto& t:soup.tris) t.obj=ids[t.obj];
    auto result=isect::count(soup,0.009f,0.0002f,false);
    size_t crosses=0;
    for (auto& hit:result.byPair) {
        auto& a=soup.names[hit.first.first]; auto& b=soup.names[hit.first.second];
        if (lampNames.count(a) || lampNames.count(b)) {
            std::printf("  %s x %s: %zu\n",a.c_str(),b.c_str(),hit.second);
            crosses+=hit.second;
        }
    }
    std::printf("  pairs=%zu rim_points=%zu max_gap_mm=%.5f max_mirror_mm=%.5f crossings=%zu\n",
                src.mesh.parts.size(),rimPoints,gap*1000,mirror*1000,crosses);
    return rimPoints>0 && gap<=0.0001f && mirror<=0.0001f && crosses==0;
}

static int checkLamps(const Kit& kit, const char* path) {
    LampSpec lamp=lampTemplate(6);
    std::string err;
    if (path && !loadLampFile(path,lamp,&err)) { std::fprintf(stderr,"%s\n",err.c_str()); return 2; }
    const auto bytes=saveLamp(lamp);
    // Use precisely the quantised input that a saved car will load.
    if (!loadLamp(bytes.data(),bytes.size(),lamp,&err)) return 2;
    LampBuild source;
    if (!buildLamp(lamp,source,&err)) { std::fprintf(stderr,"%s\n",err.c_str()); return 2; }
    int total=0, failed=0;
    auto test=[&](Spec s,bool generated) {
        s.lamp=bytes;
        const bool swapped=selectHeadlamp(s,lampTemplateCount());
        std::printf("%s %s%s\n",generated?"generated":"kit",s.name,swapped?" (separate grille)":"");
        ++total;
        if (!checkMount(kit,s,generated,source)) { ++failed; std::puts("  FAILED"); }
        std::fflush(stdout);
    };
    for (int b=0;b<kitBodyCount(kit);++b) {
        test(factorySpec(kit,b),false);
        test(factorySpec(kit,b),true);
    }
    for (int i=0;i<designCount();++i) {
        auto s=designSpec(kit,i);
        if (grilleHidesLamps(s.geti(P_GRILLE))) test(s,true);
    }
    std::printf("lamp mounts: %d cars, %d failed\n",total,failed);
    return total && !failed ? 0 : 1;
}

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("%s\n", err.c_str()); return 1; }
    if (argc>2 && !std::strcmp(argv[2],"--lamps"))
        return checkLamps(*kit,argc>3 ? argv[3] : nullptr);
    bool vis = false; int only = -1;
    if (argc > 2 && std::strstr(argv[2], ".vveh")) {
        for (int i = 2; i < argc; ++i) {
            Spec s; std::string e; if (!loadSpecFile(argv[i], s, &e)) { std::printf("%s: %s\n", argv[i], e.c_str()); return 1; }
            Count c = measure(*kit, s, true, true);
            std::printf("%s: visible body-body %zu, wheel-body %zu, rim-caliper %zu\n", argv[i], c.vis, c.wbVis, c.rimCal);
            std::vector<std::pair<size_t, std::string>> v; for (auto& q : c.visPairs) v.push_back({q.second, q.first});
            std::sort(v.rbegin(), v.rend()); for (auto& q : v) std::printf("   %5zu %s\n", q.first, q.second.c_str());
        }
        return 0;
    }
    for (int i = 2; i < argc; ++i) { if (!std::strcmp(argv[i], "--visible")) vis = true; else only = std::atoi(argv[i]); }
    for (int b = 0; b < kitBodyCount(*kit); ++b) {
        if (only >= 0 && b != only) continue;
        Spec f = factorySpec(*kit, b);
        Count base = measure(*kit, f, vis);
        if (getenv("ISECT_VIS_TOP")) {
            std::vector<std::pair<size_t, std::string>> v;
            for (auto& kv : base.visPairs) v.push_back({kv.second, kv.first});
            std::sort(v.rbegin(), v.rend());
            for (size_t i = 0; i < v.size() && i < 20; ++i) std::printf("      visible %5zu %s\n", v[i].first, v[i].second.c_str());
            return 0;
        }
        Spec hi = f, lo = f;
        for (int p : {P_FRONT_OH, P_REAR_OH, P_WHEELBASE, P_WIDTH, P_ROOF, P_RIDE, P_WHEEL_SIZE, P_TRACK}) {
            if (getenv("ISECT_PARAM") && atoi(getenv("ISECT_PARAM")) != p) continue;
            hi.q[p] = 255; lo.q[p] = 0;
        }
        Count H = measure(*kit, hi, vis), Lo = measure(*kit, lo, vis);
        // pairs that the bend created (not present in the factory car), same triangle ids
        // object pairs (part/material) that touch after the bend but did not touch in the factory car
        std::set<std::string> fs;
        auto key = [](const Count& c, const isect::Result::Hit& h) {
            std::string a = c.s.names[h.a], b = c.s.names[h.b];
            if (a > b) std::swap(a, b);
            return a + " x " + b;
        };
        for (auto& h : base.r.hits) fs.insert(key(base, h));
        size_t newVisible = 0;
        auto fresh = [&](const Count& c, size_t& nBody, size_t& nWheel) {
            nBody = nWheel = 0;
            std::set<std::string> seen;
            for (size_t hi2 = 0; hi2 < c.r.hits.size(); ++hi2) {
                auto& h = c.r.hits[hi2];
                std::string k = key(c, h);
                if (!fs.count(k) && hi2 < c.visFlags.size() && c.visFlags[hi2]) newVisible++;
                if (fs.count(k) || seen.count(k)) continue;
                seen.insert(k);
                bool wa = c.s.names[h.a][3] == ':', wb2 = c.s.names[h.b][3] == ':';
                if (wa || wb2) nWheel++; else nBody++;
                if (getenv("ISECT_DETAIL")) std::printf("      new object pair: %s\n", k.c_str());
            }
        };
        size_t hb, hw, lb, lw; fresh(H, hb, hw); fresh(Lo, lb, lw);

        auto pr = [](const char* t, const Count& c) { std::printf("  %s body-body %6zu  wheel-body %4zu  (visible from outside: body-body %zu, wheel-body %zu)", t, c.body, c.wb, c.vis, c.wbVis); };
        std::printf("%-8s", kitBodyName(*kit, b)); pr("factory", base); std::printf("\n        "); pr("max    ", H); std::printf("\n        "); pr("min    ", Lo);
        std::printf("\n         new touching part pairs vs factory: max body %zu wheel %zu | min body %zu wheel %zu | their hits visible from outside: %zu\n", hb, hw, lb, lw, newVisible);
        // every rim on this body (wheel pairs only)
        std::string line;
        for (int w = 0; w < kitWheelCount(*kit); ++w) {
            Spec ws = f; ws.seti(P_WHEEL, w);
            Count c = measure(*kit, ws, false);
            char buf[64]; std::snprintf(buf, sizeof(buf), " %s:%zu/%zu", kitWheelName(*kit, w), c.wb, c.rimCal);
            line += buf;
        }
        std::printf("         rim swap, wheel-body / rim-caliper pairs:%s\n", line.c_str());
        std::fflush(stdout);
    }
}
