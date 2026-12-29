// vk_under.h - inside the module: the things a car hides under its skin, one maker for each: foam absorber, bumper beams with their crush cans,
// the moulded front carrier, condenser and radiator, horns, washer bottle, looms with their plugs, latch, silencer, welds, bolts, labels.
// vk_inner.cpp puts them where the car at hand has room for them; vk_wreck.cpp moves them when it is crushed.
#pragma once
#include "vk_parts.h"
#include <deque>

namespace vg::under {
using namespace shop;

// How a thing gives way. SHEET: with the body, like any panel. SOLID: too stiff to bend, it is carried along as one. ROD: a beam, pipe or loom: its
// section keeps its shape, its line breaks into straight lengths with sharp bends between them.
enum Hold : int { SHEET, SOLID, ROD };
struct Stuff {      // material numbers
    int mill, coat, body, raw, dark, tank, water, cast, foam, fin, felt, rust, foil, zinc, rubber, sleeve, tape, label, ink, mark, seal, hot, spring, brass, wire[4], plug[4];
};
struct Comp { Msh m; double crease = 36; int hold = SHEET; std::vector<V> line; double soft = .02, frail = 0; bool snaps = false, pack = false; };      // soft: how far a ROD's line may stray from its straight lengths (m); frail: 0 .. 1, how easily it breaks away; snaps: breaks where metal would bend; pack: keeps its distance to the face of the coolers
struct Rack {
    int lod = 0; Stuff k{}; std::deque<Comp> c; uint32_t luck = 1; bool packing = false; double packZ = 0;
    Msh& sheet(double crease = 36, double frail = 0) { c.push_back({}); c.back().pack = packing; c.back().crease = crease; c.back().frail = frail; return c.back().m; }
    Msh& solid(double crease = 36, double frail = 0) { Msh& m = sheet(crease, frail); c.back().hold = SOLID; return m; }
    Msh& rod(std::vector<V> line, double soft = .02, double crease = 36, double frail = 0, bool snaps = false) { Msh& m = sheet(crease, frail); c.back().hold = ROD; c.back().snaps = snaps; c.back().line = std::move(line); c.back().soft = soft; return m; }
    int seg(int full, int low = 3) const { static const double f[4] = {1, .6, .34, .2}; return std::max(low, int(std::lround(full * f[std::min(lod, 3)]))); }
    double dice(uint32_t n) const;      // 0 .. 1, always the same for the same car and number
};
std::vector<V> evenly(const std::vector<V>& at, double step);      // the same line with points about `step` apart

void block(Msh& m, const Chart& c, V half, double r, int mat, int seg = 1);                         // a rounded block about the chart's origin
void slab(Msh& m, V a, V b, V deep, double t, int mat);                                             // a thin wall from a to b, reaching `deep`, t thick
void spots(Msh& m, const std::vector<V>& line, V face, double pitch, double r, int mat, int n);     // spot welds along a line
void bead(Msh& m, const std::vector<V>& line, double r, int mat, uint32_t seed, int n = 6);         // a weld seam, or a string of sealer
void flangeBolt(Msh& m, const Chart& c, double r, int mat, int mark, int n);                        // hexagon with its flange; mark: a dab of paint from whoever tightened it (-1: none)
void conduit(Rack& R, const std::vector<V>& at, double r, double soft = .006);                      // corrugated sleeve
void lead(Rack& R, const std::vector<V>& at, int wires, double r = .0011);                          // bare wires side by side
void plug(Rack& R, const Chart& c, V half, int colour, int wires);                                  // connector: third axis is where it plugs in
void sticker(Msh& m, const Chart& c, double w, double h, const Stuff& k, const std::vector<std::string>& lines, bool bars);

// The beam: centre line of its front face, thickness d, half height h. drawn: aluminium profile with three chambers, else pressed steel
void beam(Rack& R, const std::vector<V>& face, V out, double h, double d, bool drawn);
void foam(Rack& R, const std::vector<V>& face, V out, double h, double t, double d);                         // on a beam of thickness d
void can(Rack& R, V at, V out, double len, bool drawn);                                             // crush can from the beam back to the end of the rail, its plates and the rail behind
struct Lattice { double high = .046, deep = .040, wall = .0026, pitch = .048; };
void lattice(Rack& R, const std::vector<V>& at, V out, V across, const Lattice& l, int mat, double frail = .25);      // moulded bar: a channel open towards `out`, stiffened by a zigzag of ribs
void cooler(Rack& R, V mid, V out, double w, double h, bool dryerLeft, bool fan);                           // condenser before the radiator, both with their tanks; mid: middle of the condenser's face, w and h: half size
void horn(Rack& R, const Chart& c, double r);
void bottle(Rack& R, V lo, V hi, V out, double fill);                                               // washer bottle in the box lo .. hi
void latch(Rack& R, const Chart& c);
void silencer(Rack& R, V mid, V out, double half, double w, double h, bool pipes);
void vent(Rack& R, const Chart& c, double w, double h);                                             // flaps that let the cabin's air out
}  // namespace vg::under
