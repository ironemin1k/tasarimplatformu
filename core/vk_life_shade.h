// vk_life_shade.h - vgLife() of vk_life.cpp once more for the processor: the path tracer lays the same dirt with the same numbers.
#pragma once
#include "vk_life.h"
#include "vk_shade.h"

namespace vg::shade {
inline float lifeHash(V3 p) { auto fr = [](float x) { return x - std::floor(x); }; p = {fr(p.x * .1031f), fr(p.y * .1030f), fr(p.z * .0973f)}; const float d = p.x * (p.y + 33.33f) + p.y * (p.x + 33.33f) + p.z * (p.z + 33.33f); p = p + V3{d, d, d}; return fr((p.x + p.y) * p.z); }
inline float lifeGrit(V3 p) {
    const V3 i{std::floor(p.x), std::floor(p.y), std::floor(p.z)}; V3 f = p - i; f = {f.x * f.x * (3 - 2 * f.x), f.y * f.y * (3 - 2 * f.y), f.z * f.z * (3 - 2 * f.z)}; float s = 0;
    for (int k = 0; k < 8; ++k) { const V3 c{float(k & 1), float(k >> 1 & 1), float(k >> 2)}; s += lifeHash(i + c) * (k & 1 ? f.x : 1 - f.x) * (k & 2 ? f.y : 1 - f.y) * (k & 4 ? f.z : 1 - f.z); } return s;
}
inline float lifeRamp(float a, float b, float x) { const float t = sat((x - a) / (b - a)); return t * t * (3 - 2 * t); }
// specks thrown on a surface: how much of a drop lies at p. dense: 0..1
inline float lifeSpeck(V3 p, float dense, float small) { const V3 i{std::floor(p.x), std::floor(p.y), std::floor(p.z)}, f = p - i; float best = 0; const float luck = lifeHash(i + V3{3.1f, 9.7f, 1.3f}); if (luck < dense) { const V3 c{.3f + .4f * lifeHash(i), .3f + .4f * lifeHash(i + V3{7.7f, 0, 0}), .3f + .4f * lifeHash(i + V3{0, 5.9f, 0})}; const float r = small * (.35f + .65f * lifeHash(i + V3{0, 0, 11.3f})), d = std::sqrt(dot(f - c, f - c)); best = lifeRamp(r, r * .55f, d); } return best; }
// u: the four bytes times the amounts; p, n: in the car's own space. skin: lacquered. tilt: what a hairline does to the varnish's normal
inline void lifeLook(const float u[4], V3 p, V3 n, bool skin, bool wheel, Look& k, V3& tilt) {
    const float side = 1 - lifeRamp(.45f, .85f, std::fabs(n.y)), cloud = .22f * lifeGrit(p * 3.1f) + .38f * lifeGrit(p * 11.f) + .40f * lifeGrit(p * 37.f), run = wheel ? .5f : .6f * lifeGrit({p.x * 31, p.y * 1.7f, p.z * 31}) + .4f * lifeGrit({p.x * 83, p.y * 3.1f, p.z * 83}), fine = lifeGrit(p * 190.f);
    if (u[3] > 0 && skin) { const float c = std::max(lifeSpeck(p * 62.f, .16f * u[3], .10f), lifeSpeck(p * 145.f, .12f * u[3], .15f)); if (c > .4f) { const float l = lum(k.base); const float g = l > .02f ? .30f : .16f; k.base = {g, g, g * .98f}; k.metal = 0; k.rough = .75f; k.coat = 0; k.flakes = 0; k.mid = 0; k.pearl = 0; } }
    const float film = .46f * u[0] * (.22f + .78f * lifeRamp(-.05f, 1.15f, .5f + .62f * (cloud - .5f) + .34f * u[0] + .22f * side * (run - .5f) + .12f * (fine - .5f)));
    const float road = .82f * u[1] * (.10f + .90f * lifeRamp(.12f, .98f, .17f + .32f * cloud + .42f * u[1] + .30f * side * (run - .32f) + .20f * fine)), drop = u[1] > .02f ? .75f * std::max(lifeSpeck(p * 41.f, .50f * u[1], .20f), lifeSpeck(p * 97.f, .55f * u[1], .24f)) * lifeRamp(.05f, .5f, u[1]) : 0;
    const float a = 1 - (1 - film) * (1 - road) * (1 - drop); if (a > .002f) { const float w = film / std::max(1e-4f, film + road + drop); const V3 dry{.285f, .250f, .200f}, wet{.150f, .122f, .092f}, brake{.060f, .048f, .040f}; V3 c = lerp(wheel ? lerp(wet, brake, .6f) : wet, dry, w) * (.82f + .36f * fine); k.base = lerp(k.base, c, a); k.metal *= 1 - a; k.rough = k.rough + (.92f - k.rough) * a; const float e = std::min(1.f, 2.2f * a); k.coat *= 1 - .92f * std::min(1.f, 1.5f * a); k.coatRough = k.coatRough + (.32f - k.coatRough) * e * .55f; k.flakes *= 1 - e; k.pearl *= 1 - e; k.mid *= 1 - a; k.sheen = k.sheen + c * (.25f * a); k.sheenRough = .5f; }
    // hairlines: straight for a few centimetres, in every direction; one shows where it lies across the light
    if (u[2] > 0 && k.coat > .3f) {
        const V3 q{std::fabs(n.x), std::fabs(n.y), std::fabs(n.z)}; V3 e1{0, 0, 1}, e2{0, 1, 0}; float x = p.z, y = p.y; if (q.y >= q.x && q.y >= q.z) { x = p.x; y = p.z; e1 = {1, 0, 0}; e2 = {0, 0, 1}; } else if (q.z > q.x) { x = p.x; y = p.y; e1 = {1, 0, 0}; e2 = {0, 1, 0}; }
        for (int s = 0; s < 4; ++s) { const float th = .785f * float(s) + 1.3f * lifeGrit({x * 9 + float(s) * 17, y * 9, 3.f * float(s)}), cs = std::cos(th), sn = std::sin(th), t = x * cs + y * sn, l = y * cs - x * sn; const float id = std::floor(t / .00075f), seg = std::floor(l / .045f + lifeHash({id, float(s), 2}) * 7); if (lifeHash({id, seg, float(s) + 21}) > .26f * u[2]) continue; const float f = t / .00075f - id; if (f > .24f) continue; const float g = (f - .12f) * 1.6f * (.5f + lifeHash({id, seg, 5})); tilt = tilt + (e1 * cs + e2 * sn) * g; }
    }
}
// how much of a pane at p is covered: little where the wiper goes, a rim of dirt at the end of its way
inline float lifePane(float dust, const std::vector<Wipe>& wipes, V3 p, bool rear) {
    float clean = 0, rim = 0; bool any = false; for (const Wipe& w : wipes) { if ((w.part > .5f) != rear) continue; any = true; const V3 q = p - V3{w.pivot[0], w.pivot[1], w.pivot[2]}, ax{w.axis[0], w.axis[1], w.axis[2]}, rx{w.ref[0], w.ref[1], w.ref[2]}, ry = cross(ax, rx); const float X = dot(q, rx), Y = dot(q, ry), r = std::sqrt(X * X + Y * Y); float a = std::atan2(Y, X); const float t = sat((r - w.r0) / std::max(1e-4f, w.r1 - w.r0)), b = w.a0 + (w.a1 - w.a0) * t, way = w.open < 0 ? -1.f : 1.f; float d = (a - b) * way; while (d > kPi) d -= 2 * kPi; while (d < -.4f) d += 2 * kPi; const float open = std::fabs(w.open), in = std::min({r - w.r0, w.r1 - r, d * r, (open - d) * r}); clean = std::max(clean, lifeRamp(-.0015f, .0025f, in)); rim = std::max(rim, std::exp(-std::fabs(in + .004f) / .0045f) * (d > -.05f && d < open + .05f ? 1.f : 0.f)); }
    const float cloud = .5f * lifeGrit(p * 5.f) + .3f * lifeGrit(p * 19.f) + .2f * lifeGrit(p * 140.f), full = .13f * dust * (.45f + 1.1f * cloud) + .5f * lifeSpeck(p * 80.f, .10f * dust, .16f), wiped = .010f * dust * (.3f + 1.4f * lifeGrit({p.x * 7, p.y * 90, p.z * 7})); (void)any; return sat(full * (1 - clean) + wiped * clean + .16f * dust * rim * (1 - clean));
}
}  // namespace vg::shade
