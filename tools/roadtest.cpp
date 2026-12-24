// Compare the editor's original "randomize" stream with the production generator.
// Usage: roadtest valtorre.vkit count output.csv [replay|new] [lod] [firstSeed] [recipe directory]
// Compile with VG_BASELINE against the original core to use the old mode.
#include "../core/vehgen.h"
#include "../core/vk_taillamp.h"
#include "../core/vk_lamp.h"
#include "dent.h"
#include <chrono>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <set>
#include <array>

using namespace vg;
#include "legacy_random.inc"

#ifndef VG_BASELINE
static int checkRecipes(const Kit& kit) {
    int failures = 0;
    auto unsafePackage = [](const Spec& s, int design) {
        return s.geti(P_GRILLE)==24 ||
               (design==7 && s.geti(P_TAILLAMP)==2) ||
               (design==17 && s.geti(P_GRILLE)==20) ||
               (design==18 && s.geti(P_BUMPER_F)==13) ||
               ((design==5 || design==16) && s.geti(P_GRILLE)==21 && s.geti(P_BUMPER_F)==5) ||
               ((design==6 || design==24 || design==25) && s.geti(P_SIDE_FORM)==2);
    };
    for (int i = 0; i < designCount(); ++i) {
        const Spec ref = designSpec(kit,i);
        if (unsafePackage(ref,i)) ++failures;
        std::set<std::array<int,5>> fronts;
        std::set<int> wheels, mirrors;
        for (unsigned seed = 0; seed < 256; ++seed) {
            Spec s = randomSpec(kit,seed,i);
            if (unsafePackage(s,i)) ++failures;
            if (i == 24) {
                const auto suv = randomSpec(kit,seed,25);
                if (s.get(P_WHEELBASE) >= suv.get(P_WHEELBASE) || s.get(P_ROOF) >= suv.get(P_ROOF) ||
                    s.geti(P_CABIN) == suv.geti(P_CABIN)) ++failures;
            }
            const int st = s.geti(P_STYLE), mi = s.geti(P_MIRROR), sp = s.geti(P_SPOILER);
            const bool gate = st==5 || st==6 || st==7 || st==9 || st==10;
            const bool commercial = st==10 || st==11;
            if (st != ref.geti(P_STYLE) || s.geti(P_BODY) != ref.geti(P_BODY) ||
                (mi==5 && !commercial) || (mi==4 && st!=6 && st!=7 && !commercial) ||
                (sp==4 && !gate) || (sp>0 && sp!=4 && gate) ||
                ((st==7 || commercial) && s.geti(P_HOOD_MOD)) ||
                s.geti(P_WHEEL)>=kitWheelCount(kit) || saveSpec(s)!=saveSpec(randomSpec(kit,seed,i))) ++failures;
            for (int slot=0; slot<MS_COUNT; ++slot) {
                int n=kitModCount(kit,slot), id=s.geti(modSlotParam(slot));
                const bool genTail=slot==MS_TAILLAMP && id>=tailLampGenFirst() && id<tailLampGenFirst()+tailLampGenStyles()*tailLampGenPerStyle();
                if (id<0 || (id>=n && !genTail && !(slot==MS_HEADLAMP && id==n && !s.lamp.empty()))) ++failures;
            }
            fronts.insert({s.geti(P_HEADLAMP),s.geti(P_GRILLE),s.geti(P_BUMPER_F),s.geti(P_BUMPER_R),s.geti(P_TAILLAMP)});
            wheels.insert(s.geti(P_WHEEL)); mirrors.insert(mi);
        }
        if (fronts.size()<3 || wheels.size()<2) ++failures;
        std::printf("%2d %-30s  packages %zu  wheels %zu  mirrors %zu\n",i,designName(i),fronts.size(),wheels.size(),mirrors.size());
    }
    std::printf("%d recipes, %d failures\n",designCount()*256,failures);
    return failures ? 2 : 0;
}
#endif

static bool collapsed(const float* a, const float* b, const float* c) {
    double u[3], v[3], area2 = 0;
    for (int k=0; k<3; ++k) { u[k]=double(b[k])-a[k]; v[k]=double(c[k])-a[k]; }
    for (int k=0; k<3; ++k) {
        int j=(k+1)%3;
        double d=u[k]*v[j]-u[j]*v[k];
        area2 += d*d;
    }
    return area2 == 0;
}

int main(int argc, char** argv) {
    if (argc<3) return 1;
    std::string error;
    auto kit=loadKitFile(argv[1], &error);
    if (!kit) { std::fprintf(stderr,"%s\n",error.c_str()); return 1; }
#ifndef VG_BASELINE
    if (std::string(argv[2])=="--recipes") return checkRecipes(*kit);
#endif
    if (argc<4) return 1;
    int count=std::atoi(argv[2]), lod=argc>5 ? std::atoi(argv[5]) : 2;
    std::string mode=argc>4 ? argv[4] : "new";
    unsigned next=argc>6 ? unsigned(std::strtoul(argv[6],nullptr,10)) : 1234;
    if (count<1 || lod<0 || lod>3 || (mode!="new" && mode!="old" && mode!="replay")) return 1;
#ifdef VG_BASELINE
    if (mode!="old") return 1;
#else
    if (mode=="old") return 1;
#endif
    FILE* log=std::fopen(argv[3],"w");
    if (!log) return 1;
    std::fprintf(log,"seed,body,style,head,tail,mirror,spoiler,wheel,severity,rule,observed\n");
    int issues[3]={}, affected=0;
    std::vector<double> ms;
    for(int i=0; i<count; ++i) {
        const unsigned seed=next;
        Spec s=legacyRandom(*kit,next);
#ifndef VG_BASELINE
        if(mode=="new") {
            s=randomSpec(*kit,seed);
            if(saveSpec(s)!=saveSpec(randomSpec(*kit,seed))) return 3;
        }
#endif
        if (argc>7 && !saveSpecFile(s,(std::string(argv[7])+"/"+std::to_string(seed)+".vveh").c_str())) return 1;
        bool bad=false;
        auto issue=[&](int level,const char* rule,int actual) {
            bad=true; ++issues[level];
            std::fprintf(log,"%u,%d,%d,%d,%d,%d,%d,%d,%s,%s,%d\n",seed,s.geti(P_BODY),s.geti(P_STYLE),s.geti(P_HEADLAMP),
                s.geti(P_TAILLAMP),s.geti(P_MIRROR),s.geti(P_SPOILER),s.geti(P_WHEEL),level==0?"major":level==1?"medium":"minor",rule,actual);
        };
        auto bytes=saveSpec(s); Spec decoded;
        if(!loadSpec(bytes.data(),bytes.size(),decoded,&error) || bytes!=saveSpec(decoded)) issue(0,"recipe_roundtrip",0);
        GenOptions o; o.runtimeBody=true; o.lod=lod; error.clear(); o.lampError=&error;
        auto t=std::chrono::steady_clock::now();
        auto m=assemble(*kit,s,o);
        ms.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count());
        if(!error.empty()) issue(0,"mount_error",1);
        int head=0, frontTurn=0, brake=0, turn=0, tail=0, reverse=0, flat=0, invalid=0;
        for(auto& p:m.parts) {
            const bool rear=p.name.rfind("Taillamp",0)==0, front=p.name.rfind("Lamp_",0)==0 || p.name.rfind("Headlamp",0)==0;
            const int side=p.name.empty()?0:p.name.back()=='L'?1:p.name.back()=='R'?2:0;
            for(auto& v:p.verts) for(int k=0;k<3;++k) if (!std::isfinite(v.pos[k]) || !std::isfinite(v.nrm[k])) ++invalid;
            for(auto& sm:p.submeshes) {
                if(size_t(sm.material)>=m.materials.size() || size_t(sm.firstIndex)+sm.indexCount>p.indices.size() || sm.indexCount%3) { ++invalid; continue; }
                auto& mat=m.materials[sm.material];
                int valid=0;
                for(unsigned j=sm.firstIndex;j<sm.firstIndex+sm.indexCount;j+=3) {
                    unsigned a=p.indices[j], b=p.indices[j+1], c=p.indices[j+2];
                    if(std::max({a,b,c})>=p.verts.size()) { ++invalid; continue; }
                    if(collapsed(p.verts[a].pos,p.verts[b].pos,p.verts[c].pos)) {
                        ++flat;
                    } else ++valid;
                }
                if(!valid) continue;
                if(front && (mat.flags&MF_LIGHT_HEAD)) head|=side;
                if(front && (mat.flags&MF_LIGHT_INDICATOR)) frontTurn|=side;
                if(!rear) continue;
                if(mat.flags&MF_LIGHT_BRAKE) brake|=side;
                if(mat.flags&MF_LIGHT_TAIL) tail|=side;
                if(mat.flags&MF_LIGHT_INDICATOR) turn|=side;
                if(mat.flags&MF_LIGHT_REVERSE) reverse|=side;
            }
        }
        if (m.parts.empty() || invalid) issue(0,"invalid_mesh",invalid);
        else if(int n=countDents(m,true)) issue(1,"dent_edges",n);
        if(head!=3) issue(0,"head_mask",head);
        if(brake!=3) issue(0,"brake_mask",brake);
        if(tail!=3) issue(1,"tail_mask",tail);
        if(turn!=3) issue(1,"rear_turn_mask",turn);
        if(!reverse) issue(1,"reverse_mask",reverse);
        if(flat) issue(2,"zero_area_triangles",flat);
        if(mode=="new") {
            if(frontTurn!=3) issue(1,"front_turn_mask",frontTurn);
            const int st=s.geti(P_STYLE), mi=s.geti(P_MIRROR), sp=s.geti(P_SPOILER);
            const bool gate=st==5 || st==6 || st==7 || st==9 || st==10;
            if((mi==5 && st!=10 && st!=11) || (mi==4 && !gate && st!=11)) issue(1,"mirror_class",mi);
            if((sp==4 && !gate) || (sp>0 && sp!=4 && gate)) issue(1,"spoiler_class",sp);
            if((st==7 || st==10 || st==11) && s.geti(P_HOOD_MOD)) issue(1,"hood_class",st);
        }
        if(bad) ++affected;
        if(i%25==0) { std::fflush(log); std::printf("%d cars, %.1f ms last, %d/%d/%d\n",i+1,ms.back(),issues[0],issues[1],issues[2]); std::fflush(stdout); }
    }
    std::fclose(log); std::sort(ms.begin(),ms.end());
    std::printf("%s LOD%d: cars=%d affected=%d major=%d medium=%d minor=%d build_ms p50=%.2f p95=%.2f p99=%.2f max=%.2f\n",
        mode.c_str(),lod,count,affected,issues[0],issues[1],issues[2],ms[ms.size()/2],ms[ms.size()*95/100],ms[ms.size()*99/100],ms.back());
    return affected ? 2 : 0;
}
