// vk_parts.cpp - see vk_parts.h. The makers were drawn for the Levriero first; every hand drawn car uses them.
#include "vk_parts.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

namespace vg::shop {
// ------------------------------------------------------------------ parts and materials
Part& Shop::part(const std::string& name, int kind) {
    for (auto& p : out.parts) if (p.name == name) return p;
    out.parts.emplace_back(); out.parts.back().name = name; out.parts.back().kind = kind; return out.parts.back();
}
void both(Shop& c, const std::string& name, const Skin& s, int mat, int kind, float rg) { put(c.part(name + "_L", kind), s, mat, false, rg); put(c.part(name + "_R", kind), s, mat, true, rg); }
void merged(Shop& c, const std::string& name, const Skin& s, int mat, int kind, float rg) { put(c.part(name, kind), s, mat, false, rg); put(c.part(name, kind), s, mat, true, rg); }
void moving(Shop& c, const std::string& name, int kind, const Msh& m, double crease, V pivot, V axis, double open, float rg) {
    if (m.F.empty()) return;
    Part& p = c.part(name, kind); put(p, m, crease, false, rg); axis = unit(axis); p.pivot[0] = float(pivot.x); p.pivot[1] = float(pivot.y); p.pivot[2] = float(pivot.z); p.axis[0] = float(axis.x); p.axis[1] = float(axis.y); p.axis[2] = float(axis.z); p.openAngle = float(open);
}
void put(Part& p, Msh m, double crease, bool mirror, float rg) {
    if (m.F.empty()) return;
    if (mirror) m.mirror();
    m.shade(crease); std::map<int, std::vector<uint32_t>> by; const uint32_t base = uint32_t(p.verts.size());
    for (size_t i = 0; i < m.F.size(); ++i) for (int v : m.F[i]) by[m.M[i]].push_back(base + uint32_t(v));
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex v{}; const V &q = m.P[i], &k = m.N[i]; v.pos[0] = float(q.x); v.pos[1] = float(q.y); v.pos[2] = float(q.z); v.nrm[0] = float(k.x); v.nrm[1] = float(k.y); v.nrm[2] = float(k.z); v.uv[1] = rg; p.verts.push_back(v); }
    for (auto& s : p.submeshes) { auto& b = by[s.material]; std::vector<uint32_t> own(p.indices.begin() + s.firstIndex, p.indices.begin() + s.firstIndex + s.indexCount); own.insert(own.end(), b.begin(), b.end()); b.swap(own); }
    p.indices.clear(); p.submeshes.clear();
    for (auto& kv : by) if (!kv.second.empty()) { p.submeshes.push_back({kv.first, uint32_t(p.indices.size()), uint32_t(kv.second.size())}); p.indices.insert(p.indices.end(), kv.second.begin(), kv.second.end()); }
}
// the back of a sheet, for the places where the eye can get behind it: a turned copy .8 mm below, in its own colour
void backs(Part& p, int src, int col, const double* box, float down) {
    std::map<uint32_t, uint32_t> to; std::vector<uint32_t> add; for (auto& s : p.submeshes) if (s.material == src) for (uint32_t i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) for (int k : {0, 2, 1}) {
        const uint32_t v = p.indices[i + uint32_t(k)]; auto it = to.find(v); if (it == to.end()) { Vertex w = p.verts[v]; for (int a = 0; a < 3; ++a) { w.pos[a] -= down * w.nrm[a]; w.nrm[a] = -w.nrm[a]; } it = to.emplace(v, uint32_t(p.verts.size())).first; p.verts.push_back(w); } add.push_back(it->second); }
    if (add.empty()) return; std::map<int, std::vector<uint32_t>> by; for (auto& s : p.submeshes) by[s.material].assign(p.indices.begin() + s.firstIndex, p.indices.begin() + s.firstIndex + s.indexCount); auto& b = by[col]; b.insert(b.end(), add.begin(), add.end());
    p.indices.clear(); p.submeshes.clear(); for (auto& kv : by) { p.submeshes.push_back({kv.first, uint32_t(p.indices.size()), uint32_t(kv.second.size())}); p.indices.insert(p.indices.end(), kv.second.begin(), kv.second.end()); }
}
void both(Shop& c, const std::string& name, const Msh& m, double crease, int kind, float rg) { put(c.part(name + "_L", kind), m, crease, false, rg); put(c.part(name + "_R", kind), m, crease, true, rg); }
void merged(Shop& c, const std::string& name, const Msh& m, double crease, int kind, float rg) { put(c.part(name, kind), m, crease, false, rg); put(c.part(name, kind), m, crease, true, rg); }
void materials(Shop& c) {
    auto add = [&](const char* n, float r, float g, float b, float met, float ro, float cc = 0, float op = 1, uint32_t fl = 0, int role = R_NONE, float er = 0, float eg = 0, float eb = 0, float es = 0) {
        Material m{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = met; m.roughness = ro; m.clearcoat = cc; m.clearcoatRoughness = 0.02f; m.opacity = op; m.flags = fl; m.role = role;
        m.emissive[0] = er; m.emissive[1] = eg; m.emissive[2] = eb; m.emissiveStrength = es; c.mats[n] = int(c.out.materials.size()); c.out.materials.push_back(m); };
    add("Paint_Body", .5f, .5f, .5f, .5f, .28f, 1, 1, MF_PAINT | MF_FLAKES, R_PAINT); add("Door_Jamb_Paint", .5f, .5f, .5f, .5f, .30f, 1, 1, MF_PAINT | MF_FLAKES, R_PAINT);
    add("Panel_Gap", .005f, .005f, .006f, 0, .9f); add("Panel_Frame", .004f, .004f, .004f, 0, .95f);
    add("Glass_Windscreen", .018f, .027f, .026f, 0, .03f, 1, .30f, MF_TRANSPARENT, R_GLASS); add("Glass_Side", .020f, .029f, .027f, 0, .03f, 1, .42f, MF_TRANSPARENT, R_GLASS);
    add("Glass_Privacy", .012f, .015f, .016f, 0, .03f, 1, .74f, MF_TRANSPARENT, R_GLASS); add("Glass_Lamp_Outer", .1f, .1f, .1f, 0, .02f, 0, .16f, MF_TRANSPARENT);
    add("Plastic_Black_Gloss", .010f, .010f, .011f, 0, .08f, 1); add("Plastic_Black_Satin", .030f, .031f, .034f, .04f, .46f); add("Lamp_Frit", .004f, .004f, .005f, 0, .08f, 1);
    add("Bay_Liner", .006f, .006f, .006f, 0, .85f); add("Wheelhouse_Liner", .018f, .018f, .020f, 0, .88f); add("Undertray", .024f, .025f, .027f, .05f, .72f);
    add("Carbon_Fibre", .055f, .058f, .064f, .28f, .28f, 1); add("Bronze_Satin", .46f, .30f, .17f, 1, .30f); add("Tyre_Rubber", .026f, .027f, .029f, 0, .78f, 0, 1, MF_CUT); add("Tyre_Letter", .062f, .062f, .064f, 0, .72f); add("Alu_Satin", .46f, .46f, .47f, 1, .34f);
    add("Rim_Main", .105f, .108f, .115f, .9f, .32f, .6f, 1, 0, R_RIM); add("Rim_Machined", .74f, .75f, .76f, 1, .17f, .4f); add("Rim_Barrel_Dark", .030f, .030f, .032f, .6f, .40f); add("Brake_Bell", .055f, .056f, .060f, .85f, .38f); add("Radiator", .035f, .036f, .038f, .5f, .55f); add("Exhaust_Steel", .56f, .55f, .53f, 1, .22f); add("Exhaust_Inner", .006f, .006f, .006f, 0, .85f); add("Brake_Disc", .20f, .20f, .205f, .35f, .36f); add("Caliper_Paint", .40f, .22f, .10f, .75f, .30f, 1, 1, 0, R_CALIPER);
    add("Lamp_Bezel", .060f, .061f, .065f, .85f, .30f, .3f); add("Lamp_Black", .006f, .006f, .007f, 0, .25f, .6f); add("Lamp_Chrome", .90f, .90f, .92f, 1, .06f); add("Lamp_Optic", .34f, .35f, .38f, 1, .07f);
    add("Lamp_Tray", .010f, .010f, .011f, 0, .62f); add("Lamp_Alu", .58f, .585f, .60f, 1, .24f); add("Lamp_Blade", .105f, .108f, .114f, 1, .27f); add("Lamp_Cell", .42f, .43f, .45f, 0, .10f, 1, 1, MF_EMISSIVE | MF_LIGHT_DRL, R_NONE, .12f, .117f, .112f, 1);
    add("Glass_Projector", .1f, .1f, .1f, 0, .02f, 0, .30f, MF_TRANSPARENT | MF_EMISSIVE | MF_LIGHT_HEAD, R_NONE, .95f, .97f, 1, .5f);
    add("Lamp_DRL", .85f, .85f, .85f, 0, .2f, 0, 1, MF_EMISSIVE | MF_LIGHT_DRL, R_NONE, 1, .97f, .92f, 1); add("Lamp_Low", .014f, .017f, .022f, 0, .05f, 1, 1, MF_EMISSIVE | MF_LIGHT_HEAD, R_NONE, 1, .95f, .86f, 1); add("Lamp_High", .014f, .017f, .022f, 0, .05f, 1, 1, MF_EMISSIVE | MF_LIGHT_HEAD, R_NONE, .92f, .95f, 1, 1);
    add("Lamp_Turn_Front", .60f, .56f, .50f, 0, .2f, 0, 1, MF_EMISSIVE | MF_LIGHT_INDICATOR, R_NONE, 1, .42f, .04f, 1);
    add("Engine_Block", .30f, .30f, .31f, .85f, .42f); add("Engine_Cover_Paint", .030f, .031f, .034f, .35f, .55f); add("Hood_Felt", .030f, .030f, .032f, 0, .95f); add("Tank_Plastic", .55f, .54f, .50f, 0, .38f, .2f); add("Hose_Rubber", .016f, .016f, .017f, 0, .6f); add("Eng_Foil", .50f, .50f, .51f, 1, .42f); add("Eng_Yellow", .72f, .46f, .02f, 0, .45f); add("Eng_Blue", .02f, .10f, .38f, 0, .45f); add("Eng_Red", .40f, .018f, .012f, .1f, .42f, .4f); add("Eng_Orange", .80f, .17f, .008f, 0, .46f);
    // cabin: ink above, saddle leather below, walnut, bronze
    add("Dash_Soft", .016f, .018f, .019f, 0, .62f); add("Leather_Main", .150f, .064f, .028f, 0, .46f, .12f, 1, MF_NAPPA, R_LEATHER); add("Leather_Secondary", .020f, .022f, .023f, 0, .50f, .1f, 1, MF_NAPPA); add("Carpet", .046f, .036f, .029f, 0, .95f); add("Headliner_Suede", .030f, .030f, .031f, 0, .95f);
    add("Dash_Plastic", .022f, .022f, .024f, 0, .52f); add("Dash_Gloss", .006f, .006f, .007f, 0, .10f, 1); add("Dash_Perlaj", .66f, .665f, .67f, 1, .27f); add("Dash_Metal", .62f, .62f, .64f, 1, .30f); add("Dash_Trim_Walnut", .150f, .082f, .043f, 0, .42f, .35f); add("Dash_Thread", .42f, .24f, .12f, 0, .7f); add("Dash_Rubber", .014f, .014f, .015f, 0, .85f); add("Dash_Webbing", .050f, .050f, .053f, 0, .75f); add("Dash_Mirror", .86f, .87f, .88f, 1, .02f); add("Dash_Bronze", .40f, .265f, .155f, 1, .27f);
    add("Dash_UI_White", .5f, .5f, .5f, 0, .5f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, 1.7f, 1.65f, 1.5f, 1); add("Dash_UI_Accent", .4f, .2f, .05f, 0, .5f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, 1.6f, .62f, .14f, 1); add("Dash_UI_Red", .5f, .03f, .02f, 0, .5f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, 1.9f, .12f, .05f, 1);
    add("Mirror_Pane", .72f, .74f, .76f, 1, .02f); add("Wiper_Rubber", .012f, .012f, .012f, 0, .7f);
    add("Lamp_DRL_Off", .8f, .8f, .78f, 0, .3f, .5f);
    add("Tail_Frame", .012f, .012f, .013f, 0, .22f, .8f); add("Tail_Tray", .022f, .005f, .005f, 0, .92f); add("Tail_Chrome", .34f, .35f, .37f, 1, .10f);
    add("Tail_Light", .62f, .016f, .011f, .25f, .20f, .6f, 1, MF_EMISSIVE | MF_LIGHT_TAIL, R_NONE, 1, .020f, .010f, 1); add("Tail_Brake", .46f, .010f, .008f, .30f, .20f, .6f, 1, MF_EMISSIVE | MF_LIGHT_BRAKE | MF_LIGHT_TAIL, R_NONE, 1, .015f, .008f, 1);
    add("Tail_Turn", .80f, .26f, .010f, .2f, .20f, .8f, 1, MF_EMISSIVE | MF_LIGHT_INDICATOR, R_NONE, 1, .42f, .04f, 1); add("Tail_Reverse", .74f, .74f, .76f, .5f, .16f, .8f, 1, MF_EMISSIVE | MF_LIGHT_REVERSE, R_NONE, 1, .97f, .92f, 1);
    add("Tail_Lens_Red_Smoked", .16f, .004f, .004f, 0, .03f, 1, .52f, MF_TRANSPARENT); add("Grille_Mesh", .010f, .010f, .010f, 0, .32f, .3f);
}

// ------------------------------------------------------------------ strips, lofts, small hardware
// bar with a rounded top: its foot stands in the tray, `up` is the way to the glass
void bar(Msh& m, const std::vector<V>& at, const std::vector<V>& up, const std::function<double(double)>& w, double h0, int top, int side, int arc, double flat) {
    const int n = int(at.size()), b = int(m.P.size()), K = arc + 3; const size_t f0 = m.F.size();
    for (int i = 0; i < n; ++i) { const V t = unit(at[size_t(std::min(n - 1, i + 1))] - at[size_t(std::max(0, i - 1))]), u = unit(up[size_t(i)] - t * dot(up[size_t(i)], t)), o = cross(t, u); const double h = h0 * mix(1, flat, ramp(.70, .88, double(i) / (n - 1))), r = std::max(.0004, .5 * w(double(i) / (n - 1)));
        m.v(at[size_t(i)] - u * h - o * r); for (int k = 0; k <= arc; ++k) { const double a = PI * k / arc; m.v(at[size_t(i)] - o * (r * std::cos(a)) + u * (r * .8 * std::sin(a) - r * .8)); } m.v(at[size_t(i)] - u * h + o * r); }
    for (int i = 0; i + 1 < n; ++i) for (int j = 0; j + 1 < K; ++j) m.quad(b + i * K + j, b + i * K + j + 1, b + (i + 1) * K + j + 1, b + (i + 1) * K + j, j == 0 || j == K - 2 ? side : top);
    for (int e = 0; e < 2; ++e) { const int a = b + (e ? (n - 1) * K : 0); for (int j = 1; j + 1 < K; ++j) { if (e) m.tri(a, a + j, a + j + 1, side); else m.tri(a, a + j + 1, a + j, side); } }
    double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])]; const int st = std::min(n - 1, (m.F[i][0] - b) / K); if (m.M[i] == top) o += dot(cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a), up[size_t(st)]); } if (o < 0) m.flip(f0);
}
void strip(Msh& m, const std::vector<V>& at, const std::vector<V>& out, const std::function<std::vector<Sec>(double)>& sec, bool caps) {
    const size_t f0 = m.F.size(); const int b = int(m.P.size()), n = int(at.size()); int K = 0; std::vector<Sec> s;
    for (int i = 0; i < n; ++i) { s = sec(double(i) / (n - 1)); K = int(s.size()); for (auto& q : s) m.v(at[size_t(i)] + out[size_t(i)] * q.out + V{0, q.up, 0}); }
    for (int i = 0; i + 1 < n; ++i) for (int j = 0; j + 1 < K; ++j) m.quad(b + i * K + j, b + (i + 1) * K + j, b + (i + 1) * K + j + 1, b + i * K + j + 1, s[size_t(j)].mat);
    if (caps) for (int e = at[0].x > .01 ? 0 : 1; e < 2; ++e) { const int a = b + (e ? (n - 1) * K : 0); for (int j = 1; j + 1 < K; ++j) { if (e) m.tri(a, a + j, a + j + 1, s[0].mat); else m.tri(a, a + j + 1, a + j, s[0].mat); } }
    // the strip runs from top to bottom round the outside
    double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])], q = m.P[size_t(m.F[i][1])], r = m.P[size_t(m.F[i][2])]; const int st = std::min(n - 1, (m.F[i][0] - b) / K); o += dot(cross(q - a, r - a), out[size_t(st)] + V{0, -.2, 0}); } if (o < 0) m.flip(f0);
}
Skin sink(const Skin& s, const std::function<double(V)>& depth) { Skin r = s; for (size_t i = 0; i < r.P.size(); ++i) r.P[i] = r.P[i] - r.N[i] * depth(r.P[i]); 
    std::vector<V> n(r.P.size(), V{0, 0, 0}); for (auto& f : r.F) { const V a = r.P[size_t(f[0])], g = cross(r.P[size_t(f[1])] - a, r.P[size_t(f[2])] - a); for (int k : f) n[size_t(k)] = n[size_t(k)] + g; } for (size_t i = 0; i < n.size(); ++i) if (len(n[i]) > 1e-15) r.N[i] = unit(n[i]); return r; }
// one stroke of the pen lying on a surface: thin, broad, thin
void pen(Msh& m, const std::vector<V>& p, const std::vector<V>& n, const std::function<double(double)>& w, double h, int mat) {
    const int N = int(p.size()), b = int(m.P.size()); const size_t f0 = m.F.size();
    for (int i = 0; i < N; ++i) { const V t = unit(p[size_t(std::min(N - 1, i + 1))] - p[size_t(std::max(0, i - 1))]), o = unit(cross(n[size_t(i)], t)); const double k = .5 * w(double(i) / (N - 1)), e = std::min(.35 * k, .0008); const V q = p[size_t(i)], u = n[size_t(i)];
        m.v(q - o * k - u * .001); m.v(q - o * k + u * (h - e)); m.v(q - o * (k - e) + u * h); m.v(q + u * (h + .12 * k)); m.v(q + o * (k - e) + u * h); m.v(q + o * k + u * (h - e)); m.v(q + o * k - u * .001); }
    for (int i = 0; i + 1 < N; ++i) for (int j = 0; j < 6; ++j) m.quad(b + 7 * i + j, b + 7 * i + j + 1, b + 7 * i + 8 + j, b + 7 * i + 7 + j, mat);
    for (int e = 0; e < 2; ++e) { const int a = b + (e ? 7 * (N - 1) : 0); for (int j = 1; j < 6; ++j) { if (e) m.tri(a, a + j, a + j + 1, mat); else m.tri(a, a + j + 1, a + j, mat); } }
    double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])]; o += dot(cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a), n[size_t(std::min(N - 1, (m.F[i][0] - b) / 7))]); } if (o < 0) m.flip(f0);
}
// Strip from one line to the next, all with the same number of points
void loft(Msh& m, const std::vector<std::vector<V>>& rows, const std::vector<int>& mats, bool closed) {
    const int b = int(m.P.size()), n = int(rows[0].size()); for (auto& r : rows) for (auto& p : r) m.v(p);
    for (size_t r = 0; r + 1 < rows.size(); ++r) for (int i = 0; i < (closed ? n : n - 1); ++i) { const int j = (i + 1) % n; m.quad(b + int(r) * n + i, b + int(r) * n + j, b + int(r + 1) * n + j, b + int(r + 1) * n + i, mats[std::min(r, mats.size() - 1)]); }
}
Chart facing(V o, V n) { n = unit(n); const V a = unit(cross(std::fabs(n.y) < .9 ? V{0, 1, 0} : V{0, 0, 1}, n)); return plane(o, a, cross(n, a)); }      // third axis along n
void bolt(Msh& m, const Chart& ch, double r, int mat) { turned(m, ch, {{r * 1.75, .0001}, {r * 1.75, .0008}, {r * 1.60, .0013}, {r * 1.02, .0014}}, 14, {mat}, false); turned(m, ch, {{r, .0010}, {r, r * .95}, {r * .84, r * 1.12}, {r * .5, r * 1.12}, {r * .46, r * .7}, {0, r * .7}}, 6, {mat}, false); }
void hoseOn(Msh& m, const Hose& h, const std::vector<V>& at, double r, int n, int steps, bool bands) {
    const std::vector<V> p = spline(at, steps); std::vector<double> s{0}; for (size_t i = 1; i < p.size(); ++i) s.push_back(s.back() + len(p[i] - p[i - 1])); const double L = s.back();
    sweep(m, p, {0, 0, 0}, circle(r, n), [&](int i) { const double e = std::min(s[size_t(i)], L - s[size_t(i)]); return 1 + .07 * std::exp(-std::pow((e - .012) / .009, 2)); }, h.rubber, false, 0); if (!bands) return;
    for (int e = 0; e < 2; ++e) { const V o = e ? p.back() : p.front(), d = unit(e ? p[p.size() - 2] - o : p[1] - o); const Chart q = facing(o, d); turned(m, shifted(q, 0, 0, .017), {{r * 1.03, -.0050}, {r * 1.09, -.0048}, {r * 1.09, .0048}, {r * 1.03, .0050}}, n, {h.band}, false); plate(m, facing(q(0, r * 1.07, .017), q(0, 1, 0) - q(0, 0, 0)), rrect(.016, .009, .002, 2), -.002, .0062, .001, 1, h.band, h.band); turned(m, q, {{r * .7, -.019}, {r * 1.06, -.018}, {r * 1.06, -.014}, {r * .98, -.012}, {r * .98, .012}}, n, {h.spigot}, false); }
}

// ------------------------------------------------------------------ wheel, tyre, brake
void stroke(Msh& m, const Stroke& s, int n, int face, int side) {
    const int b = int(m.P.size()), C = 10; const size_t f0 = m.F.size();      // the ridge has its points twice: a sharp line from end to end, however flat it runs
    for (int i = 0; i <= n; ++i) {
        const double t = mix(double(i) / n, 1 - (1 - double(i) / n) * (1 - double(i) / n), .45), r = s.r(t), a = s.ang(t), h = s.half(t), xf = s.front(t), d = s.deep(t), k = s.turn(t), e = std::min(s.bevel, .3 * h), rg = s.ridge(t);
        const double q[C][2] = {{-h * .82, d}, {-h, d * .55}, {-h, e * 1.3}, {-h + e, 0}, {h * .16, -rg}, {h * .16, -rg}, {h - e, 0}, {h, e * 1.3}, {h, d * .55}, {h * .82, d}};
        for (auto& p : q) { const double u = p[0] * std::cos(k) + p[1] * std::sin(k), x = p[1] * std::cos(k) - p[0] * std::sin(k); m.v(pt(r, a + u / r, xf + x)); }
    }
    for (int i = 0; i < n; ++i) for (int j = 0; j < C; ++j) { if (j == 4) continue; const int j2 = (j + 1) % C; m.quad(b + i * C + j, b + i * C + j2, b + (i + 1) * C + j2, b + (i + 1) * C + j, j == 3 || j == 5 ? face : side); }
    m.outward(f0);
}
Msh tyre(Shop& c, const Size& z) {
    Msh m; const int rub = c.mat("Tyre_Rubber"); const double R = z.R, w = .5 * z.w, b = z.rim, h = R - b;
    auto crown = [=](double x) { return R - .0045 * std::pow(std::fabs(x) / (.80 * w), 2.2); };
    // walls and shoulders, from the bead to the edge of the tread, both sides
    std::vector<P2> k = {{b - .004, .80 * w}, {b + .006, .86 * w}, {b + .012, .925 * w}, {b + .20 * h, .968 * w}, {b + .42 * h, .995 * w}, {b + .60 * h, .990 * w}, {b + .76 * h, .960 * w}, {b + .885 * h, .905 * w}, {b + .955 * h, .855 * w}, {crown(.79 * w) - .0008, .80 * w}};
    std::vector<V> kv; for (auto& q : k) kv.push_back({q.x, q.y, 0}); const auto fine = spline(kv, c.lod == 0 ? 4 : c.lod == 1 ? 3 : 1);
    for (int s = -1; s <= 1; s += 2) { std::vector<P2> pr; for (auto& q : fine) pr.push_back({q.x, -s * q.y}); const size_t f0 = m.F.size(); turned(m, AXLE, pr, c.seg(144, 26), {rub}, false); double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])], e = m.P[size_t(m.F[i][1])], g = m.P[size_t(m.F[i][2])]; o += dot(cross(e - a, g - a), V{a.x, a.y * .3, a.z * .3}); } if (o < 0) m.flip(f0); }
    // tread: ribs, grooves with sloping walls and slots cut across the shoulders
    struct Col { double x, d; bool slot; }; std::vector<Col> col; const double e = .80 * w, dep = .0068, g = z.rear ? .0100 : .0088;
    const std::vector<double> gr = z.rear ? std::vector<double>{-.47, -.16, .16, .47} : std::vector<double>{-.46, -.14, .18, .50}; double from = -e; const int in = c.lod == 0 ? 3 : 1;
    auto ribTo = [&](double to, bool slot) { for (int i = 0; i <= in; ++i) col.push_back({mix(from, to, double(i) / in), 0, slot}); };
    for (size_t i = 0; i < gr.size(); ++i) { const double x = gr[i] * w; ribTo(x - .5 * g, i == 0); if (c.lod < 3) { col.push_back({x - .32 * g, dep, false}); col.push_back({x + .32 * g, dep, false}); } from = x + .5 * g; }
    ribTo(e, true);
    const int pitch = z.rear ? 74 : 70, per = c.lod == 0 ? 4 : c.lod == 1 ? 4 : 1, A = c.lod < 2 ? pitch * per : c.seg(144, 26); const int b0 = int(m.P.size()), K = int(col.size()); const size_t f0 = m.F.size();
    static const double cut[4] = {0, .035, .150, .185};
    for (int i = 0; i < A; ++i) for (int j = 0; j < K; ++j) {
        double a = 2 * PI * i / A, d = col[size_t(j)].d; const double x = col[size_t(j)].x;
        if (c.lod < 2) { a = 2 * PI * (i / per + cut[i % per]) / pitch + .050 * std::pow(std::fabs(x) / e, 2) + .03 * std::sin(2.4 * x / e); if (col[size_t(j)].slot && (i % per == 1 || i % per == 2)) d = dep * .8; }
        m.v(pt(crown(x) - d, a, x));
    }
    for (int i = 0; i < A; ++i) for (int j = 0; j + 1 < K; ++j) { const int i2 = (i + 1) % A; m.quad(b0 + i * K + j, b0 + i * K + j + 1, b0 + i2 * K + j + 1, b0 + i2 * K + j, rub); }
    { double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])], q = m.P[size_t(m.F[i][1])], r = m.P[size_t(m.F[i][2])]; o += dot(cross(q - a, r - a), V{0, a.y, a.z}); } if (o < 0) m.flip(f0); }
    return m;
}

Msh crossply(Shop& c, const Size& z) {
    Msh m; const int rub = c.mat("Tyre_Rubber"); const double R = z.R, w = .5 * z.w, b = z.rim, h = R - b, e = .72 * w, dep = .0062, g = .0052; const auto crown = [=](double x) { return R - .0120 * std::pow(std::fabs(x) / e, 2.1); };
    const std::vector<P2> k = {{b - .004, .70 * w}, {b + .006, .78 * w}, {b + .014, .87 * w}, {b + .20 * h, .945 * w}, {b + .42 * h, .992 * w}, {b + .60 * h, 1.0 * w}, {b + .74 * h, .962 * w}, {b + .82 * h, .892 * w}, {b + .868 * h, .810 * w}, {crown(e) - .0006, e + .0006}};
    std::vector<V> kv; for (auto& q : k) kv.push_back({q.x, q.y, 0}); const auto fine = spline(kv, c.lod == 0 ? 4 : c.lod == 1 ? 3 : 1); const int pitch = 62, per = c.lod < 2 ? 4 : 1, A = c.lod < 2 ? pitch * per : c.seg(144, 26);
    const auto outwards = [&](size_t f0, V by) { double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])]; o += dot(cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a), V{a.x * by.x, a.y * by.y, a.z * by.z}); } if (o < 0) m.flip(f0); };
    for (int s = -1; s <= 1; s += 2) { std::vector<P2> pr; for (auto& q : fine) pr.push_back({q.x, -s * q.y}); const size_t f0 = m.F.size(); turned(m, AXLE, pr, A, {rub}, false); outwards(f0, {1, .3, .3}); }
    // crown: five ribs between four grooves that run to and fro
    struct Col { double x, d, sway; }; std::vector<Col> col; double from = -e, was = 0; const int in = c.lod == 0 ? 3 : 1; const auto ribTo = [&](double to, double sway) { for (int i = 0; i <= in; ++i) { const double t = double(i) / in; col.push_back({mix(from, to, t), 0, mix(was, sway, t)}); } };
    for (double q : {-.58, -.20, .20, .58}) { const double x = q * e; ribTo(x - .5 * g, 1); if (c.lod < 3) { col.push_back({x - .30 * g, dep, 1}); col.push_back({x + .30 * g, dep, 1}); } from = x + .5 * g; was = 1; } ribTo(e, 0);
    const int b0 = int(m.P.size()), K = int(col.size()); const size_t f0 = m.F.size(); static const double zig[4] = {0, 1, 0, -1};
    for (int i = 0; i < A; ++i) for (int j = 0; j < K; ++j) { const double x = col[size_t(j)].x + (c.lod < 2 ? col[size_t(j)].sway * .0036 * zig[i % 4] : 0); m.v(pt(crown(x) - col[size_t(j)].d, 2 * PI * i / A, x)); }
    for (int i = 0; i < A; ++i) for (int j = 0; j + 1 < K; ++j) { const int i2 = (i + 1) % A; m.quad(b0 + i * K + j, b0 + i * K + j + 1, b0 + i2 * K + j + 1, b0 + i2 * K + j, rub); } outwards(f0, {0, 1, 1});
    if (c.lod < 2) {      // bars down the shoulder, every second one longer
        std::vector<V> line(fine.begin(), fine.end()); const Run way(line); double t0 = 0, t1 = 1; for (int i = 0; i <= 200; ++i) { const double r = way.at(i / 200.0).x; if (r < b + .690 * h) t0 = i / 200.0; } t1 = 1 - .004 / way.L();
        for (int s = -1; s <= 1; s += 2) for (int q = 0; q < pitch * 2; ++q) { const double a = 2 * PI * (q + (s > 0 ? .25 : .75)) / (pitch * 2), half = PI / (pitch * 2) * .56, from2 = mix(t0, t1, q % 2 ? .42 : 0); const size_t f1 = m.F.size(); const int N = 4, b1 = int(m.P.size()); for (int i = 0; i <= N; ++i) { const double t = mix(from2, t1, double(i) / N); const V p = way.at(t), d = unit(way.at(std::min(1.0, t + .01)) - way.at(std::max(0.0, t - .01))); const P2 n{-d.y, d.x}; const double up = (i == 0 ? -.0004 : i == N ? .0012 : .0021) * ((n.y * p.y > 0 || n.x > 0) ? 1 : -1); for (int j = 0; j < 4; ++j) { const double l = j == 0 || j == 3 ? -.0005 * (up < 0 ? -1 : 1) : up, o = a + (j < 2 ? -1 : 1) * half * (j == 0 || j == 3 ? 1 : .80); m.v(pt(p.x + n.x * l, o, s * (p.y + n.y * l))); } } for (int i = 0; i < N; ++i) for (int j = 0; j < 3; ++j) m.quad(b1 + 4 * i + j, b1 + 4 * i + j + 1, b1 + 4 * i + j + 5, b1 + 4 * i + j + 4, rub); outwards(f1, {1, .5, .5}); } }
    return m;
}

// maker's name in raised letters, in place of the flat ones of the plain wall; the word reads the same on both sides of the car
Msh letters(Shop& c, const Part& tyre, const Size& z) {
    Msh m; const int mat = c.mat("Tyre_Letter"); const int B = 96; std::vector<double> wall(B + 1, 1e9); const double r0 = z.rim + .006, h = z.R - r0; for (auto& v : tyre.verts) { const double r = std::hypot(v.pos[1], v.pos[2]); const int k = int((r - r0) / h * B + .5); if (k >= 0 && k <= B) wall[size_t(k)] = std::min(wall[size_t(k)], double(v.pos[0])); }
    int last = -1; for (int k = 0; k <= B; ++k) if (wall[size_t(k)] < 1e8) { if (last >= 0) for (int q = last + 1; q < k; ++q) wall[size_t(q)] = mix(wall[size_t(last)], wall[size_t(k)], double(q - last) / (k - last)); last = k; }
    auto x = [&](double r) { const double t = clamp01((r - r0) / h) * B; const int k = std::min(B - 1, int(t)); return mix(wall[size_t(k)], wall[size_t(k + 1)], t - k); }; const double rc = r0 + .50 * h, size = std::min(.0235, .30 * h);
    for (int s = 0; s < 2; ++s) { const double a0 = .5 * PI + s * PI; const Chart on = [&, a0](double a, double b, double up) { const double g = a0 - a / rc, r = rc + b; return V{x(r) - .0014 - up, r * std::sin(g), r * std::cos(g)}; }; script::write(m, on, "AMUTUMA", 0, 0, size, .0024, mat, .17, .40, true);
        for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 9; ++k) { const double a = e * (.128 + .0085 * k); line(m, on, {{a, -.45 * size}, {a, .45 * size}}, .0030 - .00022 * k, .0012, mat); } }
    return m;
}
// carbon-ceramic disc on a bronze bell; blades between its two faces
Msh disc(Shop& c, const Brake& z) {
    Msh m; const int d = c.mat("Brake_Disc"), bell = c.mat("Brake_Bell"), steel = c.mat("Alu_Satin"); const double R = z.R, ri = R - z.ring, x = z.x; const int seg = c.seg(120, 24);      // x: outer face
    if (z.ceramic) {      // carbon ceramic: a dark face of short fibres, holes drilled right through it in slanting rows
        const int cer = c.mat("Brake_Disc_Ceramic"), NC = c.lod == 0 ? 64 : c.lod == 1 ? 64 : 32, NR = c.lod < 2 ? 5 : 1, S = c.lod == 0 ? 4 : c.lod == 1 ? 2 : 1; const double r0 = ri, r1 = R - .0010, dr = (r1 - r0) / NR, da = 2 * PI / NC, rh = std::min(.0032, .30 * dr);
        for (int s = 0; s < 2; ++s) { const double a = -x - s * .034, t = s ? 1 : -1; const size_t f0 = m.F.size(); auto P = [&](double r, double g, double in) { return m.v(pt(r, g, -(a + t * in))); };
            for (int i = 0; i < NC; ++i) for (int j = 0; j < NR; ++j) { const double g0 = i * da, a0 = r0 + j * dr; const bool hole = c.lod < 2 && (i + j) % 4 == 0;
                if (!hole) { for (int k = 0; k < S; ++k) { const double u = g0 + da * k / S, v = g0 + da * (k + 1) / S; m.quad(P(a0, u, 0), P(a0, v, 0), P(a0 + dr, v, 0), P(a0 + dr, u, 0), cer); } continue; }
                const int K = 4 * std::max(2, S); const double rm = a0 + .5 * dr, gm = g0 + .5 * da; std::vector<int> o, e, w, d2; for (int k = 0; k < K; ++k) { const int side = k / (K / 4); const double q = double(k % (K / 4)) / (K / 4) * 2 - 1; const double pa = side == 0 ? q : side == 1 ? 1 : side == 2 ? -q : -1, pr = side == 0 ? -1 : side == 1 ? q : side == 2 ? 1 : -q, th = std::atan2(pr, pa); o.push_back(P(rm + .5 * dr * pr, gm + .5 * da * pa, 0)); auto ring = [&](double r, double in) { return P(rm + r * std::sin(th), gm + r * std::cos(th) / rm, in); }; e.push_back(ring(rh + .0005, 0)); w.push_back(ring(rh, .0005)); d2.push_back(ring(rh, .0115)); }
                for (int k = 0; k < K; ++k) { const int n = (k + 1) % K; m.quad(o[size_t(k)], o[size_t(n)], e[size_t(n)], e[size_t(k)], cer); m.quad(e[size_t(k)], e[size_t(n)], w[size_t(n)], w[size_t(k)], cer); m.quad(w[size_t(k)], w[size_t(n)], d2[size_t(n)], d2[size_t(k)], cer); } }
            double o = 0; for (size_t f = f0; f < m.F.size(); ++f) { const V q = m.P[size_t(m.F[f][0])]; o += cross(m.P[size_t(m.F[f][1])] - q, m.P[size_t(m.F[f][2])] - q).x; } if ((o > 0) != (s == 1)) m.flip(f0);
            const size_t f1 = m.F.size(); turned(m, AXLE, {{R - .0010, a}, {R, a + .0010 * t}, {R, a + .0120 * t}, {ri, a + .0120 * t}, {ri, a}}, seg, {cer}, false); m.outward(f1); }
    } else for (int s = 0; s < 2; ++s) { const double a = -x - s * .034, t = s ? 1 : -1; const size_t f0 = m.F.size(); turned(m, AXLE, {{ri, a + .0120 * t}, {ri, a + .0010 * t}, {ri + .001, a}, {mix(ri, R, .5), a}, {R - .0012, a}, {R, a + .0012 * t}, {R, a + .0120 * t}, {ri, a + .0120 * t}}, seg, {d}, false); m.outward(f0); }
    if (c.lod < 2) { const int n = 48; for (int k = 0; k < n; ++k) { const double a = 2 * PI * k / n, w = .0045; const int d = c.mat(z.ceramic ? "Brake_Disc_Ceramic" : "Brake_Disc"); const size_t f0 = m.F.size(); const int b = int(m.P.size()); for (int i = 0; i < 2; ++i) for (int j = 0; j < 4; ++j) m.v(pt(i ? R - .001 : ri + .001, a + (i ? .16 : 0) + (j == 0 || j == 3 ? -w : w) / R, x + (j < 2 ? .011 : .023))); for (int j = 0; j < 4; ++j) m.quad(b + j, b + (j + 1) % 4, b + 4 + (j + 1) % 4, b + 4 + j, d); m.quad(b + 4, b + 5, b + 6, b + 7, d); m.outward(f0); } }
    turned(m, AXLE, {{ri + .006, -x + .0004}, {ri - .004, -x + .0015}, {ri - .014, -x + .004}, {ri - .024, -x + .022}, {ri - .032, -x + .026}, {.04, -x + .026}, {.04, -x + .010}, {ri - .036, -x + .010}, {ri - .010, -x - .004}, {ri + .006, -x + .0004}}, c.seg(80, 18), {bell}, true);
    if (c.lod < 2) for (int k = 0; k < 10; ++k) { const double a = 2 * PI * k / 10; const V o = pt(ri - .003, a, x - .001); turned(m, [=](double p, double q, double h) { return o + V{-h, p, q}; }, {{.0052, 0}, {.0052, .0040}, {.0042, .0048}, {0, .0048}}, 6, {steel}, false); }
    return m;
}
// monobloc caliper: one shape swept round the disc, waisted between the pistons
Msh caliper(Shop& c, const Brake& z) {
    Msh m; const int body = c.mat("Caliper_Paint"), steel = c.mat("Alu_Satin"), dark = c.mat("Panel_Gap"), pad = c.mat("Plastic_Black_Satin"); const double R = z.R, x = z.x, half = z.half, am = z.at, thick = .034; const int P = z.pistons;
    auto bulge = [=](double t) { double b = 0; for (int k = 0; k < P; ++k) { const double d = (t - (P == 3 ? .64 * (k - 1) : .74 * (k - .5))) / (P == 3 ? .30 : .36); b = std::max(b, std::exp(-d * d * 1.6)); } return z.ceramic ? .62 + .38 * b : b; };
    const int n = c.seg(56, 10), arc = c.lod < 2 ? 3 : 1; const int b0 = int(m.P.size()); int K = 0;
    for (int i = 0; i <= n; ++i) {
        const double t = -1 + 2.0 * i / n, a = am + half * t, end = std::sqrt(std::max(0.0, 1 - std::pow(std::fabs(t), 7))), q = bulge(t), rI = R - mix(.050, .072, q * end), rO = R + mix(.008, .0205, end), xo = x - mix(.018, mix(.036, .0475, q), end), xi = x + thick + mix(.014, mix(.032, .042, q), end);
        const std::vector<P3> k = {{rI, x - .004, .002}, {rI, xo + .004, .006}, {rI + .010, xo, .006}, {R - .012, xo + .001, .012}, {rO, xo + .018, .010}, {rO, xi - .016, .010}, {R - .012, xi, .010}, {rI, xi, .006}, {rI, x + thick + .004, .002}, {R + .0045, x + thick + .004, .003}, {R + .0045, x - .004, .003}};
        std::vector<P2> o; fillet(k.data(), int(k.size()), arc, true, o); K = int(o.size()); for (auto& p : o) m.v(pt(p.x, a, p.y));
    }
    for (int i = 0; i < n; ++i) for (int j = 0; j < K; ++j) { const int j2 = (j + 1) % K; m.quad(b0 + i * K + j, b0 + i * K + j2, b0 + (i + 1) * K + j2, b0 + (i + 1) * K + j, body); }
    for (int e = 0; e < 2; ++e) { V g{0, 0, 0}; const int b = b0 + (e ? n * K : 0); for (int j = 0; j < K; ++j) g = g + m.P[size_t(b + j)] * (1.0 / K); (void)g; const int h = K; for (int j = 1; j + 2 < h - j + 0; ++j) { const int p = b + j - 1, q = b + j, r = b + h - 1 - j, s2 = b + h - j; if (e) { m.tri(p, q, r, body); m.tri(p, r, s2, body); } else { m.tri(p, r, q, body); m.tri(p, s2, r, body); } } }
    m.outward(0);
    if (c.lod < 2) {
        auto on = [=](double t, double r, double lift) { const double a = am + half * t, q = bulge(t); const V o = pt(r, a, x - mix(.036, .0475, q) - lift); const V up{0, std::cos(a), std::sin(a)}, al{0, -std::sin(a), std::cos(a)}; return Chart([=](double u, double v, double w) { return o + al * u + up * v + V{-w, 0, 0}; }); };
        for (int k = 0; k < P; ++k) { const double t = P == 3 ? .64 * (k - 1) : .74 * (k - .5); turned(m, on(t, R - .036, 0), {{.0175, -.010}, {.0175, .0008}, {.0166, .0018}, {.0150, .0018}, {.0142, .0006}, {.0060, .0006}, {.0054, .0014}, {0, .0014}}, c.seg(32, 10), {body, body, body, dark, body, body, body}, false); }
        for (int e = -1; e <= 1; e += 2) turned(m, on(.93 * e, R - .022, -.012), {{.0070, -.004}, {.0070, .0060}, {.0056, .0074}, {.0040, .0074}, {.0038, .0040}, {0, .0040}}, 6, {steel, steel, steel, dark, dark}, false);
        // pads and the plate that holds them, seen from the gap over the disc
        for (int e = 0; e < 2; ++e) { const double x0 = e ? x + thick + .0008 : x - .0128; const size_t f0 = m.F.size(); const int b = int(m.P.size()), N = 12; for (int i = 0; i <= N; ++i) { const double a = am + half * .80 * (-1 + 2.0 * i / N); for (int j = 0; j < 4; ++j) m.v(pt(j == 0 || j == 3 ? R - .066 : R + .002, a, x0 + (j < 2 ? 0 : .012))); } for (int i = 0; i < N; ++i) for (int j = 0; j < 4; ++j) m.quad(b + 4 * i + j, b + 4 * i + (j + 1) % 4, b + 4 * i + 4 + (j + 1) % 4, b + 4 * i + 4 + j, pad); m.outward(f0); }
        if (z.ceramic) {      // a full cheek, milled, with the pair of wings cut into its shoulder
            const auto on2 = [=](double u, double v, double h) { const double t = u / (R * half), q = bulge(t), a = am + t * half, x0 = x - mix(.036, .0475, q) + .001, dr = .0325, dx = .017, l = std::hypot(dr, dx), k = .5 + v / l; return pt(R - .012 + dr * k + h * dx / l, a, x0 + dx * k - h * dr / l); };
            for (int s = -1; s <= 1; s += 2) line(m, on2, {{0, -.0072}, {s * .0105, .0016}, {s * .0215, .0040}, {s * .0305, -.0014}}, .0030, .0007, dark);
        } else      // the V on the cheek
        { const double t0 = P == 3 ? .32 : 0; for (double t : {t0, -t0}) { const Chart q = on(t, R - .036, P == 3 ? -.0002 : .0004); for (int s = -1; s <= 1; s += 2) line(m, q, {{s * .0010, -.0085}, {s * .0086, .0070}, {s * .0062, .0070}}, .0016, .0006, dark); if (t0 == 0) break; } }
    }
    return m;
}

// ------------------------------------------------------------------ dials and knobs
// a dial with a turned bezel; b, a: angles of zero and full scale (from the right, counter-clockwise)
void dial(Shop& c, Msh& m, const Ink& k, const Chart& ch, double r, double from, double to, int big, int small, const std::function<std::string(int)>& word, double needle, const char* name, int redFrom, const std::string& what) {
    const int seg = c.seg(64, 16);
    turned(m, ch, {{r + .0065, -.020}, {r + .0065, .0050}, {r + .0055, .0068}, {r + .0036, .0074}, {r + .0018, .0062}, {r, .0030}, {r - .0010, -.0040}}, seg, {k.bronze}, false); turned(m, ch, {{r - .0008, -.0040}, {r * .93, k.print > 0 ? -.0060 : -.0052}, {r * .62, -.0060}, {0, -.0060}}, seg, {k.gloss}, false);
    if (c.lod > 1) return;
    const auto up = [&](double z) { return k.print > 0 ? -.0060 + k.print : z; }; // how high the figures sit
    const double in = k.print > 0 ? .88 : 1; turned(m, ch, {{r * .60 * in, -.0058}, {r * .592 * in, -.0048}, {r * .580 * in, -.0058}}, seg, {k.bronze}, false);
    const int N = big * small; for (int i = 0; i <= N; ++i) { const double a = mix(from, to, double(i) / N), q = i % small == 0 ? .80 : .87; const bool hot = redFrom >= 0 && i >= redFrom * small; line(m, ch, {{r * q * std::cos(a), r * q * std::sin(a)}, {r * .925 * std::cos(a), r * .925 * std::sin(a)}}, i % small == 0 ? .0011 : .0005, up(-.0042), hot ? k.red : k.white); }
    if (c.lod == 0) for (int i = 0; i <= big; ++i) { const double a = mix(from, to, double(i) / big); const std::string w = word(i); if (!w.empty()) script::write(m, ch, w, r * .675 * std::cos(a), r * .675 * std::sin(a), r * (w.size() > 1 ? .105 : .135), up(-.0046), redFrom >= 0 && i >= redFrom ? k.red : k.white, .115, .20); }
    if (c.lod == 0 && *name) script::write(m, ch, name, 0, -r * .36, r * .075, up(-.0052), k.bronze, .11, .34);
    { Msh own; Msh& o = what.empty() ? m : own; const V n = ch(0, 0, 1) - ch(0, 0, 0), x = ch(1, 0, 0) - ch(0, 0, 0), y = ch(0, 1, 0) - ch(0, 0, 0);
      const double a = what.empty() ? mix(from, to, needle) : from, u = std::cos(a), v = std::sin(a); const size_t f0 = o.F.size(); const int b = int(o.P.size()); for (auto& q : {std::array<double, 3>{-.16, .0016, 0}, {.86, .00045, 0}}) for (int s = -1; s <= 1; s += 2) { o.v(ch(r * q[0] * u - s * q[1] * v, r * q[0] * v + s * q[1] * u, -.0012)); } o.quad(b, b + 2, b + 3, b + 1, k.accent); o.towards(f0, n);
      if (!what.empty()) moving(c, "Interior_Needle_" + what, PK_NEEDLE, own, 38, ch(0, 0, 0), n, (to - from) * (dot(cross(x, y), n) < 0 ? -1 : 1)); }
    turned(m, ch, {{r * .105, -.0056}, {r * .105, .0002}, {r * .085, .0014}, {0, .0018}}, c.seg(28, 8), {k.gloss, k.bronze, k.bronze}, false);
}
// knurled knob
void knob(Shop& c, Msh& m, const Chart& ch, double r, double h, int side, int top) {
    const int n = c.lod == 0 ? 96 : c.lod == 1 ? 40 : 12, b = int(m.P.size()); const size_t f0 = m.F.size(); const double z[6] = {-.002, .0015, h - .0040, h - .0016, h, h}, q[6] = {1.05, 1.0, 1.0, .965, .90, .80};
    for (int j = 0; j < 6; ++j) for (int i = 0; i < n; ++i) { const double a = 2 * PI * i / n, k = (j == 1 || j == 2) && i % 2 ? .965 : 1; m.v(ch(r * q[j] * k * std::cos(a), r * q[j] * k * std::sin(a), z[j])); }
    for (int j = 0; j < 5; ++j) for (int i = 0; i < n; ++i) { const int i2 = (i + 1) % n; m.quad(b + j * n + i, b + j * n + i2, b + (j + 1) * n + i2, b + (j + 1) * n + i, j < 3 ? side : top); }
    const int t = m.v(ch(0, 0, h - .0010)); for (int i = 0; i < n; ++i) m.tri(b + 5 * n + i, b + 5 * n + (i + 1) % n, t, top); m.outward(f0);
}
}  // namespace vg::shop
