// vk_levriero_int.h - what the files that build the Levriero share
#pragma once
#include "vk_levriero.h"
#include "vk_net.h"
#include "vk_script.h"

namespace vg::lev {
using namespace net;

struct Car {
    const Spec* spec = nullptr; GenOptions opt; int lod = 0; Density den;
    Draft D; Net T, K, C;                       // hull, bonnet, upper body
    std::vector<int> rowT;                      // rows of the hull's features: ic kret omuz yanak karin oyuk etek alt
    int rayRow = 0;                             // row of the upper body that is the roof bow
    VehicleMesh out;
    std::map<std::string, int> mats;
    int mat(const char* name) const { auto f = mats.find(name); return f == mats.end() ? 0 : f->second; }
    Part& part(const std::string& name, int kind = PK_STATIC);
    int seg(int full, int low = 6) const { static const double f[4] = {1, .62, .38, .24}; return std::max(low, int(std::lround(full * f[lod]))); }      // steps round a part
    // lines every maker needs, on the left half
    std::vector<V> hoodEdge;                    // rim of the bonnet: middle of the nose .. screen, in space
    P2v hoodUV; std::vector<V> baseLine; P2v baseC, baseT;      // where the upper body stands on the hull: in space, on both nets
    P2v lampOut, lampIn;                        // rim of the headlamp on the hull: outer and inner side, front tip first
    P2v vent, plate, handle, door; P2v mouth, archF, archR;                    // rim of the mouth, top middle first; wheel arches, front foot first (hull)
    Skin hood, bow;                                   // the painted bow, for its lining
    std::vector<V> tailLo, tailUp;              // slot of the tail lamp, middle of the car first: lip of the hull, edge of the deck
};
// turned part whose open profile runs from the outside up to the middle: shows its face, whichever way the chart is handed
inline void turned(Msh& m, const Chart& c, const std::vector<P2>& pr, int n, const std::vector<int>& mats, bool closedBody = true) { const size_t f0 = m.F.size(); lathe(m, c, pr, n, mats, closedBody); if (!closedBody && dot(cross(c(1e-3, 0, 0) - c(0, 0, 0), c(0, 1e-3, 0) - c(0, 0, 0)), c(0, 0, 1e-3) - c(0, 0, 0)) > 0) m.flip(f0); }
// thread whose faces look outwards
inline void sewn(Msh& m, const std::vector<V>& at, V up, double pitch, double r, int mat, bool closed = false) { const size_t f0 = m.F.size(); stitches(m, at, up, pitch, r, mat, closed); m.flip(f0); }
void materials(Car& c);
void body(Car& c);
void wheels(Car& c);
void trim(Car& c);
void lamps(Car& c);
void jewels(Car& c);
void cabin(Car& c);
void bay(Car& c);
void put(Part& p, Msh m, double crease = 36, bool mirror = false, float region = 0);      // solid parts; the mesh carries material numbers
void both(Car& c, const std::string& name, const Msh& m, double crease = 36, int kind = PK_STATIC, float region = RG_SIDES);
void merged(Car& c, const std::string& name, const Msh& m, double crease = 36, int kind = PK_STATIC, float region = RG_SIDES);
void both(Car& c, const std::string& name, const Skin& s, int mat, int kind = PK_STATIC, float region = RG_SIDES);      // left and right as parts name_L, name_R
void merged(Car& c, const std::string& name, const Skin& s, int mat, int kind = PK_STATIC, float region = RG_SIDES);    // both sides in one part
}  // namespace vg::lev
