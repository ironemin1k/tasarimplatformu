// poketest - which part shows through a bumper cover: everything that lies in front of the skin where only the skin should be
//   poketest <kit.vkit> <recipe.vveh>...
//   poketest <kit.vkit> --pick <recipe.vveh> w h yaw pitch dist tx ty tz fov  px py [px py ...]   what lies under a pixel of a picture (doors left out)
#include "../core/vehgen.h"
#include <cstdio>
#include <cmath>
#include <string>
#include <map>
#include <algorithm>
#include <array>
#include <vector>
using namespace vg;
static int pick(const Kit& kit, int c, char** v) {
    Spec s; if (c < 14 || !loadSpecFile(v[3], s)) return 1;
    GenOptions o; o.runtimeBody = true; o.lod = 0; auto m = assemble(kit, s, o);
    float a[9]; for (int i = 0; i < 9; ++i) a[i] = float(std::atof(v[4 + i]));
    const float w = a[0], h = a[1], yaw = a[2], pit = a[3], D = a[4], t = 1.f / std::tan(a[8] * 3.14159f / 360.f);
    const float e[3] = {a[5] + D * std::cos(pit) * std::sin(yaw), a[6] + D * std::sin(pit), a[7] + D * std::cos(pit) * std::cos(yaw)};
    const float f[3] = {(a[5] - e[0]) / D, (a[6] - e[1]) / D, (a[7] - e[2]) / D}; const float n = std::hypot(f[0], f[2]);
    const float sx[3] = {-f[2] / n, 0, f[0] / n}, u[3] = {sx[1] * f[2] - sx[2] * f[1], sx[2] * f[0] - sx[0] * f[2], sx[0] * f[1] - sx[1] * f[0]};
    for (int q = 13; q + 1 < c; q += 2) {
        const float vx = (float(std::atof(v[q])) / w * 2 - 1) * (w / h) / t, vy = (1 - float(std::atof(v[q + 1])) / h * 2) / t; float d[3]; for (int i = 0; i < 3; ++i) d[i] = sx[i] * vx + u[i] * vy + f[i];
        std::vector<std::pair<float, std::string>> hit;
        for (auto& p : m.parts) { if (p.name.find("Door") == 0) continue;
            for (auto& sm : p.submeshes) for (uint32_t i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; i += 3) {
                const float *A = p.verts[p.indices[i]].pos, *B = p.verts[p.indices[i + 1]].pos, *C = p.verts[p.indices[i + 2]].pos; float g[3], k[3], r[3], P[3], Q[3];
                for (int j = 0; j < 3; ++j) { g[j] = B[j] - A[j]; k[j] = C[j] - A[j]; r[j] = e[j] - A[j]; }
                P[0] = d[1] * k[2] - d[2] * k[1]; P[1] = d[2] * k[0] - d[0] * k[2]; P[2] = d[0] * k[1] - d[1] * k[0]; const float det = g[0] * P[0] + g[1] * P[1] + g[2] * P[2]; if (std::fabs(det) < 1e-14f) continue;
                const float U = (r[0] * P[0] + r[1] * P[1] + r[2] * P[2]) / det; if (U < 0 || U > 1) continue;
                Q[0] = r[1] * g[2] - r[2] * g[1]; Q[1] = r[2] * g[0] - r[0] * g[2]; Q[2] = r[0] * g[1] - r[1] * g[0]; const float V = (d[0] * Q[0] + d[1] * Q[1] + d[2] * Q[2]) / det, T = (k[0] * Q[0] + k[1] * Q[1] + k[2] * Q[2]) / det;
                if (V < 0 || U + V > 1 || T < 0) continue; char b[240]; std::snprintf(b, sizeof b, "%s/%s  at %.3f %.3f %.3f", p.name.c_str(), m.materials[size_t(sm.material)].name.c_str(), e[0] + T * d[0], e[1] + T * d[1], e[2] + T * d[2]); hit.push_back({T, b}); } }
        std::sort(hit.begin(), hit.end()); std::printf("-- %s %s\n", v[q], v[q + 1]); for (size_t i = 0; i < hit.size() && i < 4; ++i) std::printf("  %.3f %s\n", hit[i].first, hit[i].second.c_str());
    }
    return 0;
}
int main(int c,char**v){ auto kit=loadKitFile(v[1]); if (kit && c > 2 && std::string(v[2]) == "--pick") return pick(*kit, c, v);
 for(int f=2;f<c;++f){ Spec s; if(!loadSpecFile(v[f],s)) {printf("? %s\n",v[f]);continue;} GenOptions o; o.runtimeBody=true; o.lod=0; auto m=assemble(*kit,s,o);
  std::string base=v[f]; base=base.substr(base.find_last_of('/')+1); 
  for(int end=0;end<2;++end){ const Part*cov=nullptr; for(auto&p:m.parts) if(p.name==(end?"Bumper_Cover_R":"Bumper_Cover_F")) cov=&p; if(!cov) continue; float sg=end?-1.f:1.f;
   const int N=420; const float x0=-1.05f,y0=0.05f,h=2.1f/N; std::vector<float> H(N*N,-1e9f); 
   auto rast=[&](const Part&p,std::vector<float>&G,std::vector<int>*M){ for(auto&sm:p.submeshes) for(uint32_t i=sm.firstIndex;i<sm.firstIndex+sm.indexCount;i+=3){ const float*a=p.verts[p.indices[i]].pos,*b=p.verts[p.indices[i+1]].pos,*d=p.verts[p.indices[i+2]].pos; float A=(b[0]-a[0])*(d[1]-a[1])-(b[1]-a[1])*(d[0]-a[0]); if(std::fabs(A)<1e-12f)continue; int i0=std::max(0,(int)std::ceil((std::min({a[0],b[0],d[0]})-x0)/h)),i1=std::min(N-1,(int)std::floor((std::max({a[0],b[0],d[0]})-x0)/h)),j0=std::max(0,(int)std::ceil((std::min({a[1],b[1],d[1]})-y0)/h)),j1=std::min(N-1,(int)std::floor((std::max({a[1],b[1],d[1]})-y0)/h)); for(int j=j0;j<=j1;++j)for(int k=i0;k<=i1;++k){ float X=x0+k*h,Y=y0+j*h; float w0=((b[0]-X)*(d[1]-Y)-(b[1]-Y)*(d[0]-X))/A,w1=((d[0]-X)*(a[1]-Y)-(d[1]-Y)*(a[0]-X))/A,w2=1-w0-w1; if(w0<0||w1<0||w2<0)continue; float z=sg*(w0*a[2]+w1*b[2]+w2*d[2]); float&g=G[j*N+k]; if(z>g){g=z;if(M)(*M)[j*N+k]=sm.material;} } } };
   rast(*cov,H,nullptr);
   for(auto&p:m.parts){ if(&p==cov||p.name.find("Bumper")!=std::string::npos||p.name.find("Fascia")!=std::string::npos) continue; std::vector<float> G(N*N,-1e9f); std::vector<int> M(N*N,-1); rast(p,G,&M); std::map<int,int> n; std::map<int,std::array<float,3>> w; for(int q=0;q<N*N;++q) if(H[q]>-1e8f&&G[q]>H[q]+0.0008f&&G[q]<H[q]+0.03f&&G[q]>1.2f){ n[M[q]]++; w[M[q]]={x0+(q%N)*h,y0+(q/N)*h,G[q]-H[q]}; }
     for(auto&k:n) printf("%s %s %s/%s n=%d at %.2f %.2f by %.4f\n",base.c_str(),end?"arka":"on",p.name.c_str(),m.materials[k.first].name.c_str(),k.second,w[k.first][0],w[k.first][1],w[k.first][2]); } } } }
