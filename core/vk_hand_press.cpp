// vk_hand_press.cpp - pressings in the skin and in the drawn sheets of a hand drawn car (how they are kept: vk_relief.cpp). They are laid in
// after the big surfaces stand and before anything is cut, so every panel, edge, lamp, badge and lining follows them.
//
//   pres NET [tur=alan] bak=yan|on|arka|ust|alt|ic derin=.012 [kirik] [akis=40] [keskin=.003] [hucre=.004] : a b wall | a b wall ...
//          a closed field pressed in by `derin` (out of the skin when negative). wall: how wide the way down is along the side that starts at this point (m); wide walls fade like a scoop, narrow
//          ones stand like the edge of a recess. kirik: the field begins with a fold, without it the wall is soft at both ends. Draw half of a field that crosses the middle of the car: its first and last point lie at x 0.
//          akis: points where the outline turns by less than so many degrees are no corners: it runs through them in one curve and its wall widens and narrows evenly from point to point
//   pres NET tur=cizgi bak=.. derin=0/.008/.010/0 sol=.02/.03 sag=.10/.14 [yumusak] [keskin=.003] : a b | a b ...
//          a fold along a curve through the points: `derin` is its depth at even steps from the first point to the last (begin and end with 0 and it grows out of the skin and sinks back into it);
//          sol, sag: how far it fades out to its left and to its right, walking from the first point to the last on paper (a to the right, b up). Without `yumusak` its crest is a crease, with it a soft wave
//   NET: tekne, kaput, kabin, or a sheet of the cabin (kapi_ic, gogus ..).  Keep clear of the bonnet's rim and of the foot of the upper body: those two skins were fitted to each other before.
#include "vk_hand.h"
#include <algorithm>
#include <cmath>

namespace vg::hand {
namespace {
double along(const std::vector<double>& k, double t, double def) { if (k.empty()) return def; if (k.size() == 1) return k[0]; const double x = clamp01(t) * double(k.size() - 1); const size_t i = std::min(k.size() - 2, size_t(x)); return mix(k[i], k[i + 1], ramp(0, 1, x - double(i))); }
// points of one view laid on the net, all of them or none
bool lay(Car& c, const Net& n, const Item& it, const std::vector<P2>& l, P2v& uv) { Item q; q.kind = it.kind; q.name = it.name; q.line = it.line; for (auto& p : l) q.pt.push_back({p.x, p.y}); uv = drawn(c, n, q, it.str("bak", "yan"), 1e3); for (auto& p : uv) { const V x = n.at(p.x, p.y); if (std::fabs(x.x) < .002) { if (n.u0 == MIRROR && p.x < .3 * n.nu) p.x = 0; if (n.u1 == MIRROR && p.x > .7 * n.nu) p.x = n.nu - 1; if (n.v0 == MIRROR && p.y < .3 * n.nv) p.y = 0; if (n.v1 == MIRROR && p.y > .7 * n.nv) p.y = n.nv - 1; } } return uv.size() == l.size(); }
std::vector<P2> between(P2 a, P2 b, double st) { const int k = std::max(1, int(std::ceil(len(b - a) / st))); std::vector<P2> o; for (int i = 0; i <= k; ++i) o.push_back(mix(a, b, double(i) / k)); return o; }
}  // namespace
void pressings(Car& c, bool inside) {
    std::map<std::string, std::vector<std::shared_ptr<const Relief>>> got;
    for (auto* i : c.all("pres")) {
        const Item& it = *i; const bool outer = it.name == "tekne" || it.name == "kaput" || it.name == "kabin" || c.outside.count(it.name) > 0; if (outer == inside) continue;
        Net& n = sheetOf(c, it.name); if (!n.nu) { c.fail(it, "yüzey yok: " + it.name); continue; }
        const bool crisp = it.has("kirik"), line = it.str("tur", "alan") == "cizgi"; const double sharp = it.num("keskin", .003), res = it.num("hucre", .004); if (it.pt.size() < (line ? 2u : 3u)) { c.fail(it, "nokta eksik"); continue; }
        if (line) {
            std::vector<V> k; for (auto& p : it.pt) k.push_back({p[0], p.size() > 1 ? p[1] : 0, 0}); Line l; l.build(k, false, false); const int N = std::max(6, int(l.end() / .010)); std::vector<P2> q; for (int s = 0; s <= N; ++s) { const V p = l.at(l.end() * s / N); q.push_back({p.x, p.y}); }
            P2v uv; if (!lay(c, n, it, q, uv)) { c.fail(it, "çizgi yüzeyin dışına taşıyor"); continue; }
            // left on paper is left on the skin only when the paper is seen from the right side: the net's own order of stations and rows may be turned
            const V d = sight(it.str("bak", "yan")); const int w = std::fabs(d.x) > .5 ? 0 : std::fabs(d.z) > .5 ? 1 : 2; const V right = w == 0 ? V{0, 0, 1} : V{1, 0, 0}, up = w == 2 ? V{0, 0, 1} : V{0, 1, 0}; const V N0 = n.normal(uv[uv.size() / 2].x, uv[uv.size() / 2].y); const bool turned = dot(cross(right, up), N0) < 0;
            const auto L = it.list("sol"), R = it.list("sag"), D = it.list("derin"); std::vector<Fold> f; for (int s = 0; s <= N; ++s) { const double t = double(s) / N, a = along(L, t, .03), b = along(R, t, .03); f.push_back({along(D, t, .008), turned ? b : a, turned ? a : b}); }
            got[it.name].push_back(pressLine(n, uv, f, sharp, !it.has("yumusak"), res));
        } else {
            std::vector<Brink> b; bool ok = true; const size_t K = it.pt.size(); const double flow = it.num("akis", 0) * PI / 180;
            if (flow > 0) {      // from corner to corner in one curve
                const auto P = [&](size_t i) { return P2{it.pt[i % K][0], it.pt[i % K].size() > 1 ? it.pt[i % K][1] : 0}; }; const auto W = [&](size_t i) { return it.pt[i % K].size() > 2 ? it.pt[i % K][2] : .010; };
                std::vector<size_t> sharpAt; for (size_t i = 0; i < K; ++i) { const P2 u = P(i) - P(i + K - 1), v = P(i + 1) - P(i); if (std::acos(std::min(1.0, std::max(-1.0, (u.x * v.x + u.y * v.y) / std::max(1e-12, len(u) * len(v))))) > flow) sharpAt.push_back(i); }
                const bool ring = sharpAt.empty(); if (ring) sharpAt.push_back(0);
                for (size_t q = 0; q < sharpAt.size() && ok; ++q) { const size_t i0 = sharpAt[q], i1 = q + 1 < sharpAt.size() ? sharpAt[q + 1] : sharpAt[0] + K, pad = ring ? 2 : 0; std::vector<V> k; for (size_t i = i0 + (ring ? K - pad : 0); i <= i1 + (ring ? K + pad : 0); ++i) k.push_back({P(i).x, P(i).y, 0}); Line l; l.build(k, false, false); const double s0 = l.t[pad], s1 = l.t[l.t.size() - 1 - pad]; const int N = std::max(2, int((s1 - s0) / .008));
                    Brink e; std::vector<P2> o; size_t g = pad; for (int s = 0; s <= N; ++s) { const double x = mix(s0, s1, double(s) / N); while (g + 2 < l.t.size() && l.t[g + 1] < x) ++g; const V p = l.at(x); o.push_back({p.x, p.y}); e.w.push_back(mix(W(i0 + g - pad), W(i0 + g - pad + 1), ramp(0, 1, (x - l.t[g]) / std::max(1e-9, l.t[g + 1] - l.t[g])))); } ok = lay(c, n, it, o, e.uv); b.push_back(e); }
            } else for (size_t k = 0; k < K && ok; ++k) { const auto &p = it.pt[k], &q = it.pt[(k + 1) % K]; Brink e; ok = p.size() > 1 && q.size() > 1 && lay(c, n, it, between({p[0], p[1]}, {q[0], q[1]}, .012), e.uv); const double w = p.size() > 2 ? p[2] : .010; e.w0 = w; e.w1 = p.size() > 3 ? p[3] : w; b.push_back(e); }
            if (!ok) { c.fail(it, "alan yüzeyin dışına taşıyor"); continue; }
            got[it.name].push_back(pressField(n, b, it.num("derin", .010), sharp, crisp, res));
        }
    }
    for (auto& g : got) { Net& n = c.net[g.first]; for (auto& r : g.second) n.relief.push_back(r); }
}
}  // namespace vg::hand
