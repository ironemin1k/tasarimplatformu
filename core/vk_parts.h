// vk_parts.h - the workshop every hand drawn car shares: the car being built (Shop), its materials, and the makers of single
// parts: light guides, wheel strokes, tyres, brakes, dials, knobs, hoses, bolts, strips.
#pragma once
#include "vk_net.h"
#include "vk_script.h"

namespace vg::shop {
using namespace net;

struct Shop {
    const Spec* spec = nullptr; GenOptions opt; int lod = 0; Density den;
    VehicleMesh out;
    std::map<std::string, int> mats;
    int mat(const char* name) const { auto f = mats.find(name); return f == mats.end() ? 0 : f->second; }
    Part& part(const std::string& name, int kind = PK_STATIC);
    int seg(int full, int low = 6) const { static const double f[4] = {1, .62, .38, .24}; return std::max(low, int(std::lround(full * f[lod]))); }      // steps round a part
};
void materials(Shop& c);
void put(Part& p, Msh m, double crease = 36, bool mirror = false, float region = 0);      // solid parts; the mesh carries material numbers
void both(Shop& c, const std::string& name, const Msh& m, double crease = 36, int kind = PK_STATIC, float region = RG_SIDES);
void merged(Shop& c, const std::string& name, const Msh& m, double crease = 36, int kind = PK_STATIC, float region = RG_SIDES);
void both(Shop& c, const std::string& name, const Skin& s, int mat, int kind = PK_STATIC, float region = RG_SIDES);      // left and right as parts name_L, name_R
void merged(Shop& c, const std::string& name, const Skin& s, int mat, int kind = PK_STATIC, float region = RG_SIDES);    // both sides in one part
void backs(Part& p, int src, int col, const double* box, float down);      // the back of a sheet: a turned copy just below, in its own colour, inside a box

// turned part whose open profile runs from the outside up to the middle: shows its face, whichever way the chart is handed
inline void turned(Msh& m, const Chart& c, const std::vector<P2>& pr, int n, const std::vector<int>& mats, bool closedBody = true) { const size_t f0 = m.F.size(); lathe(m, c, pr, n, mats, closedBody); if (!closedBody && dot(cross(c(1e-3, 0, 0) - c(0, 0, 0), c(0, 1e-3, 0) - c(0, 0, 0)), c(0, 0, 1e-3) - c(0, 0, 0)) > 0) m.flip(f0); }
// thread whose faces look outwards
inline void sewn(Msh& m, const std::vector<V>& at, V up, double pitch, double r, int mat, bool closed = false) { const size_t f0 = m.F.size(); stitches(m, at, up, pitch, r, mat, closed); m.flip(f0); }

// a line in space by its length, 0 .. 1
struct Run { std::vector<V> p; std::vector<double> s; explicit Run(std::vector<V> q) : p(std::move(q)) { s.push_back(0); for (size_t i = 1; i < p.size(); ++i) s.push_back(s.back() + len(p[i] - p[i - 1])); }
    double L() const { return s.back(); }
    V at(double t) const { t = clamp01(t) * s.back(); size_t i = size_t(std::upper_bound(s.begin(), s.end(), t) - s.begin()); i = std::min(std::max<size_t>(1, i), s.size() - 1); const double w = (t - s[i - 1]) / std::max(1e-12, s[i] - s[i - 1]); return p[i - 1] * (1 - w) + p[i] * w; } };
struct Size { double R, w, rim; bool rear; };
inline V pt(double r, double a, double x) { return {x, r * std::cos(a), r * std::sin(a)}; }
inline const Chart AXLE = [](double a, double b, double z) { return V{-z, a, b}; };      // turned parts: third axis points out of the car
// A forged stroke from station 0 to 1. Its section has a ridge along the front, off the middle, so its two flats never catch the same light.
struct Stroke { std::function<double(double)> r, ang, half, front, deep, ridge, turn; double bevel = .0016; };
// a strip that follows a line: section points (outwards, up) from it; the third number is the material
struct Sec { double out, up; int mat; };
// Rubber hose on two spigots: the ends swell over a bead, each held by a band with its screw
struct Hose { int rubber, band, spigot; };
struct Ink { int soft, tan, ink, carpet, suede, plastic, gloss, metal, wood, thread, rubber, web, bronze, white, accent, red, carbon, mirror, gap; double print = 0; }; // print: a dial's figures lie this far above its face, as printed ones do (0: they stand a millimetre off it)
// brake disc and caliper: R outer radius, ring height of the friction ring, x how far the outer face lies inside the wheel's middle, at and half: where the caliper sits (angle) and half its length
struct Brake { double R = .205, ring = .074, x = 0, at = -1.38, half = .56; int pistons = 3; bool ceramic = false; };

void bar(Msh& m, const std::vector<V>& at, const std::vector<V>& up, const std::function<double(double)>& w, double h0, int top, int side, int arc, double flat = 1);      // bar with a rounded top: its foot stands in the tray, `up` is the way to the glass
void strip(Msh& m, const std::vector<V>& at, const std::vector<V>& out, const std::function<std::vector<Sec>(double)>& sec, bool caps);
Skin sink(const Skin& s, const std::function<double(V)>& depth);
void pen(Msh& m, const std::vector<V>& p, const std::vector<V>& n, const std::function<double(double)>& w, double h, int mat);      // a stroke lying on a surface: thin, broad, thin
void loft(Msh& m, const std::vector<std::vector<V>>& rows, const std::vector<int>& mats, bool closed);
Chart facing(V o, V n);      // third axis along n
void bolt(Msh& m, const Chart& ch, double r, int mat);
void hoseOn(Msh& m, const Hose& h, const std::vector<V>& at, double r, int n, int steps, bool bands);
void stroke(Msh& m, const Stroke& s, int n, int face, int side);
Msh tyre(Shop& c, const Size& z);
Msh crossply(Shop& c, const Size& z);      // a tall round tyre of the thirties: zigzag ribs over a round crown, bars that reach down the shoulder
Msh letters(Shop& c, const Part& tyre, const Size& z);      // maker's name in raised letters
Msh disc(Shop& c, const Brake& z);
Msh caliper(Shop& c, const Brake& z);
// what: what the needle shows ("Speed_260", "Rev_8000", "Fuel", "Heat_40_120"...): it becomes a part of its own at the start of the scale; empty: a still needle at `needle`
void dial(Shop& c, Msh& m, const Ink& k, const Chart& ch, double r, double from, double to, int big, int small, const std::function<std::string(int)>& word, double needle, const char* name, int redFrom, const std::string& what = "");
void moving(Shop& c, const std::string& name, int kind, const Msh& m, double crease, V pivot, V axis, double open, float region = RG_INTERIOR);      // a part that moves on its own (vk_motion): it turns about axis through pivot, by `open` at most
void knob(Shop& c, Msh& m, const Chart& ch, double r, double h, int side, int top);
}  // namespace vg::shop
