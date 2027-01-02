// vk_net.h - hand drawn surfaces: control nets instead of a shared formula.
//
// A car designer draws a body as a few long curves (shoulder, belly line, sill ...) and says how tight the skin turns over
// each of them. A Net holds exactly that: stations round the car, on every station the same named features, and between two
// features how much the skin is crowned. From the features a cubic B-spline surface is made. Its curvature is continuous
// everywhere, it cannot swing further than its control points, and its normals come from the surface itself, so a light runs
// over it without a kink at any level of detail.
//
// Panels are cut out of a net along lines drawn in the side, front or top view, get a rolled edge and a flange, and leave a
// true gap to their neighbour.
#pragma once
#include "vk_cabin_mesh.h"
#include "vehgen.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace vg::net {
using namespace gen::cab;
using P2v = std::vector<P2>;

enum End { FREE, MIRROR };                       // MIRROR: the net goes on as its own mirror image over the middle of the car

// What is pressed into a surface after it has been drawn: the height over the skin on a fine grid of its own, as a cubic B-spline (see vk_relief.cpp)
struct Relief {
    double u0 = 0, v0 = 0, u1 = 0, v1 = 0; int nu = 0, nv = 0; std::vector<float> h;      // the field of the net it covers; nu * nv heights, row major by u
    bool edge[4] = {false, false, false, false};                            // u0, u1, v0, v1: that side is a border of the net, the height runs on level over it
    double at(double u, double v, double* du, double* dv) const;            // height along the normal (m) and its slopes
    bool holds(double u, double v) const { return (u > u0 || (edge[0] && u >= u0)) && (u < u1 || (edge[1] && u <= u1)) && (v > v0 || (edge[2] && v >= v0)) && (v < v1 || (edge[3] && v <= v1)); }
};

struct Net {
    int nu = 0, nv = 0;                          // stations, rows
    End u0 = FREE, u1 = FREE, v0 = FREE, v1 = FREE;
    std::vector<V> P;                            // nu * nv, row major by station
    std::vector<std::shared_ptr<const Relief>> relief;      // pressings; at() and normal() already hold them
    V c(int i, int j) const;                     // control point, goes on past the ends
    V at(double u, double v, V* du = nullptr, V* dv = nullptr) const;      // u in [0, nu - 1], v in [0, nv - 1]
    V normal(double u, double v) const;          // unit; du x dv, turned by `flip`
    bool flip = false;
    bool care = false;                           // drawn page: edges stay inside thin lips, offsets are walked over creases, lines are looked for on the right side of a lip
    double lenU(double v) const; double lenV(double u) const;
    // the point where the surface meets a given (a, b) of a view: 0 side (z, y), 1 front (x, y), 2 top (x, z)
    bool find(int view, P2 want, double& u, double& v) const;
    double nearest(V p, double& u, double& v) const;                       // moves (u, v) to the foot of p; returns the distance
    P2v drape(const std::vector<V>& line) const;                            // a line in space laid onto the surface
    P2v trace(const P2v& line, V from) const;                               // a line drawn as seen from the side, front, back or top (unit direction towards the viewer)
    P2v project(int view, const P2v& line, P2 guess) const;                // the line drawn in a view, as (u, v)
};

// ---- features -> net
struct Feature { std::string name; double r = 0; };                        // r: half width of the turn over this line (0: soft)
struct Sheet {                                   // what a drawing says
    std::vector<Feature> f;
    std::vector<std::string> st;                 // names of the stations
    std::vector<std::vector<V>> at;              // [station][feature]
    std::vector<std::vector<double>> crown;      // [station][feature k]: how far the middle between k and k + 1 stands out (m)
    std::vector<std::vector<double>> r;          // [station][feature]: half width of the turn at this station
    std::vector<double> close;                   // [station]: how much closer the net's own stations stand here (tight corners)
    End u0 = FREE, u1 = FREE, v0 = FREE, v1 = FREE;
    int dense = 72; double fair = 0;
    double taut = 0;                             // 0: rows bend freely through the stations; 1: like a stretched band, never past a drawn point
};
Net weave(const Sheet& s, std::vector<int>* rowOf = nullptr);
// ---- pressings (vk_relief.cpp). Lines lie on the net as it was drawn; the returned height is added with n.relief.push_back
struct Brink { P2v uv; double w0 = .01, w1 = .01; std::vector<double> w; };  // one side of a pressed field and how wide its wall is at both ends (m), or at every one of its points
std::shared_ptr<const Relief> pressField(const Net& n, const std::vector<Brink>& side, double deep, double sharp, bool crisp, double res);
struct Fold { double deep, left, right; };                                  // at a place of a pressed line: how deep, and how far it fades out on both sides (m)
std::shared_ptr<const Relief> pressLine(const Net& n, const P2v& line, const std::vector<Fold>& f, double sharp, bool crisp, double res);
void split(Net& n);                                                        // the same surface with twice as many stations and rows
// Bends `n` onto `to` along a line: flush and tangent on the line, untouched `reach` metres away from it
void weld(Net& n, const Net& to, const std::vector<V>& line, double reach, double flat = 0);
// The gentle kind: only the height along the line is taken over, and it fades out over `reach`; the skin keeps its own run of light
void settle(Net& n, const Net& to, const std::vector<V>& line, double reach);
//             // rowOf[k]: the row of the net that is feature k

// ---- the text a car is drawn in (tools/yuzeyler/*.txt)
//   ag <name> [u0=ayna] [u1=ayna] [v0=ayna] [v1=ayna] [yogun=72] [duz=0.5] [gergin=0]   a surface; ayna: mirrored over the middle of the car
//                      gergin=1: rows run straight from station to station and turn only at them (boxy cars drawn with a ruler)
//   hat <feature> <r> | <feature> <r> | ...                                     its features, with the half width of the turn (m)
//   ist <name> x|z|p <at> [*close] : a b [~crown] [^r] | ...                             a station: x: points (y z), z: points (x y), p: (x y z)
//   cizgi <name> [ayna0] [ayna1] : a b [c] | a b [c] | ...                      a curve through points, in a view or in space
//   sayi <name> <value> ...                                                     numbers the car's builder asks for
//   <any other word> [name] [key=value] [key=a/b/c] [word] ... [: a b c | a b c ...]   an item for the car's builder (vk_hand.h)
struct Item {
    std::string kind, name; int line = 0; std::map<std::string, std::string> key; std::vector<std::vector<double>> pt;
    bool has(const std::string& k) const { return key.count(k) > 0; }
    std::string str(const std::string& k, const std::string& def = "") const { auto f = key.find(k); return f == key.end() ? def : f->second; }
    std::vector<double> list(const std::string& k) const;
    double num(const std::string& k, double def, int i = 0) const { const auto l = list(k); return i < int(l.size()) ? l[size_t(i)] : def; }
};
struct Draft {
    std::vector<Item> item;
    std::map<std::string, Sheet> sheet; std::map<std::string, std::vector<V>> line; std::map<std::string, std::pair<bool, bool>> ends; std::map<std::string, std::vector<double>> num;
    double n(const std::string& k, double def, int i = 0) const { auto f = num.find(k); return f == num.end() || i >= int(f->second.size()) ? def : f->second[size_t(i)]; }
    std::vector<V> curve(const std::string& name, int steps) const;            // smooth, evenly spaced
    P2v curve2(const std::string& name, int steps) const;
};
//   ekle <page> [ad=NAME] [olcek=x/y/z] [kay=x/y/z] [WORD=VALUE ...]            lines of a shared page (tools/yuzeyler/ortak/PAGE.txt): in them @ stands for NAME and @WORD for VALUE; its sheets are scaled and moved
bool readDraft(const std::string& text, Draft& d, std::string* err);
extern const char* (*sharedPage)(const std::string& name);                 // where shared pages come from; set by vk_hand

// smooth curve through keys (C2 cubic, chord length); mirrored ends
struct Line { std::vector<V> k; double taut = 0; std::vector<double> t, m[3], g[3]; void build(const std::vector<V>& keys, bool mirror0, bool mirror1); V at(double s) const; double end() const { return t.empty() ? 0 : t.back(); } };

// ---- meshes
struct Skin { std::vector<V> P, N; std::vector<std::array<int, 3>> F; };      // front side: normals point outwards
struct Density { double h = 0.016, turn = 0.10, hc = 0.010; };             // longest edge, largest turn of the normal, spacing on cut lines
Density densityOf(int lod);
struct Cut { P2v uv; bool hole = false; };                                  // closed lines in (u, v); the first is the outline
Skin skin(const Net& n, const std::vector<Cut>& cuts, const Density& d);
Skin patch(const Net& n, double u0, double u1, double v0, double v1, double hu, double hv);      // a rectangle of the net as a plain grid, cells no larger than hu x hv metres
P2v untangle(P2v closed);                                                 // cuts off the loops where a closed line runs over itself
P2v inset(const Net& n, const P2v& closed, double dist);                  // moves a closed line into its inside by dist metres on the surface
P2v refine(const Net& n, const P2v& line, bool closed, double h);          // points on the surface no further apart than h
// Rolled edge and flange along a line (closed or open) whose inside lies to its left in (u, v); starts on the skin's rim.
struct Hem { double r = 0.0018, depth = 0.014; int steps = 3; double lean = 0; bool none = false; };      // lean: how far the flange runs back under the panel
Skin hem(const Net& n, const P2v& line, bool closed, const Hem& h);
P2v shift(const Net& n, const P2v& line, double dist);                     // open line moved to its left in (u, v) by dist metres on the surface
P2v drapeStep(const Net& n, const P2v& line, double h);                   // open line with points no further apart than h
// Where a line drawn on the surface meets another: index and share of the segment on each, or false
bool meet(const P2v& a, const P2v& b, double* ta, double* tb, bool last = false);
P2v part(const P2v& l, double from, double to);                            // piece of a line between two of those positions (either way round)

// ---- panels: an outline made of pieces, each with its own kind of edge
enum Edge { E_NONE, E_GAP, E_ARCH, E_LIP, E_GLASS, E_TIGHT, E_RIM, E_KINDS };      // cut without an edge; shut line; wheel arch; open lip; pane; close joint (lamp in its bed); lip that ends where a duct or frame takes over
struct EdgeKind { double back = 0; Hem hem; };                              // back: how far the skin stays behind the drawn line before it rolls
struct Piece { P2v l; Edge e = E_NONE; };
struct Panel { Skin face, edge, kind[E_KINDS]; std::vector<P2v> loops; };      // edge: all of them together; kind: the same, sorted
struct PanelStyle { EdgeKind k[E_KINDS]; double corner = 0.006; PanelStyle(int lod = 0); };
Panel panel(const Net& n, const std::vector<Piece>& outline, const std::vector<std::vector<Piece>>& holes, const Density& d, const PanelStyle& st);
P2v rim(const Net& n, const std::vector<Piece>& outline, const Density& d, const PanelStyle& st, double further = 0);      // the panel's outline, moved further in
Skin backing(const Net& n, const P2v& line, bool closed, double depth, double half);      // dark strip behind a gap
Skin offset(const Skin& s, double d, bool flip = false);                   // the skin moved along its normals (and turned over)
void put(Part& p, const Skin& s, int mat, bool mirror = false, float region = 0);
double area(const P2v& p);
}  // namespace vg::net
