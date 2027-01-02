// vk_hand_finish.cpp - the last look over a hand drawn car before it leaves: nothing of the cabin stands in a wheel arch, and thin
// sheets the eye can get behind have a back
#include "vk_hand.h"
#include "../third_party/meshoptimizer/meshoptimizer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>

namespace vg::hand {
// Trim, carpet and lining that would stand in a wheel arch go round it on the inside, as a pressed wheel housing does.
void clearArches(Car& c) {
    static const Item none; const Item* li = c.first("davlumbaz"); if (!li) li = &none;
    for (auto& p : c.out.parts) {
        if (!cabinPart(p.name) && p.name.rfind("Door", 0) != 0 && p.name.rfind("Tailgate", 0) != 0 && p.name.rfind("Trunk", 0) != 0) continue; std::vector<char> own(p.verts.size(), 0); bool any = false; const bool cabin = cabinPart(p.name);
        for (auto& s : p.submeshes) { const Material& m = c.out.materials[size_t(s.material)]; const bool soft = cabin || m.role == R_LEATHER || m.name.find("Carpet") != std::string::npos || m.name.find("Dash") != std::string::npos || m.name.find("Leather") != std::string::npos; if (soft) for (uint32_t i = s.firstIndex; i < s.firstIndex + s.indexCount; ++i) own[p.indices[i]] = 1; }
        const double far = .15; auto inner = [&](int ax) { return li->num("ic", ax ? c.track[1] - .5 * c.tyreW[1] - .04 : c.track[0] - .5 * c.tyreW[0] - .16, ax) - .014; }; auto round = [&](const Vertex& v, int ax) { return std::hypot(std::max(0.0, double(v.pos[1]) - c.tyreR[ax]), double(v.pos[2]) - c.axle[ax]) - (c.tyreR[ax] + li->num("pay", .067) + .012); };
        // large faces are split first where the sheet has to bend
        if (c.lod < 2) for (int pass = 0; pass < 3; ++pass) { const double most = c.lod ? .05 : .020; std::map<std::pair<uint32_t, uint32_t>, uint32_t> mid; std::vector<uint32_t> idx; std::vector<Submesh> subs; bool cut = false; auto half = [&](uint32_t a, uint32_t b) { const auto k = std::minmax(a, b); auto f = mid.find(k); if (f != mid.end()) return f->second; Vertex v = p.verts[a]; const Vertex& w = p.verts[b]; float l = 0; for (int e = 0; e < 3; ++e) { v.pos[e] = .5f * (v.pos[e] + w.pos[e]); v.nrm[e] += w.nrm[e]; l += v.nrm[e] * v.nrm[e]; } l = std::sqrt(std::max(l, 1e-12f)); for (float& e : v.nrm) e /= l; for (int e = 0; e < 2; ++e) v.uv[e] = .5f * (v.uv[e] + w.uv[e]); p.verts.push_back(v); own.push_back(1); mid[k] = uint32_t(p.verts.size() - 1); return uint32_t(p.verts.size() - 1); };
            for (auto& s : p.submeshes) { const uint32_t f0 = uint32_t(idx.size()); for (uint32_t i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) { const uint32_t t[3] = {p.indices[i], p.indices[i + 1], p.indices[i + 2]}; bool in = false; double L = 0; if (own[t[0]]) for (int ax = 0; ax < 2; ++ax) for (int e = 0; e < 3; ++e) { const Vertex &q = p.verts[t[e]], &w = p.verts[t[(e + 1) % 3]]; in = in || (std::fabs(q.pos[0]) > inner(ax) - .02 && round(q, ax) < far + .03); L = std::max(L, std::hypot(std::hypot(double(q.pos[0] - w.pos[0]), double(q.pos[1] - w.pos[1])), double(q.pos[2] - w.pos[2]))); }
                    if (!in || L < most) { idx.insert(idx.end(), t, t + 3); continue; } cut = true; const uint32_t a = half(t[0], t[1]), b = half(t[1], t[2]), d = half(t[2], t[0]); for (uint32_t q : {t[0], a, d, a, t[1], b, d, b, t[2], a, b, d}) idx.push_back(q); } subs.push_back({s.material, f0, uint32_t(idx.size()) - f0}); } if (!cut) break; p.indices.swap(idx); p.submeshes.swap(subs); }
        for (size_t i = 0; i < p.verts.size(); ++i) if (own[i]) for (int ax = 0; ax < 2; ++ax) { auto& v = p.verts[i]; const double in = inner(ax), x = std::fabs(v.pos[0]), r = round(v, ax); if (x < in - .012 || r >= far) continue; const double to = mix(in - .012 + .12 * (x - in), x, ramp(0, far, r)); v.pos[0] = float(v.pos[0] < 0 ? -to : to); any = true; }      // pressed together, so what lay in front stays in front; easing back over a hand's width
        if (!any) continue; // normals of what was moved
        std::vector<V> n(p.verts.size()); for (size_t i = 0; i + 2 < p.indices.size(); i += 3) { const uint32_t a = p.indices[i], b = p.indices[i + 1], d = p.indices[i + 2]; auto P = [&](uint32_t k) { return V{p.verts[k].pos[0], p.verts[k].pos[1], p.verts[k].pos[2]}; }; const V f = cross(P(b) - P(a), P(d) - P(a)); for (uint32_t k : {a, b, d}) n[k] = n[k] + f; }
        for (size_t i = 0; i < p.verts.size(); ++i) if (own[i]) { auto& v = p.verts[i]; bool near = false; for (int ax = 0; ax < 2; ++ax) near = near || (round(v, ax) < far && std::fabs(v.pos[0]) > inner(ax) - .03); if (!near || len(n[i]) < 1e-12) continue; const V u = unit(n[i]); v.nrm[0] = float(u.x); v.nrm[1] = float(u.y); v.nrm[2] = float(u.z); }
    }
}
// Trim, dash and lining keep a finger's breadth inside the glass and the pillars: between two drawn stations a rim may swing out by
// some millimetres, and it would show in the gap at the foot of the glass or stand right through the pane.
void tuck(Car& c) {
    // nothing of the cabin hangs out under the floor: seat skirts and deep wells end on it
    if (const Item* fl = c.first("taban")) { const float low = float(fl->num("y", .165) + .004); for (auto& p : c.out.parts) if (cabinPart(p.name)) for (auto& v : p.verts) if (v.pos[1] < low) v.pos[1] = low; }
    const Net& C = c.net["kabin"]; if (!C.nu || c.base.size() < 2) return; const double keep = .015, out = .0105, far = .060, cell = .08; std::map<std::array<int, 3>, std::vector<std::pair<int, int>>> at;
    const auto key = [&](V p) { return std::array<int, 3>{int(std::floor(p.x / cell)), int(std::floor(p.y / cell)), int(std::floor(p.z / cell))}; }; for (int i = 0; i < C.nu; ++i) for (int j = 0; j < C.nv; ++j) at[key(C.at(i, j))].push_back({i, j});
    for (auto& p : c.out.parts) {
        const bool cabin = cabinPart(p.name); if (!cabin && p.name.rfind("Door", 0) != 0) continue; std::vector<char> own(p.verts.size(), 0);
        for (auto& s : p.submeshes) { const Material& m = c.out.materials[size_t(s.material)]; const auto has = [&](const char* w) { return m.name.find(w) != std::string::npos; }; if (m.opacity < .99f || has("Glass") || has("Rubber") || has("Gap") || has("Jamb") || has("Mirror") || !(cabin || m.role == R_LEATHER || has("Carpet") || has("Dash") || has("Leather"))) continue; for (uint32_t i = s.firstIndex; i < s.firstIndex + s.indexCount; ++i) own[p.indices[i]] = 1; }
        for (size_t i = 0; i < p.verts.size(); ++i) if (own[i]) { Vertex& v = p.verts[i]; const bool right = v.pos[0] < 0; V q{std::fabs(double(v.pos[0])), v.pos[1], v.pos[2]}; double foot = -9, b = 1e9; for (auto& r : c.base) { const double d = std::hypot(r.x - q.x, r.z - q.z); if (d < b) { b = d; foot = r.y; } } const double w = ramp(foot - .022, foot - .005, q.y); if (w <= 0) continue;
            const auto k = key(q); double d = 1e9; double u = 0, t = 0; for (int x = -1; x <= 1; ++x) for (int y = -1; y <= 1; ++y) for (int z = -1; z <= 1; ++z) { auto f = at.find({k[0] + x, k[1] + y, k[2] + z}); if (f != at.end()) for (auto& g : f->second) { const double e = len(C.at(g.first, g.second) - q); if (e < d) { d = e; u = g.first; t = g.second; } } } if (d > .09) continue;
            C.nearest(q, u, t); const V N = C.normal(u, t), f = C.at(u, t); const double s = dot(q - f, N); if (s <= -keep || s > far || len(q - f - N * s) > .010) continue; q = q - N * (w * (s + keep - (keep - out) * std::min(1.0, (s + keep) / (keep + .02))));      // pressed together: what lay in front stays in front
            v.pos[0] = float(right ? -q.x : q.x); v.pos[1] = float(q.y); v.pos[2] = float(q.z); }
    }
}
// a second face behind the named sheets of a part, `d` metres back; mat < 0: in the sheet's own material
void doubled(Car& c, const std::string& part, const std::string& material, int mat, double d) {
    for (auto& p : c.out.parts) {
        if (p.name.rfind(part, 0) != 0) continue; std::map<int, std::vector<uint32_t>> by; for (auto& s : p.submeshes) { auto& b = by[s.material]; b.insert(b.end(), p.indices.begin() + s.firstIndex, p.indices.begin() + s.firstIndex + s.indexCount); }
        std::map<int, std::vector<uint32_t>> add; std::map<uint32_t, uint32_t> to; for (auto& kv : by) { if (!material.empty() && c.out.materials[size_t(kv.first)].name != material) continue; auto& a = add[mat < 0 ? kv.first : mat]; for (size_t i = 0; i + 2 < kv.second.size(); i += 3) for (int k : {0, 2, 1}) { const uint32_t v = kv.second[i + size_t(k)]; auto f = to.find(v); if (f == to.end()) { Vertex w = p.verts[v]; for (int e = 0; e < 3; ++e) { w.pos[e] -= float(d) * w.nrm[e]; w.nrm[e] = -w.nrm[e]; } f = to.emplace(v, uint32_t(p.verts.size())).first; p.verts.push_back(w); } a.push_back(f->second); } }
        if (add.empty()) continue; for (auto& kv : add) { auto& b = by[kv.first]; b.insert(b.end(), kv.second.begin(), kv.second.end()); }
        p.indices.clear(); p.submeshes.clear(); for (auto& kv : by) { p.submeshes.push_back({kv.first, uint32_t(p.indices.size()), uint32_t(kv.second.size())}); p.indices.insert(p.indices.end(), kv.second.begin(), kv.second.end()); } }
}
// Fewer triangles where a level has more than its share. Edges stay as they are, so panels keep closing against each other; the
// normals count, so highlights keep their shape. The wheels count four times.
void budget(Car& c, size_t most) {
    auto count = [&]() { size_t n = 0; for (auto& p : c.out.parts) n += p.indices.size() / 3; for (auto& p : c.out.wheel) n += 2 * p.indices.size() / 3; for (auto& p : c.out.wheelRear) n += 2 * p.indices.size() / 3; return n; };
    static const float far[4] = {.0004f, .0012f, .0060f, .0150f}; const float w = c.lod < 2 ? .02f : .012f; const float nw[3] = {w, w, w};
    for (int pass = 0; pass < 4; ++pass) {
        const size_t have = count(); if (have <= most) return; const double keep = std::max(.25, .96 * double(most) / double(have)); const float err = far[c.lod] * float(1 << pass);
        for (auto* l : {&c.out.parts, &c.out.wheel, &c.out.wheelRear}) for (auto& p : *l) {
            if (p.indices.size() < 1500 || !p.restPos.empty()) continue; std::vector<uint32_t> idx; std::vector<unsigned int> tmp; std::vector<Submesh> subs; const bool skin = p.name.rfind("Fender", 0) == 0 || p.name.rfind("Quarter", 0) == 0 || p.name.rfind("Hood", 0) == 0 || p.name.rfind("Door", 0) == 0 || p.name.rfind("Bumper", 0) == 0 || p.name.rfind("Trunk", 0) == 0 || p.name.rfind("Body", 0) == 0 || p.name.rfind("Roof", 0) == 0;
            for (auto& m : p.submeshes) { tmp.resize(m.indexCount); const bool paint = c.out.materials[size_t(m.material)].role == R_PAINT; const size_t want = size_t(double(m.indexCount) * (paint && skin ? std::sqrt(keep) : keep)) / 3 * 3; float e = 0; const size_t n = m.indexCount < 240 ? (std::copy(p.indices.begin() + m.firstIndex, p.indices.begin() + m.firstIndex + m.indexCount, tmp.begin()), m.indexCount)
                    : meshopt_simplifyWithAttributes(tmp.data(), p.indices.data() + m.firstIndex, m.indexCount, p.verts[0].pos, p.verts.size(), sizeof(Vertex), p.verts[0].nrm, sizeof(Vertex), nw, 3, nullptr, want, err, (skin || c.lod < 2 ? unsigned(meshopt_SimplifyLockBorder) : 0u) | meshopt_SimplifyErrorAbsolute | meshopt_SimplifySparse, &e);
                if (!n) continue; subs.push_back({m.material, uint32_t(idx.size()), uint32_t(n)}); idx.insert(idx.end(), tmp.begin(), tmp.begin() + long(n)); }
            std::vector<uint32_t> to(p.verts.size(), UINT32_MAX); std::vector<Vertex> v; for (uint32_t& i : idx) { if (to[i] == UINT32_MAX) { to[i] = uint32_t(v.size()); v.push_back(p.verts[i]); } i = to[i]; } p.verts.swap(v); p.indices.swap(idx); p.submeshes.swap(subs); }
    }
}
// Needles: three corners nearly on one line, which stand across the skin or lie on their faces and show as dark scratches in low sun. Their long side is turned the other way across the
// two triangles that share it, until each faces the way its corners do.
void combed(Car& c) {
    for (auto* l : {&c.out.parts, &c.out.wheel, &c.out.wheelRear}) for (auto& p : *l) for (auto& m : p.submeshes) {
        uint32_t* I = p.indices.data() + m.firstIndex; const size_t T = m.indexCount / 3; const auto pos = [&](uint32_t i) { const float* q = p.verts[i].pos; return V{q[0], q[1], q[2]}; }; const auto nrm = [&](uint32_t i) { const float* q = p.verts[i].nrm; return V{q[0], q[1], q[2]}; };
        const auto stands = [&](uint32_t a, uint32_t b, uint32_t d) { const V g = cross(pos(b) - pos(a), pos(d) - pos(a)), n = nrm(a) + nrm(b) + nrm(d); const double A = len(g), L = len(n); if (L < .5) return 1.0; const double e = std::max(len(pos(b) - pos(a)), std::max(len(pos(d) - pos(b)), len(pos(a) - pos(d)))); return A < 1e-3 * e * e * .02 ? -1.0 : dot(g, n) / (A * L); };      // how well it faces the way its corners do; no area at all is the worst
        const bool sheet = c.out.materials[size_t(m.material)].role == R_PAINT; const double fair = sheet ? .996 : .80, gain = sheet ? .0005 : .01;      // a painted sheet mirrors the sky: there a few degrees count
        for (int pass = 0; pass < 12; ++pass) { std::vector<size_t> bad; for (size_t t = 0; t < T; ++t) if (stands(I[3 * t], I[3 * t + 1], I[3 * t + 2]) < fair) bad.push_back(t); if (bad.empty()) break;
            std::unordered_map<uint64_t, uint32_t> side; side.reserve(3 * T); for (size_t t = 0; t < T; ++t) for (size_t k = 0; k < 3; ++k) side[uint64_t(I[3 * t + k]) << 32 | I[3 * t + (k + 1) % 3]] = uint32_t(3 * t + k); std::vector<char> done(T, 0); size_t turned = 0;
            for (size_t t : bad) { if (done[t]) continue; size_t k = 0; double L = 0; for (size_t j = 0; j < 3; ++j) { const double d = len(pos(I[3 * t + (j + 1) % 3]) - pos(I[3 * t + j])); if (d > L) { L = d; k = j; } } const uint32_t a = I[3 * t + k], b = I[3 * t + (k + 1) % 3], d = I[3 * t + (k + 2) % 3]; const auto it = side.find(uint64_t(b) << 32 | a); if (it == side.end()) continue; const size_t u = it->second / 3; if (done[u] || u == t) continue; const uint32_t e = I[3 * u + (it->second % 3 + 2) % 3]; if (e == d || side.count(uint64_t(d) << 32 | e) || side.count(uint64_t(e) << 32 | d)) continue;
                const double was = std::min(stands(a, b, d), stands(b, a, e)), now = std::min(stands(a, e, d), stands(e, b, d)); if (now <= was + gain) continue; if (was > .80 && dot(unit(nrm(e)), unit(nrm(d))) < dot(unit(nrm(a)), unit(nrm(b))) - .004) continue;      // nor may the light of a fold be drawn out over the flat beside it
                I[3 * t] = a; I[3 * t + 1] = e; I[3 * t + 2] = d; I[3 * u] = e; I[3 * u + 1] = b; I[3 * u + 2] = d; done[t] = done[u] = 1; ++turned; } if (!turned) break; }
    }
}
// `butce esit [adet=1500000]`: the same end by another way. Every surface may move by the same small distance, which doubles until the car fits: an even sheet gives up most of its triangles,
// a ring on a gauge keeps its roundness. What the eye comes close to (the cabin, the lamps) may move less, what it never sees more.
void evenBudget(Car& c, size_t most) {
    const auto count = [&]() { size_t n = 0; for (auto& p : c.out.parts) n += p.indices.size() / 3; for (auto& p : c.out.wheel) n += 2 * p.indices.size() / 3; for (auto& p : c.out.wheelRear) n += 2 * p.indices.size() / 3; return n; }; if (std::getenv("HAND_DEBUG")) std::printf("budget: %zu triangles before\n", count());
    float err = c.lod == 0 ? .00003f : c.lod == 1 ? .00020f : c.lod == 2 ? .0010f : .0030f; const float w = c.lod < 2 ? .010f : .012f, nw[3] = {w, w, w};
    for (int pass = 0; pass < 9 && count() > most; ++pass, err *= 1.6f) {
        size_t left = count(); for (auto* l : {&c.out.parts, &c.out.wheel, &c.out.wheelRear}) for (auto& p : *l) {
            if (p.indices.size() < 900 || !p.restPos.empty() || left <= most) continue; const bool skin = p.name.rfind("Fender", 0) == 0 || p.name.rfind("Quarter", 0) == 0 || p.name.rfind("Hood", 0) == 0 || p.name.rfind("Door", 0) == 0 || p.name.rfind("Bumper", 0) == 0 || p.name.rfind("Trunk", 0) == 0 || p.name.rfind("Body", 0) == 0 || p.name.rfind("Roof", 0) == 0;
            const bool near = p.name.rfind("Interior", 0) == 0 || p.name.find("amp") != std::string::npos, hidden = p.name.find("nder") != std::string::npos && !skin; const size_t had = p.indices.size(); std::vector<uint32_t> idx; std::vector<unsigned int> tmp; std::vector<Submesh> subs;
            for (auto& m : p.submeshes) { tmp.resize(m.indexCount); const auto& mt = c.out.materials[size_t(m.material)]; const float own = err * (near ? .7f : hidden ? 2.5f : 1) * (mt.role == R_PAINT && skin ? .6f : 1); float e = 0; const size_t n = m.indexCount < 240 ? (std::copy(p.indices.begin() + m.firstIndex, p.indices.begin() + m.firstIndex + m.indexCount, tmp.begin()), m.indexCount)
                    : meshopt_simplifyWithAttributes(tmp.data(), p.indices.data() + m.firstIndex, m.indexCount, p.verts[0].pos, p.verts.size(), sizeof(Vertex), p.verts[0].nrm, sizeof(Vertex), nw, 3, nullptr, 0, own, (skin || c.lod < 2 ? unsigned(meshopt_SimplifyLockBorder) : 0u) | meshopt_SimplifyErrorAbsolute | meshopt_SimplifySparse, &e);
                if (!n) continue; subs.push_back({m.material, uint32_t(idx.size()), uint32_t(n)}); idx.insert(idx.end(), tmp.begin(), tmp.begin() + long(n)); }
            std::vector<uint32_t> to(p.verts.size(), UINT32_MAX); std::vector<Vertex> v; for (uint32_t& i : idx) { if (to[i] == UINT32_MAX) { to[i] = uint32_t(v.size()); v.push_back(p.verts[i]); } i = to[i]; } p.verts.swap(v); p.indices.swap(idx); p.submeshes.swap(subs); left -= (had - p.indices.size()) / 3; }
        if (std::getenv("HAND_DEBUG")) std::printf("budget: %.3f mm -> %zu\n", 1000 * err, count()); }
    combed(c);
}
void finish(Car& c) {
    clearArches(c); tuck(c); closeBacks(c); const int dark = c.mat("Panel_Frame");
    if (c.lod < 2) { doubled(c, "Wheelhouse", "Wheelhouse_Liner", -1, 0); doubled(c, "Body", "Plastic_Black_Gloss", dark, .0004); doubled(c, "Door", "Plastic_Black_Gloss", dark, .0004); doubled(c, "Trunk", "Plastic_Black_Gloss", dark, .0004); doubled(c, "Underbody", "", -1, 0);
        // an engine behind the seats, under glass: the eye looks at the inside of the tail
        if (const Item* t = c.first("bolme")) if (.5 * (t->num("z", 2.0) + t->num("z", .8, 1)) < 0) { doubled(c, "Body", "Paint_Body", dark, .0004); doubled(c, "Quarter", "Paint_Body", dark, .0004); doubled(c, "Bumper_Cover_R", "Paint_Body", dark, .0004); } }
    // cift PART mal=MAT [renk=MAT]: the eye gets behind these sheets (an open car's screen frame, the lining behind its seats)
    if (c.lod < 3) for (auto* i : c.all("cift")) doubled(c, i->name, i->str("mal"), c.m(*i, "renk", "Panel_Frame"), .0006);
    static const size_t most[4] = {1500000, 610000, 245000, 128000}; if (const Item* b = c.first("butce")) evenBudget(c, size_t(b->num("adet", 1500000) * (double(most[c.lod]) / most[0]))); else budget(c, most[c.lod]);
}
}  // namespace vg::hand
