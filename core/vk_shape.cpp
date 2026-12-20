// vk_shape.cpp - region shaping field (see vk_shape.h for why it cannot fold)
#include "vk_shape.h"
#include "vehgen.h"
#include "vk_format.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace vg {

static void termEval(const ShapeTerm& t, float s, const float p[3], float d[3], float G[9]) {
    float ax = std::fabs(p[0]), sx = p[0] < 0 ? -1.f : 1.f;
    float w, gw[3] = {0, 0, 0};
    if (t.shape == S_BOX) {
        float dx, dy, dz;
        float wx = t.wx.eval(ax, &dx), wy = t.wy.eval(p[1], &dy), wz = t.wz.eval(p[2], &dz);
        w = wx * wy * wz;
        if (w == 0 && dx == 0 && dy == 0 && dz == 0) return;
        gw[0] = dx * sx * wy * wz; gw[1] = wx * dy * wz; gw[2] = wx * wy * dz;
    } else {
        float q[3] = {ax - t.c[0], p[1] - t.c[1], p[2] - t.c[2]};
        if (t.shape == S_RADIAL_YZ) q[0] = 0;
        float r = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
        if (r >= t.r1) return;
        Win f = fall(t.r0, t.r1);
        float dr; w = f.eval(r, &dr);
        if (r > 1e-6f) {
            gw[0] = dr * q[0] / r * sx; gw[1] = dr * q[1] / r; gw[2] = dr * q[2] / r;
            if (t.shape == S_RADIAL_YZ) gw[0] = 0;
        }
        // x window on radial terms (keeps them on the outside of the car)
        float dxw; float wx = t.wx.eval(ax, &dxw);
        gw[0] = gw[0] * wx + w * dxw * sx; gw[1] *= wx; gw[2] *= wx; w *= wx;
    }
    float A = s * t.amp;
    switch (t.kind) {
    case K_MOVE:
        d[t.axis] += A * w;
        for (int j = 0; j < 3; ++j) G[t.axis * 3 + j] += A * gw[j];
        break;
    case K_SCALEX: {   // dx = A * x / hw * w
        float f = p[0] / t.hw;
        d[0] += A * f * w;
        G[0] += A * (w / t.hw + f * gw[0]); G[1] += A * f * gw[1]; G[2] += A * f * gw[2];
        break;
    }
    case K_OUTX:       // dx = A * sign(x) * w (the x window keeps it away from the centre line)
        d[0] += A * sx * w;
        for (int j = 0; j < 3; ++j) G[j] += A * sx * gw[j];
        break;
    case K_SHEAR: {    // d_axis = A * (y - y0) / ys * w
        float f = (p[1] - t.y0) / t.ys;
        d[t.axis] += A * f * w;
        G[t.axis * 3 + 0] += A * f * gw[0];
        G[t.axis * 3 + 1] += A * (w / t.ys + f * gw[1]);
        G[t.axis * 3 + 2] += A * f * gw[2];
        break;
    }
    case K_SCALEC: {   // scale about the (mirrored) centre: d = A * (p - c) * w, x and y only
        float q[2] = {(ax - t.c[0]) * sx, p[1] - t.c[1]};
        for (int i = 0; i < 2; ++i) {
            d[i] += A * q[i] * w;
            for (int j = 0; j < 3; ++j) G[i * 3 + j] += A * q[i] * gw[j];
            G[i * 3 + i] += A * w;
        }
        break;
    }
    }
}

// The terms of one body, built from its landmarks. Amplitudes are the travel at
// slider +-1 before the combined-stretch limit.
static void buildTerms(const ShapeBody& b, std::vector<ShapeTerm>& T) {
    const float* A = b.anchors;
    float zN = A[A_NOSE_Z], zT = A[A_TAIL_Z], zF = b.hubs[0][2], zR = b.hubs[2][2];
    float aF = A[A_ARCH_F], aR = A[A_ARCH_R], belt = A[A_BELT_Y], roof = A[A_ROOF_Y], hw = A[A_HALF_W], gr = A[A_GROUND];
    float wsBZ = A[A_WS_BOT_Z], wsBY = A[A_WS_BOT_Y], wsTZ = A[A_WS_TOP_Z], wsTY = A[A_WS_TOP_Y];
    float rwTZ = A[A_RW_TOP_Z], rwBZ = A[A_RW_BOT_Z], rwBY = A[A_RW_BOT_Y];
    float hood = A[A_HOOD_Y], deck = A[A_DECK_Y];
    float roofMid = 0.5f * (wsTZ + rwTZ);
    float frontZone = zF + aF, rearZone = zR - aR;   // ahead of the front arch / behind the rear arch
    auto add = [&](int param, Kind k, int axis, float amp, Win wx, Win wy, Win wz) {
        ShapeTerm t{}; t.param = param; t.kind = k; t.axis = axis; t.amp = amp; t.shape = S_BOX;
        t.wx = wx; t.wy = wy; t.wz = wz; t.hw = hw; t.y0 = 0; t.ys = 1;
        T.push_back(t);
        return &T.back();
    };
    Win all;
    // --- nose
    add(P_NOSE_H, K_MOVE, 1, 0.05f, all, rise(gr + 0.12f, hood), rise(zF, frontZone + 0.15f));
    add(P_NOSE_W, K_SCALEX, 0, 0.06f, all, all, rise(zF, frontZone + 0.15f));
    { auto* t = add(P_NOSE_RAKE, K_SHEAR, 2, -0.07f, all, fall(hood, belt + 0.05f), rise(frontZone, frontZone + 0.25f));
      t->y0 = gr; t->ys = std::max(0.2f, hood - gr); }
    // --- hood
    add(P_HOOD_H, K_MOVE, 1, 0.05f, fall(hw * 0.55f, hw * 0.85f), rise(belt - 0.30f, hood - 0.02f), rise(wsBZ - 0.05f, wsBZ + 0.20f));
    add(P_HOOD_DOME, K_MOVE, 1, 0.03f, fall(0.12f, hw * 0.45f), rise(hood - 0.16f, hood - 0.03f),
        band(wsBZ + 0.05f, wsBZ + 0.30f, zN - 0.45f, zN - 0.15f));
    // --- greenhouse
    { auto* t = add(P_WS_RAKE, K_SHEAR, 2, -0.12f, all, rise(wsBY - 0.02f, wsBY + 0.06f), rise(roofMid, wsTZ));
      t->y0 = wsBY; t->ys = std::max(0.2f, wsTY - wsBY); }
    { auto* t = add(P_RW_RAKE, K_SHEAR, 2, -0.15f, all, rise(rwBY - 0.02f, rwBY + 0.06f), fall(rwTZ, roofMid));
      t->y0 = rwBY; t->ys = std::max(0.2f, roof - rwBY); }
    add(P_ROOF_CROWN, K_MOVE, 1, 0.035f, fall(hw * 0.15f, hw * 0.65f), rise(belt + 0.12f, roof - 0.06f),
        band(rwTZ - 0.05f, rwTZ + 0.15f, wsTZ - 0.15f, wsTZ + 0.05f));
    add(P_TUMBLE, K_SCALEX, 0, -0.08f, all, rise(belt, roof), band(rwBZ - 0.15f, rwBZ + 0.05f, wsBZ - 0.05f, wsBZ + 0.15f));
    // --- sides
    float mid = 0.5f * (gr + belt);
    add(P_SHOULDER, K_OUTX, 0, 0.035f, rise(hw * 0.55f, hw * 0.80f), band(belt - 0.30f, belt - 0.12f, belt - 0.05f, belt + 0.03f),
        band(zT + 0.15f, zT + 0.40f, zN - 0.40f, zN - 0.15f));
    add(P_SCULPT, K_OUTX, 0, -0.03f, rise(hw * 0.55f, hw * 0.80f), band(gr + 0.15f, mid - 0.04f, mid + 0.04f, belt - 0.12f),
        band(zR + aR, zR + aR + 0.20f, zF - aF - 0.20f, zF - aF));
    add(P_SILL, K_MOVE, 1, 0.03f, rise(hw * 0.50f, hw * 0.75f), fall(gr + 0.12f, gr + 0.34f),
        band(zR + aR, zR + aR + 0.15f, zF - aF - 0.15f, zF - aF));
    // --- fenders: outward around each arch, outside of the tyre radius
    for (int a = 0; a < 2; ++a) {
        ShapeTerm t{}; t.param = a ? P_FLARE_R : P_FLARE_F; t.kind = K_OUTX; t.amp = 0.04f; t.shape = S_RADIAL_YZ;
        t.c[0] = 0; t.c[1] = b.hubs[a * 2][1]; t.c[2] = b.hubs[a * 2][2];
        t.r0 = b.tyreR[a] + 0.10f; t.r1 = b.tyreR[a] + 0.32f;
        t.wx = rise(hw - 0.42f, hw - 0.22f);
        T.push_back(t);
    }
    // --- rear
    add(P_DECK_H, K_MOVE, 1, 0.05f, all, rise(belt - 0.30f, deck - 0.02f), fall(rwBZ - 0.15f, rwBZ + 0.05f));
    add(P_TAIL_W, K_SCALEX, 0, 0.06f, all, all, fall(rearZone - 0.15f, zR));
    { auto* t = add(P_TAIL_RAKE, K_SHEAR, 2, 0.07f, all, fall(deck, std::max(deck + 0.15f, belt + 0.05f)), fall(rearZone - 0.25f, rearZone));
      t->y0 = gr; t->ys = std::max(0.2f, deck - gr); }
    add(P_TAIL_LIFT, K_MOVE, 1, 0.05f, all, rise(gr + 0.12f, deck), fall(rearZone - 0.15f, zR));
    // --- lamps: around the left lamp centre, mirrored to the right
    for (int r = 0; r < 2; ++r) {
        float c[3] = {A[r ? A_LAMP_R_X : A_LAMP_F_X], A[r ? A_LAMP_R_Y : A_LAMP_F_Y], A[r ? A_LAMP_R_Z : A_LAMP_F_Z]};
        if (c[0] <= 0) continue;   // no lamps found
        ShapeTerm t{}; t.shape = S_RADIAL_3D; std::memcpy(t.c, c, sizeof(c)); t.r0 = 0.10f; t.r1 = 0.34f;
        t.wx = rise(0.02f, 0.10f);
        t.param = r ? P_TAILL_Y : P_HEAD_Y; t.kind = K_MOVE; t.axis = 1; t.amp = 0.03f; T.push_back(t);
        t.param = r ? P_TAILL_SIZE : P_HEAD_SIZE; t.kind = K_SCALEC; t.amp = 0.22f; T.push_back(t);
    }
}

// rigid zone around the tyres: 0 inside, 1 away from them (only on the outer part of the car)
static float wheelMask(const ShapeBody& b, const float p[3], float g[3]) {
    float m = 1; g[0] = g[1] = g[2] = 0;
    float hw = b.anchors[A_HALF_W], ax = std::fabs(p[0]), sx = p[0] < 0 ? -1.f : 1.f;
    for (int a = 0; a < 2; ++a) {
        float qy = p[1] - b.hubs[a * 2][1], qz = p[2] - b.hubs[a * 2][2];
        float r = std::sqrt(qy * qy + qz * qz);
        Win fr = rise(b.tyreR[a] + 0.012f, b.tyreR[a] + 0.14f);
        Win fx = rise(hw - b.tyreW[a] - 0.40f, hw - b.tyreW[a] - 0.25f);
        float dr, dxw; float wr = fr.eval(r, &dr), wxv = fx.eval(ax, &dxw);
        float k = 1 - wxv * (1 - wr);   // 1 - (inside x zone) * (inside radius)
        float gk[3] = {-dxw * sx * (1 - wr), 0, 0};
        if (r > 1e-6f) { gk[1] = wxv * dr * qy / r; gk[2] = wxv * dr * qz / r; }
        for (int j = 0; j < 3; ++j) g[j] = g[j] * k + m * gk[j];
        m *= k;
    }
    return m;
}

static const float kMaxStretch = 0.7f;    // all sliders together
static const float kSliderStretch = 0.45f; // one slider at full travel
static const float kMaxGain = 3.5f;        // travel at most 3.5x the base amplitude

static std::vector<ShapeTerm>& termsFor(const ShapeBody& b, std::vector<ShapeTerm>& store) {
    store.clear(); buildTerms(b, store); return store;
}

// grid over the left half of the body (the field is mirrored)
template <class F> static void gridMax(const ShapeBody& b, F f, float* out) {
    const float* A = b.anchors;
    float lo[3] = {0, A[A_GROUND] - 0.05f, A[A_TAIL_Z] - 0.05f}, hi[3] = {A[A_HALF_W] + 0.05f, A[A_ROOF_Y] + 0.05f, A[A_NOSE_Z] + 0.05f};
    const int NX = 24, NY = 36, NZ = 110;
    float m = 0;
    for (int ix = 0; ix < NX; ++ix) for (int iy = 0; iy < NY; ++iy) for (int iz = 0; iz < NZ; ++iz) {
        float p[3] = {lo[0] + (hi[0] - lo[0]) * ix / (NX - 1), lo[1] + (hi[1] - lo[1]) * iy / (NY - 1), lo[2] + (hi[2] - lo[2]) * iz / (NZ - 1)};
        m = std::max(m, f(p));
    }
    *out = m;
}

std::vector<float> ShapeField::measure(const ShapeBody& b) {
    std::vector<ShapeTerm> T; termsFor(b, T);
    std::vector<float> L(2 * P_REGION_COUNT, 0.f);   // [0, n): stretch, [n, 2n): largest displacement (m)
    const float* A = b.anchors;
    float lo[3] = {0, A[A_GROUND] - 0.05f, A[A_TAIL_Z] - 0.05f}, hi[3] = {A[A_HALF_W] + 0.05f, A[A_ROOF_Y] + 0.05f, A[A_NOSE_Z] + 0.05f};
    const int NX = 24, NY = 36, NZ = 110;
    for (int ix = 0; ix < NX; ++ix) for (int iy = 0; iy < NY; ++iy) for (int iz = 0; iz < NZ; ++iz) {
        float p[3] = {lo[0] + (hi[0] - lo[0]) * ix / (NX - 1), lo[1] + (hi[1] - lo[1]) * iy / (NY - 1), lo[2] + (hi[2] - lo[2]) * iz / (NZ - 1)};
        float gm[3]; float m = wheelMask(b, p, gm);
        for (auto& t : T) {
            float d[3] = {0, 0, 0}, G[9] = {0};
            termEval(t, 1.f, p, d, G);
            // with the mask: G' = m G + d gm^T
            float f = 0;
            for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { float g = m * G[i * 3 + j] + d[i] * gm[j]; f += g * g; }
            int k = t.param - P_REGION_FIRST;
            L[k] = std::max(L[k], std::sqrt(f));   // Frobenius norm >= spectral norm
            L[P_REGION_COUNT + k] = std::max(L[P_REGION_COUNT + k], m * std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
        }
    }
    return L;
}

void ShapeField::build(const ShapeBody& b, const float* values, const std::vector<float>* measured) {
    bodyCopy_ = b; body_ = &bodyCopy_;
    active_.clear(); scale_ = 1; stretch_ = 0; raw_ = 0;
    static thread_local std::vector<ShapeTerm> T;
    termsFor(b, T);
    bool any = false;
    for (int i = 0; i < P_REGION_COUNT; ++i) if (std::fabs(values[i]) > 1e-4f) any = true;
    if (!any) return;
    std::vector<float> L = measured ? *measured : measure(b);
    // full travel of each slider: as far as its own stretch reaches kSliderStretch, at most kMaxGain x
    float gain[P_REGION_COUNT];
    for (int i = 0; i < P_REGION_COUNT; ++i) gain[i] = L[i] > 1e-6f ? std::min(kMaxGain, kSliderStretch / L[i]) : kMaxGain;
    terms_ = T;
    for (size_t k = 0; k < terms_.size(); ++k) {
        int i = terms_[k].param - P_REGION_FIRST;
        float s = values[i] * gain[i];
        if (std::fabs(s) > 1e-5f) {
            Active a{int(k), s, {-INF, -INF, -INF}, {INF, INF, INF}};
            const ShapeTerm& t = terms_[k];
            auto lim = [&](const Win& w, int ax) {
                if (w.a1 > -INF * 0.5f) a.lo[ax] = std::max(a.lo[ax], w.a0);
                if (w.b1 < INF * 0.5f) a.hi[ax] = std::min(a.hi[ax], w.b0);
            };
            lim(t.wx, 0);
            if (t.shape == S_BOX) { lim(t.wy, 1); lim(t.wz, 2); }
            else {
                for (int c = 1; c < 3; ++c) { a.lo[c] = std::max(a.lo[c], t.c[c] - t.r1); a.hi[c] = std::min(a.hi[c], t.c[c] + t.r1); }
                if (t.shape == S_RADIAL_3D) { a.lo[0] = std::max(a.lo[0], t.c[0] - t.r1); a.hi[0] = std::min(a.hi[0], t.c[0] + t.r1); }
            }
            active_.push_back(a);
        }
    }
    // combined stretch of this combination, measured on the same grid as measure() (sliders in
    // different places do not add up; sliders acting on the same place do)
    float raw = 0;
    gridMax(b, [&](const float p[3]) {
        float d[3], G[9];
        eval(p, d, G);
        float f = 0; for (float g : G) f += g * g;
        return std::sqrt(f);
    }, &raw);
    raw_ = raw;
    scale_ = raw > kMaxStretch ? kMaxStretch / raw : 1.f;
    stretch_ = raw * scale_;
    for (auto& a : active_) a.s *= scale_;
}

void ShapeField::eval(const float p[3], float d[3], float G[9]) const {
    for (int i = 0; i < 3; ++i) d[i] = 0;
    for (int i = 0; i < 9; ++i) G[i] = 0;
    if (active_.empty()) return;
    float ax = std::fabs(p[0]);
    bool any = false;
    for (auto& a : active_) {
        if (ax < a.lo[0] || ax > a.hi[0] || p[1] < a.lo[1] || p[1] > a.hi[1] || p[2] < a.lo[2] || p[2] > a.hi[2]) continue;
        termEval(terms_[a.term], a.s, p, d, G);
        any = true;
    }
    if (!any) return;
    float gm[3]; float m = wheelMask(*body_, p, gm);
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) G[i * 3 + j] = m * G[i * 3 + j] + d[i] * gm[j];
    for (int i = 0; i < 3; ++i) d[i] *= m;
}

static bool invT(const float G[9], float M[9]) {   // M = (I + G)^-T
    float J[9]; for (int i = 0; i < 9; ++i) J[i] = G[i] + ((i % 4) == 0 ? 1.f : 0.f);
    float det = J[0] * (J[4] * J[8] - J[5] * J[7]) - J[1] * (J[3] * J[8] - J[5] * J[6]) + J[2] * (J[3] * J[7] - J[4] * J[6]);
    if (std::fabs(det) < 1e-12f) return false;
    // inverse transpose = cofactor / det
    M[0] = (J[4] * J[8] - J[5] * J[7]) / det; M[1] = -(J[3] * J[8] - J[5] * J[6]) / det; M[2] = (J[3] * J[7] - J[4] * J[6]) / det;
    M[3] = -(J[1] * J[8] - J[2] * J[7]) / det; M[4] = (J[0] * J[8] - J[2] * J[6]) / det; M[5] = -(J[0] * J[7] - J[1] * J[6]) / det;
    M[6] = (J[1] * J[5] - J[2] * J[4]) / det; M[7] = -(J[0] * J[5] - J[2] * J[3]) / det; M[8] = (J[0] * J[4] - J[1] * J[3]) / det;
    return true;
}

void ShapeField::apply(float p[3], float n[3]) const {
    if (active_.empty()) return;
    float d[3], G[9];
    eval(p, d, G);
    if (n) {
        float M[9];
        if (invT(G, M)) {
            float m[3] = {M[0] * n[0] + M[1] * n[1] + M[2] * n[2], M[3] * n[0] + M[4] * n[1] + M[5] * n[2], M[6] * n[0] + M[7] * n[1] + M[8] * n[2]};
            float l = std::sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
            if (l > 1e-12f) for (int i = 0; i < 3; ++i) n[i] = m[i] / l;
        }
    }
    for (int i = 0; i < 3; ++i) p[i] += d[i];
}

void ShapeField::applyDir(const float p[3], float a[3]) const {
    if (active_.empty()) return;
    float d[3], G[9];
    eval(p, d, G);
    float m[3];
    for (int i = 0; i < 3; ++i) m[i] = a[i] + G[i * 3] * a[0] + G[i * 3 + 1] * a[1] + G[i * 3 + 2] * a[2];
    float l = std::sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
    if (l > 1e-12f) for (int i = 0; i < 3; ++i) a[i] = m[i] / l;
}

float ShapeField::travel(const std::vector<float>& L, int i) {
    float g = L[i] > 1e-6f ? std::min(kMaxGain, kSliderStretch / L[i]) : kMaxGain;
    return L[P_REGION_COUNT + i] * g;
}

// ------------------------------------------------------------------ regions
int shapeRegionAt(const ShapeBody& b, const float p[3]) {
    const float* A = b.anchors;
    float ax = std::fabs(p[0]), y = p[1], z = p[2];
    float hw = A[A_HALF_W], belt = A[A_BELT_Y], hood = A[A_HOOD_Y];
    float zF = b.hubs[0][2], zR = b.hubs[2][2];
    // lamps
    for (int r = 0; r < 2; ++r) {
        float c[3] = {A[r ? A_LAMP_R_X : A_LAMP_F_X], A[r ? A_LAMP_R_Y : A_LAMP_F_Y], A[r ? A_LAMP_R_Z : A_LAMP_F_Z]};
        if (c[0] <= 0) continue;
        float q[3] = {ax - c[0], y - c[1], z - c[2]};
        if (q[0] * q[0] + q[1] * q[1] + q[2] * q[2] < 0.16f * 0.16f) return r ? RG_TAILLAMPS : RG_HEADLAMPS;
    }
    if (y > belt - 0.02f) {
        if (z < A[A_RW_TOP_Z] + 0.05f && z > A[A_TAIL_Z] + 0.05f && y > A[A_RW_BOT_Y] - 0.02f && ax < hw * 0.8f && z < zR + 0.2f) return RG_REAR_GLASS;
        if (z > A[A_WS_BOT_Z] - 0.05f && y < A[A_WS_BOT_Y] + 0.03f) return RG_HOOD;
        return RG_GREENHOUSE;
    }
    // fenders: around the arches on the outside
    for (int a = 0; a < 2; ++a) {
        float qy = y - b.hubs[a * 2][1], qz = z - b.hubs[a * 2][2];
        if (ax > hw - 0.38f && std::sqrt(qy * qy + qz * qz) < b.tyreR[a] + 0.30f) return a ? RG_FENDER_R : RG_FENDER_F;
    }
    if (z > A[A_ARCH_F] + zF) {
        if (y > hood - 0.15f && z < A[A_NOSE_Z] - 0.10f && ax < hw * 0.85f) return RG_HOOD;
        return RG_NOSE;
    }
    if (z > A[A_WS_BOT_Z] && y > hood - 0.15f && ax < hw * 0.85f) return RG_HOOD;
    if (z < zR - A[A_ARCH_R]) return RG_TAIL;
    if (y > A[A_DECK_Y] - 0.12f && z < A[A_RW_BOT_Z] + 0.05f && ax < hw * 0.85f) return RG_TAIL;
    return RG_SIDES;
}

}  // namespace vg

// ------------------------------------------------------------------ region tables (vehgen.h)
#include "vehgen.h"
namespace vg {
static const char* kRegionNames[RG_COUNT] = {"Burun", "Kaput", "Farlar", "Ön cam ve tavan", "Arka cam", "Yanlar",
                                             "Ön çamurluk", "Arka çamurluk", "Bagaj ve kuyruk", "Stoplar", "Tekerlekler", "İç mekân"};
static const int kRgNose[] = {P_NOSE_H, P_NOSE_W, P_NOSE_RAKE, P_FRONT_OH};
static const int kRgHood[] = {P_HOOD_H, P_HOOD_DOME};
static const int kRgHead[] = {P_HEAD_Y, P_HEAD_SIZE};
static const int kRgGreen[] = {P_WS_RAKE, P_ROOF_CROWN, P_TUMBLE, P_ROOF, P_GLASS_TINT};
static const int kRgRearGl[] = {P_RW_RAKE, P_TUMBLE, P_ROOF};
static const int kRgSides[] = {P_SHOULDER, P_SCULPT, P_SILL, P_WHEELBASE, P_WIDTH, P_RIDE};
static const int kRgFenF[] = {P_FLARE_F, P_TRACK};
static const int kRgFenR[] = {P_FLARE_R, P_TRACK};
static const int kRgTail[] = {P_DECK_H, P_TAIL_W, P_TAIL_RAKE, P_TAIL_LIFT, P_REAR_OH};
static const int kRgTailL[] = {P_TAILL_Y, P_TAILL_SIZE};
static const int kRgWheels[] = {P_WHEEL, P_WHEEL_SIZE, P_TRACK, P_RIDE, P_RIM_COLOR, P_CALIPER};
static const int kRgInt[] = {P_INTERIOR};
#define RL(a) {a, int(sizeof(a) / sizeof(a[0]))}
static const struct { const int* p; int n; } kRegionParams[RG_COUNT] = {
    RL(kRgNose), RL(kRgHood), RL(kRgHead), RL(kRgGreen), RL(kRgRearGl), RL(kRgSides),
    RL(kRgFenF), RL(kRgFenR), RL(kRgTail), RL(kRgTailL), RL(kRgWheels), RL(kRgInt)};
#undef RL

const char* regionName(int r) { return (r >= 0 && r < RG_COUNT) ? kRegionNames[r] : ""; }
const int* regionParams(int r, int* n) {
    if (r < 0 || r >= RG_COUNT) { *n = 0; return nullptr; }
    *n = kRegionParams[r].n; return kRegionParams[r].p;
}
int paramRegion(int param) {
    for (int r = 0; r < RG_COUNT; ++r)
        for (int i = 0; i < kRegionParams[r].n; ++i) if (kRegionParams[r].p[i] == param) return r;
    return -1;
}
void markRegion(VehicleMesh& m, int r) {
    auto mark = [&](std::vector<Part>& parts) {
        for (auto& p : parts) for (auto& v : p.verts) v.uv[0] = (int(v.uv[1] + 0.5f) == r) ? 1.f : 0.f;
    };
    mark(m.parts); mark(m.wheel); mark(m.wheelRear);
}
}  // namespace vg
