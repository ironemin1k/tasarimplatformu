// vg_body.cpp - body surface: lofted cross-sections + implicit region clipping
#include "vg_body.h"
#include <cstdio>
#include <algorithm>
#include <unordered_map>

namespace vg {

Layout computeLayout(const Spec& s) {
    Layout L{};
    L.L = s.get(P_LENGTH); L.W = s.get(P_WIDTH); L.H = s.get(P_HEIGHT);
    L.hw = L.W * 0.5f; L.gc = s.get(P_CLEARANCE);
    L.WB = L.L * s.get(P_WHEELBASE);
    float over = L.L - L.WB;
    L.xN = L.L * 0.5f; L.xT = -L.L * 0.5f;
    L.xF = L.xN - over * s.get(P_AXLE_SHIFT);
    L.xR = L.xF - L.WB;
    L.rimR = s.get(P_RIM_IN) * 0.0254f * 0.5f;
    L.tireW = s.get(P_TIRE_W);
    L.sidewall = L.tireW * s.get(P_TIRE_ASPECT);
    L.Rw = L.rimR + L.sidewall;
    L.zW = L.Rw - 0.006f;
    L.yW = std::min(L.W * s.get(P_TRACK) * 0.5f, L.hw + s.get(P_FLARE) * 0.45f - L.tireW * 0.5f - 0.03f);
    L.Ra = L.Rw + 0.028f;
    L.capF = s.get(P_NOSE_ROUND); L.capR = s.get(P_TAIL_ROUND);
    L.nF = s.get(P_NOSE_SHAPE); L.nR = s.get(P_TAIL_SHAPE);
    L.rise = s.get(P_BELT_RISE);
    L.zBelt0 = std::max(L.H * s.get(P_BELT), L.zW + L.Ra + 0.07f);
    L.zBelt0 = std::min(L.zBelt0, L.H - 0.22f);
    L.fourDoor = s.geti(P_DOORS) == 1;
    L.hatch = s.get(P_RW_ANGLE) > 45.f;

    L.xHF = L.xN - L.capF;
    L.zHoodF = lerp(L.zW + 0.06f, L.zBelt(L.xN) + 0.02f, s.get(P_NOSE_H));
    L.xC = L.xN - s.get(P_HOOD_LEN) * L.L;
    {   // the hood must clear the front tyre: raise the nose line if the axle sits under it
        float need = L.zW + 0.16f;   // engine / crash structure clearance at the centre line (fenders cover the tyres)
        float zc = L.zBelt(L.xC) + 0.012f;
        if (L.xF < L.xHF && L.xF > L.xC) {
            float t = (L.xHF - L.xF) / std::max(0.05f, L.xHF - L.xC);
            float zAt = lerp(L.zHoodF, zc, t);
            if (zAt < need) L.zHoodF += (need - zAt) / std::max(0.2f, 1 - t);
        } else if (L.xF >= L.xHF) L.zHoodF = std::max(L.zHoodF, need);
        L.zHoodF = std::min(L.zHoodF, zc + 0.02f);
    }
    L.zCowl = L.zBelt(L.xC) + 0.012f;
    if (L.zCowl < L.zHoodF) L.zCowl = L.zHoodF + 0.01f;
    float ws = deg(s.get(P_WS_ANGLE));
    float runWS = (L.H - L.zCowl) / std::tan(ws);
    float roofLen = s.get(P_ROOF_LEN) * L.L;
    L.zRR = L.H - s.get(P_ROOF_DROP);
    float rw = deg(s.get(P_RW_ANGLE));
    float deckH = s.get(P_DECK_H);
    float deckLen = s.get(P_DECK_LEN) * L.L;
    // fit the chain cowl -> roof -> rear window -> deck into the available length
    for (int it = 0; it < 3; ++it) {
        L.xRF = L.xC - runWS;
        L.xRR = L.xRF - roofLen;
        L.zDeck = L.zBelt(L.xRR - 0.3f) + deckH;
        float runRW = std::max(0.f, L.zRR - L.zDeck) / std::tan(rw);
        L.xDK = L.xRR - runRW;
        L.zDeck = L.zBelt(L.xDK) + deckH;
        runRW = std::max(0.f, L.zRR - L.zDeck) / std::tan(rw);
        L.xDK = L.xRR - runRW;
        L.xTT = L.xDK - deckLen;
        float limit = L.xT + L.capR * 0.55f;
        if (L.xTT >= limit) break;
        float need = limit - L.xTT;
        float total = runWS + roofLen + runRW + deckLen;
        float k = std::max(0.35f, (total - need) / total);
        runWS *= k; roofLen *= k; deckLen *= k;
        rw = std::atan(std::max(0.f, L.zRR - L.zDeck) / std::max(0.05f, runRW * k));
    }
    L.xTT = std::max(L.xTT, L.xT + L.capR * 0.55f);
    L.zTail = L.zDeck;
    L.zBotN = L.gc + 0.045f + 0.12f * L.capF;
    if (s.geti(P_SPLITTER) > 0) L.zBotN = L.gc + 0.02f;
    L.zBotT = L.gc + 0.09f + 0.06f * s.get(P_DIFFUSER);
    L.zcF = lerp(L.zBotN, L.zHoodF, 0.42f);
    L.zcR = lerp(L.zBotT, L.zTail, 0.48f);
    return L;
}

float Profile::at(const std::vector<float>& a, float x) const {
    float f = (x - x0) / dx;
    if (f <= 0) return a[0];
    if (f >= n - 1) return a[n - 1];
    int i = int(f); float t = f - i;
    return lerp(a[i], a[i + 1], t);
}

// ------------------------------------------------------------------ section
namespace {
struct Station {
    float x, zt, zb, w, cw, zBl, zSide, wsh, wg, nA, nB, nC, tumble, ledgeFrac, vy0 = 0, vy1 = 1;
};
constexpr float SA = 0.30f, SB = 0.48f, QR = 0.5f;

struct SecPt { float y, z; int seg; float q; };

SecPt sectionPoint(const Station& st, float s) {
    SecPt r{};
    if (s <= SA) {
        float t = s / SA;
        float th = -PI * 0.5f + t * PI * 0.5f;
        float c = std::fabs(std::cos(th)), sn = std::fabs(std::sin(th));
        r.y = st.w * std::pow(c, 2.f / st.nA);
        r.z = st.zSide - (st.zSide - st.zb) * std::pow(sn, 2.f / st.nA);
        r.seg = 0; r.q = -1;
    } else if (s <= SB) {
        float t = (s - SA) / (SB - SA);
        float th = t * PI * 0.5f;
        float c = std::cos(th), sn = std::sin(th);
        r.y = st.wsh + (st.w - st.wsh) * std::pow(std::max(c, 0.f), 2.f / st.nB);
        r.z = st.zSide + (st.zBl - st.zSide) * std::pow(std::max(sn, 0.f), 2.f / st.nB);
        r.seg = 1; r.q = -1;
    } else {
        float t = (s - SB) / (1 - SB);
        if (t < st.ledgeFrac) {
            float k = t / st.ledgeFrac;
            r.y = lerp(st.wsh, st.wg, k); r.z = st.zBl + 0.004f * k; r.seg = 2; r.q = 0;
        } else {
            float q = (t - st.ledgeFrac) / (1 - st.ledgeFrac);
            float th = q * PI * 0.5f;
            float c = std::pow(std::max(std::cos(th), 0.f), 2.f / st.nC);
            float sn = std::pow(std::max(std::sin(th), 0.f), 2.f / st.nC);
            float z0 = st.zBl + 0.004f * (st.ledgeFrac > 0 ? 1.f : 0.f);
            r.y = st.wg * c * (1 - st.tumble * sn * 0.55f);
            r.z = z0 + (st.zt - z0) * sn;
            if (st.zt < z0) {   // valley hood: keep a fender plateau over the tyre, slope down inboard
                float k = smoothstep(st.vy0, st.vy1, r.y);
                r.z = st.zt + (z0 - st.zt) * (k * 0.92f + 0.08f * (1 - sn));
            }
            r.seg = 2; r.q = q;
        }
    }
    return r;
}

float closure(float t, float n) { t = clamp01(t); return std::pow(std::max(0.f, 1 - std::pow(t, n)), 1.f / n); }

struct L2 { float ax, ay, bx, by, sg; };
L2 mkLine(float ax, float ay, float bx, float by, float ix, float iy) {
    L2 l{ax, ay, bx, by, 1};
    if (lineSide(ix, iy, ax, ay, bx, by) < 0) l.sg = -1;
    return l;
}
float ld(const L2& l, float x, float y) { return l.sg * lineSide(x, y, l.ax, l.ay, l.bx, l.by); }
} // namespace

bool BodyInfo::sidePoint(float x, float z, V3& p, V3& n) const {
    const Grid& g = grid;
    int best = -1; float bd = 1e9f;
    for (int i = 0; i < g.nu; ++i) { float d = std::fabs(g.at(i, 0).p.x - x); if (d < bd) { bd = d; best = i; } }
    if (best < 0) return false;
    // walk the section from bottom up while it is the outer side (seg 0 outer part, seg1, seg2 side)
    float bestY = -1;
    for (int j = 0; j + 1 < g.nv; ++j) {
        const SV& a = g.at(best, j); const SV& b = g.at(best, j + 1);
        if ((a.p.z - z) * (b.p.z - z) <= 0 && std::fabs(b.p.z - a.p.z) > 1e-6f) {
            float t = (z - a.p.z) / (b.p.z - a.p.z);
            V3 pp = lerp(a.p, b.p, t);
            if (pp.y > bestY) { bestY = pp.y; p = pp; n = normalize(lerp(a.n, b.n, t)); }
        }
    }
    return bestY > 0;
}
bool BodyInfo::topPoint(float x, float y, V3& p, V3& n) const {
    const Grid& g = grid;
    int best = -1; float bd = 1e9f;
    for (int i = 0; i < g.nu; ++i) { float d = std::fabs(g.at(i, 0).p.x - x); if (d < bd) { bd = d; best = i; } }
    if (best < 0) return false;
    float bz = -1e9f; bool ok = false;
    for (int j = 0; j + 1 < g.nv; ++j) {
        const SV& a = g.at(best, j); const SV& b = g.at(best, j + 1);
        if ((a.p.y - y) * (b.p.y - y) <= 0 && std::fabs(b.p.y - a.p.y) > 1e-6f) {
            float t = (y - a.p.y) / (b.p.y - a.p.y);
            V3 pp = lerp(a.p, b.p, t);
            if (pp.z > bz) { bz = pp.z; p = pp; n = normalize(lerp(a.n, b.n, t)); ok = true; }
        }
    }
    return ok;
}

// ------------------------------------------------------------------ build
void buildBody(Builder& B, const Spec& s, const Layout& L, int lod, BodyInfo& info) {
    // ---------------- longitudinal profile
    Profile& P = info.prof;
    P.n = 1600; P.x0 = L.xT; P.dx = (L.xN - L.xT) / (P.n - 1);
    std::vector<float> ztl(P.n), sig(P.n);
    struct K { float x, z, sg; };
    float roofSig = lerp(0.20f, 0.08f, (s.get(P_ROOF_BOX) - 2.f) / 4.f);
    std::vector<K> keys = {
        {L.xN, L.zHoodF, 0.03f}, {L.xHF, L.zHoodF, 0.05f}, {L.xC, L.zCowl, 0.06f},
        {L.xRF, L.H, roofSig}, {L.xRR, L.zRR, roofSig * 1.25f}, {L.xDK, L.zDeck, L.hatch ? 0.05f : 0.07f},
        {L.xTT, L.zTail, 0.04f}, {L.xT, L.zTail - 0.01f, 0.03f}};
    if (s.geti(P_SPOILER) == 2) keys[6].z += 0.03f;  // ducktail kick
    auto keyLin = [&](float x, bool sigma) {
        if (x >= keys[0].x) return sigma ? keys[0].sg : keys[0].z;
        for (size_t k = 0; k + 1 < keys.size(); ++k)
            if (x <= keys[k].x && x >= keys[k + 1].x) {
                float t = (keys[k].x - x) / std::max(1e-6f, keys[k].x - keys[k + 1].x);
                if (sigma) {  // sigma follows the nearer key
                    return t < 0.5f ? keys[k].sg : keys[k + 1].sg;
                }
                return lerp(keys[k].z, keys[k + 1].z, t);
            }
        return sigma ? keys.back().sg : keys.back().z;
    };
    for (int i = 0; i < P.n; ++i) { float x = P.x0 + i * P.dx; ztl[i] = keyLin(x, false); sig[i] = keyLin(x, true); }
    // smooth sigma itself so the kernel width changes gradually
    {
        std::vector<float> s2(P.n);
        int r = int(0.15f / P.dx);
        for (int i = 0; i < P.n; ++i) { float a = 0; int c = 0; for (int k = -r; k <= r; ++k) { int j = std::max(0, std::min(P.n - 1, i + k)); a += sig[j]; ++c; } s2[i] = a / c; }
        sig.swap(s2);
    }
    P.zt.assign(P.n, 0); P.zb.assign(P.n, 0); P.w.assign(P.n, 0); P.cw.assign(P.n, 0);
    for (int i = 0; i < P.n; ++i) {
        float sg = sig[i];
        int r = int(2.5f * sg / P.dx) + 1;
        float acc = 0, wsum = 0;
        for (int k = -r; k <= r; ++k) {
            int j = std::max(0, std::min(P.n - 1, i + k));
            float d = k * P.dx; float w = std::exp(-0.5f * d * d / (sg * sg));
            acc += ztl[j] * w; wsum += w;
        }
        P.zt[i] = acc / wsum;
    }
    // bottom, width, cabin weight, caps
    float flareF = 0;  // placeholder (flare is a local displacement below)
    (void)flareF;
    for (int i = 0; i < P.n; ++i) {
        float x = P.x0 + i * P.dx;
        float zb = L.gc;
        zb += (L.zBotN - L.gc) * smoothstep(L.xF + L.Ra * 0.3f, L.xN, x);
        zb += (L.zBotT - L.gc) * smoothstep(L.xR - L.Ra * 0.3f, L.xT, x);
        float w = L.hw * (1 - 0.025f * smoothstep(L.xF, L.xN, x) - 0.02f * smoothstep(L.xR, L.xT, x));
        float zt = P.zt[i];
        float cw = smoothstep(L.xC + 0.12f, L.xC - 0.02f, x) * smoothstep(L.xDK - 0.10f, L.xDK + 0.05f, x);
        if (L.hatch) cw = smoothstep(L.xC + 0.12f, L.xC - 0.02f, x) * smoothstep(L.xT, L.xT + 0.25f, x);
        if (x > L.xN - L.capF) {
            float t = (x - (L.xN - L.capF)) / L.capF;
            float cP = closure(t, L.nF), cV = closure(t, std::max(2.f, L.nF * 0.9f));
            w *= cP; zt = L.zcF + (zt - L.zcF) * cV; zb = L.zcF - (L.zcF - zb) * cV;
        }
        if (x < L.xT + L.capR) {
            float t = ((L.xT + L.capR) - x) / L.capR;
            float cP = closure(t, L.nR), cV = closure(t, std::max(2.f, L.nR * 0.9f));
            w *= cP; zt = L.zcR + (zt - L.zcR) * cV; zb = L.zcR - (L.zcR - zb) * cV;
        }
        P.zt[i] = zt; P.zb[i] = zb; P.w[i] = w; P.cw[i] = cw;
    }

    // ---------------- stations by arc measure
    static const int NU[4] = {300, 190, 120, 72}, NV[4] = {120, 78, 50, 30};
    int nu = NU[std::max(0, std::min(3, lod))], nv = NV[std::max(0, std::min(3, lod))];
    std::vector<float> cum(P.n, 0.f);
    for (int i = 1; i < P.n; ++i) {
        float dzt = P.zt[i] - P.zt[i - 1], dzb = P.zb[i] - P.zb[i - 1], dw = P.w[i] - P.w[i - 1];
        float curv = 0;
        if (i > 1) curv = std::fabs(P.zt[i] - 2 * P.zt[i - 1] + P.zt[i - 2]) / (P.dx);
        cum[i] = cum[i - 1] + std::sqrt(P.dx * P.dx + 1.6f * (dzt * dzt + dzb * dzb + dw * dw)) + curv * 0.04f;
    }
    std::vector<float> stx(nu);
    {
        int k = 0;
        for (int u = 0; u < nu; ++u) {
            float target = cum.back() * u / (nu - 1);
            while (k < P.n - 2 && cum[k + 1] < target) ++k;
            float t = (target - cum[k]) / std::max(1e-9f, cum[k + 1] - cum[k]);
            stx[u] = P.x0 + (k + clamp01(t)) * P.dx;
        }
        stx[0] = L.xT; stx[nu - 1] = L.xN;
    }

    // ---------------- section params
    float nSide = s.get(P_SIDE_BOX), nRoof = s.get(P_ROOF_BOX), tumble = s.get(P_TUMBLE);
    float shoulder = std::max(0.006f, s.get(P_SHOULDER));
    float flare = s.get(P_FLARE), crease = s.get(P_CREASE), creaseH = s.get(P_CREASE_H);
    float rocker = s.get(P_ROCKER), waist = s.get(P_WAIST), bulge = s.get(P_HOOD_BULGE);
    Grid& g = info.grid;
    g.resize(nu, nv);
    float leanF = lerp(0.42f, 0.10f, clamp01((L.nF - 2.f) / 6.f)) * (L.zcF < 0.6f ? 1.f : 0.6f);
    float leanR = lerp(0.22f, 0.04f, clamp01((L.nR - 2.f) / 6.f));
    for (int u = 0; u < nu; ++u) {
        float x = stx[u];
        Station st{};
        st.x = x; st.zt = P.at(P.zt, x); st.zb = P.at(P.zb, x); st.w = P.at(P.w, x); st.cw = P.at(P.cw, x);
        st.zBl = std::min(L.zBelt(x), st.zt - 0.03f);
        st.zBl = std::max(st.zBl, st.zb + 0.02f);
        if (st.zt - st.zBl < 0.012f) st.zBl = st.zt - 0.012f;
        {   // fenders rise over the tyres even when the hood centre is lower (sports car valley hood)
            float fx = std::exp(-std::pow((x - L.xF) / (L.Ra * 1.45f), 2.f)) * (x > L.xC ? 1.f : smoothstep(L.xC - 0.25f, L.xC, x));
            float fr = std::exp(-std::pow((x - L.xR) / (L.Ra * 1.45f), 2.f)) * (x < L.xDK ? 1.f : 0.f);
            float fenderZ = L.zW + L.Ra + 0.075f;
            float capK = smoothstep(L.xN, L.xN - L.capF * 0.8f, x) * smoothstep(L.xT, L.xT + L.capR * 0.8f, x);
            float want = lerp(st.zBl, std::max(st.zBl, fenderZ), std::max(fx, fr) * capK);
            st.zBl = std::max(st.zBl, std::min(want, L.zBelt(x) + 0.04f));
        }
        st.zSide = lerp(st.zb, st.zBl, 0.40f);
        st.vy0 = std::max(0.05f, L.yW - L.tireW * 0.5f - 0.16f); st.vy1 = std::max(st.vy0 + 0.05f, L.yW - L.tireW * 0.5f + 0.02f);
        float wFrac = L.hw > 0 ? st.w / L.hw : 0;
        st.wsh = std::max(0.f, st.w - shoulder * wFrac);
        st.wg = std::max(0.f, st.wsh - 0.018f * st.cw * wFrac);
        st.nA = nSide * 1.25f; st.nB = nSide; st.nC = lerp(2.2f, nRoof, st.cw);
        st.tumble = tumble * st.cw;
        st.ledgeFrac = 0.07f * st.cw;
        float zRE = (st.zBl + 0.004f) + (st.zt - st.zBl) * std::pow(std::sin(QR * PI * 0.5f), 2.f / st.nC);
        float arcC = (st.wg + (st.zt - st.zBl)) * 0.82f;
        float vacc = 0; V3 prev;
        for (int j = 0; j < nv; ++j) {
            float sp = float(j) / (nv - 1);
            SecPt sp3 = sectionPoint(st, sp);
            float y = sp3.y, z = sp3.z;
            float outer = (st.w > 1e-4f) ? std::pow(clamp01(y / st.w), 6.f) : 0.f;
            if (sp3.seg == 2) outer *= smoothstep(st.zBl + 0.02f, st.zBl - 0.01f, z);
            float capFade = smoothstep(L.xN - L.capF * 0.6f, L.xN - L.capF * 1.3f, x) * smoothstep(L.xT + L.capR * 0.6f, L.xT + L.capR * 1.3f, x);
            // fender flares
            for (int a = 0; a < 2; ++a) {
                float xa = a == 0 ? L.xF : L.xR;
                float d = std::sqrt((x - xa) * (x - xa) + (z - L.zW) * (z - L.zW));
                float band = std::exp(-std::pow((d - L.Ra - 0.02f) / (0.11f + flare * 1.2f), 2.f)) * (d > L.Ra - 0.03f ? 1.f : 0.6f);
                y += flare * band * outer * smoothstep(st.zBl + 0.02f, st.zBl - 0.08f, z);
            }
            // character crease
            float zcr = lerp(st.zb, st.zBl, creaseH);
            float dz = z - zcr;
            float ridge = dz >= 0 ? std::max(0.f, 1 - dz / 0.07f) : std::max(0.f, 1 + dz / 0.025f);
            y += crease * ridge * ridge * outer * capFade;
            // rocker + waist
            float zr = st.zb + 0.12f;
            float between = smoothstep(L.xR + L.Ra, L.xR + L.Ra + 0.2f, x) * smoothstep(L.xF - L.Ra, L.xF - L.Ra - 0.2f, x);
            y -= rocker * smoothstep(zr + 0.015f, zr - 0.02f, z) * between * outer;
            float xm = (L.xF + L.xR) * 0.5f;
            y -= waist * std::exp(-std::pow((x - xm) / (L.WB * 0.33f), 2.f)) * outer * smoothstep(st.zBl, st.zBl - 0.12f, z);
            // door scallop: a soft concave band below the character line catches a second highlight
            {
                float zt0 = zr + 0.06f, zt1 = zcr - 0.05f;
                if (zt1 > zt0 + 0.05f) {
                    float u2 = (z - zt0) / (zt1 - zt0);
                    float band = (u2 > 0 && u2 < 1) ? std::sin(u2 * PI) : 0.f;
                    float sc = 0.006f + flare * 0.25f;
                    y -= sc * band * band * between * outer;
                }
            }
            // hood bulge
            if (sp3.seg == 2 && st.cw < 0.5f)
                z += bulge * std::exp(-std::pow(y / 0.32f, 2.f)) * smoothstep(L.xC, L.xC + 0.25f, x) * smoothstep(L.xHF + 0.05f, L.xHF - 0.35f, x);
            float xv = x;
            if (x > L.xN - L.capF) {   // the front face leans back above the nose centre, the chin tucks under
                float tF = (x - (L.xN - L.capF)) / L.capF;
                xv -= leanF * (z - L.zcF) * smoothstep(0.f, 1.f, tF);
            }
            if (x < L.xT + L.capR) {
                float tR = ((L.xT + L.capR) - x) / L.capR;
                xv += leanR * (z - L.zcR) * smoothstep(0.f, 1.f, tR);
            }
            SV& v = g.at(u, j);
            v.p = V3(xv, std::max(0.f, y), z);
            if (j == 0 || j == nv - 1) v.p.y = 0;
            if (j > 0) vacc += length(v.p - prev);
            prev = v.p;
            v.a[A_S] = sp; v.a[A_Q] = sp3.q; v.a[A_ZBELT] = st.zBl; v.a[A_ZRE] = zRE; v.a[A_CAB] = st.cw;
            v.a[A_U] = x; v.a[A_V] = vacc; v.a[A_SEG] = float(sp3.seg); v.a[A_W] = st.w;
            v.a[A_X0] = sp3.q >= 0 ? (sp3.q - QR) * arcC : -1.f;  // signed arc distance from roof edge
        }
    }
    g.computeNormals(true, true);
    // orientation: side normals must point to +y
    {
        const SV& sv = g.at(nu / 2, int(nv * 0.4f));
        if (sv.n.y < 0) for (auto& v : g.v) v.n = -v.n;
    }

    // ---------------- feature geometry (shapes)
    ShapeSet S; S.grid = &g;
    const float gap = 0.0042f;
    int body = B.part("body", PK_STATIC, MIR_SAME);

    // wheel arches (positive inside the opening)
    float yIn = L.yW - L.tireW * 0.5f - 0.05f;
    auto archFn = [&](float xa) {
        return [=](const SV& v) {
            float d = std::sqrt((v.p.x - xa) * (v.p.x - xa) + (v.p.z - L.zW) * (v.p.z - L.zW));
            return std::min(L.Ra - d, v.p.y - yIn);
        };
    };
    int sArchF = S.add(archFn(L.xF)), sArchR = S.add(archFn(L.xR));

    // greenhouse lines (side view)
    float zREm = 0;  // roof edge height mid-cabin
    {
        float xm = 0.5f * (L.xRF + L.xRR);
        float ztm = P.at(P.zt, xm), zbl = std::min(L.zBelt(xm), ztm - 0.03f);
        zREm = zbl + (ztm - zbl) * std::pow(std::sin(QR * PI * 0.5f), 2.f / nRoof);
    }
    float zBlC = L.zBelt(L.xC);
    float pillarA = 0.055f, pillarC = s.get(P_PILLAR_C);
    float xIn = 0.5f * (L.xRF + L.xRR), zIn = 0.5f * (L.zBelt(xIn) + zREm);
    L2 lineA = mkLine(L.xC + 0.02f, zBlC, L.xRF - 0.02f, zREm, xIn, zIn);
    float xCtop = L.xRR + 0.04f + pillarC * 0.35f, xCbot = L.xDK + 0.04f + pillarC * 1.1f;
    if (L.hatch) { xCtop = L.xRR + 0.06f + pillarC * 0.6f; xCbot = std::max(L.xDK, L.xT + L.capR) + 0.05f + pillarC * 0.9f; }
    xCbot = std::min(xCbot, xIn - 0.1f); xCtop = std::min(xCtop, xIn - 0.05f);
    L2 lineC = mkLine(xCtop, zREm, xCbot, L.zBelt(xCbot), xIn, zIn);
    const float frameW = 0.022f;
    int sDLO = S.add([=](const SV& v) {
        if (v.a[A_SEG] < 2 || v.a[A_CAB] < 0.3f) return -1.f;
        float qside = -v.a[A_X0];  // >0 below the roof edge
        float f = std::min(v.p.z - (v.a[A_ZBELT] + 0.016f), qside - 0.03f);
        f = sminf(f, ld(lineA, v.p.x, v.p.z) - pillarA, 0.03f);
        f = sminf(f, ld(lineC, v.p.x, v.p.z), 0.05f);
        return f;
    });
    float xWS0 = L.xC + 0.0f;
    int sWS = S.add([=](const SV& v) {
        if (v.a[A_SEG] < 2) return -1.f;
        float f = std::min(v.a[A_X0] - 0.045f, (L.xRF + 0.02f) - v.p.x);
        f = sminf(f, v.p.x - (xWS0 - 0.01f), 0.04f);
        return f;
    });
    int sRW = S.add([=](const SV& v) {
        if (v.a[A_SEG] < 2) return -1.f;
        float top = (L.xRR - 0.03f) - v.p.x;
        float bot = L.hatch ? (v.p.z - (L.zDeck + 0.06f)) : (v.p.x - (L.xDK + 0.02f));
        float f = std::min(v.a[A_X0] - 0.06f - pillarC * 0.2f, top);
        return sminf(f, bot, 0.05f);
    });
    // B pillar
    float xDF = L.xF - L.Ra - 0.06f;
    float xRD = L.xR + L.Ra + 0.03f;
    float xB = L.fourDoor ? lerp(xDF, xRD, 0.52f) : 0.f;
    float xDR2 = std::max(xDF - 1.35f, std::max(xRD + 0.12f, xCbot - 0.05f));
    float pillarB = 0.07f;
    int sBP = S.add([=](const SV& v) {
        if (!L.fourDoor || v.a[A_SEG] < 2 || v.a[A_CAB] < 0.3f) return -1.f;
        float f = std::min(pillarB * 0.5f - std::fabs(v.p.x - xB), v.p.z - (v.a[A_ZBELT] + 0.004f));
        return std::min(f, -v.a[A_X0] + 0.004f);
    });
    // doors (positive inside)
    float zSill = L.gc + 0.11f;
    auto doorFn = [=](float x0, float x1) {
        return [=](const SV& v) {
            float side = std::min(x0 - v.p.x, v.p.x - x1);       // x1 < x0
            float frontAbove = ld(lineA, v.p.x, v.p.z) - pillarA + 0.012f;
            float fx = (v.p.z > v.a[A_ZBELT]) ? std::min(side, frontAbove) : side;
            float f = std::min(fx, v.p.z - zSill);
            float top = (v.a[A_SEG] >= 2) ? (-v.a[A_X0] - 0.008f) : 1.f;
            f = std::min(f, top);
            if (v.p.y < yIn + 0.05f) f = std::min(f, -0.01f);
            return sminf(f, 1e3f, 0.f);
        };
    };
    int sDoorF, sDoorR = -1;
    float doorF0 = xDF, doorF1 = L.fourDoor ? xB + pillarB * 0.5f - 0.004f : xDR2;
    float doorR0 = L.fourDoor ? xB - pillarB * 0.5f + 0.004f : 0, doorR1 = xRD;
    sDoorF = S.add(doorFn(doorF0, doorF1));
    if (L.fourDoor) sDoorR = S.add(doorFn(doorR0, doorR1));
    // hood
    float zHE = L.zHoodF - 0.05f;
    int sHood = S.add([=](const SV& v) {
        float wst = v.a[A_W];
        float f = std::min(v.p.x - (L.xC + 0.025f), v.p.z - zHE);
        f = sminf(f, wst * 0.86f - v.p.y, 0.05f);
        return f;
    });
    // trunk / tailgate
    float zTB = L.hatch ? (L.zBotT + 0.30f) : (L.zDeck - 0.16f);
    float xTF = L.hatch ? (L.xRR - 0.015f) : (L.xDK + 0.0f);
    int sTrunk = S.add([=](const SV& v) {
        float wst = v.a[A_W];
        float f = std::min(xTF - v.p.x, v.p.z - zTB);
        f = sminf(f, wst * (L.hatch ? 0.80f : 0.72f) - v.p.y, 0.05f);
        return f;
    });

    // ---- front lighting & openings, in "wrap" coordinates h = y + (xN - x)
    float headSize = s.get(P_HEAD_SIZE), slant = s.get(P_HEAD_SLANT);
    int headStyle = s.geti(P_HEAD_STYLE);
    float faceTop = P.at(P.zt, L.xN - L.capF * 0.75f);
    info.zFaceTop = faceTop; info.zFaceBot = L.zBotN;
    float hHead = L.hw * 0.72f, zHead = faceTop - 0.065f - 0.03f * headSize;
    auto hF = [=](const SV& v) { return v.p.y + (L.xN - v.p.x); };
    int sHead = S.add([=](const SV& v) {
        if (v.p.x < L.xF + L.Ra * 0.2f) return -1.f;
        float h = hF(v), z = v.p.z;
        float hl = 0.20f + 0.16f * headSize;
        float zz = z - (zHead + (h - hHead) * (0.10f + 0.35f * slant) * 0.6f);  // slant rises outward
        switch (headStyle) {
        case 0: return rboxIn(h, zz, hHead, 0, hl, 0.030f + 0.02f * headSize, 0.025f);
        case 1: return std::max(rboxIn(h, zz, hHead, 0, hl, 0.028f, 0.022f), rboxIn(h, zz, hHead + hl - 0.03f, -0.06f, 0.03f, 0.085f, 0.02f));
        case 2: { float r = 0.045f + 0.02f * headSize; float a = r - std::hypot(h - (hHead - r * 1.15f), zz); float b = r - std::hypot(h - (hHead + r * 1.15f), zz); return std::max(a, b); }
        case 3: return rboxIn(h, zz, hHead, -0.01f, hl * 0.85f, 0.055f + 0.03f * headSize, 0.02f);
        case 4: { float r = 0.075f + 0.03f * headSize; return r - std::hypot(h - hHead, zz + 0.01f); }
        default: return rboxIn(h, zz, hHead - 0.05f, 0.01f, hl + 0.05f, 0.012f, 0.008f);
        }
    });
    // DRL contour inside head lamp
    int grilleStyle = s.geti(P_GRILLE_STYLE);
    float gSize = s.get(P_GRILLE_SIZE);
    float gHalfW = L.hw * (0.32f + 0.30f * gSize), gHalfH = 0.06f + 0.10f * gSize;
    float zGr = lerp(L.zBotN + 0.08f, zHead - 0.04f, 0.45f);
    if (grilleStyle == 5) { gHalfW = L.hw * (0.26f + 0.18f * gSize); gHalfH = 0.10f + 0.10f * gSize; zGr = zHead - gHalfH * 0.75f; }
    zGr = std::max(zGr, L.zBotN + gHalfH + 0.06f);
    int sGrille = S.add([=](const SV& v) {
        if (v.p.x < L.xN - L.capF * 1.2f) return -1.f;
        float y = v.p.y, z = v.p.z;
        if (grilleStyle == 0) return rboxIn(y, z, 0, zGr - gHalfH * 0.6f, gHalfW * 0.8f, 0.018f, 0.01f);
        if (grilleStyle == 3) { // shield: trapezoid
            float t = clamp01((zGr + gHalfH - z) / (2 * gHalfH));
            float hwz = gHalfW * (1 - 0.45f * t);
            return sminf(std::min(hwz - y, gHalfH - std::fabs(z - zGr)), 1e3f, 0) - 0.0f;
        }
        if (grilleStyle == 5) { float r = 0.04f; return rboxIn(y, z, 0, zGr, gHalfW * 0.55f, gHalfH, r); }
        return rboxIn(y, z, 0, zGr, gHalfW, gHalfH, 0.035f);
    });
    float intake = s.get(P_INTAKE);
    float zIntake = L.zBotN + 0.07f + 0.02f * intake;
    int sIntake = S.add([=](const SV& v) {
        if (intake < 0.05f || v.p.x < L.xF + L.Ra * 0.3f) return -1.f;
        float h = hF(v);
        float hw2 = 0.06f + 0.10f * intake, hh = 0.025f + 0.045f * intake;
        return rboxIn(h, v.p.z, L.hw * 0.80f, zIntake + hh, hw2, hh, 0.02f);
    });
    float zPlF = std::max(L.zBotN + 0.10f, zGr - gHalfH - 0.08f);
    if (grilleStyle == 0) zPlF = zGr - 0.08f;
    zPlF = std::min(zPlF, zGr - gHalfH - 0.075f);
    bool plateFront = grilleStyle == 0 || zPlF - 0.06f >= L.zBotN + 0.04f;
    int sPlateF = S.add([=](const SV& v) {
        if (!plateFront || v.p.x < L.xN - L.capF * 0.9f) return -1.f;
        return rboxIn(v.p.y, v.p.z, 0, zPlF, 0.26f, 0.057f, 0.008f);
    });
    // rear
    float tailSize = s.get(P_TAIL_SIZE);
    int tailStyle = s.geti(P_TAIL_STYLE);
    float faceTopR = P.at(P.zt, L.xT + L.capR * 0.75f);
    info.zTailTop = faceTopR; info.zTailBot = L.zBotT;
    float zTL = faceTopR - 0.07f - 0.03f * tailSize;
    auto hR = [=](const SV& v) { return v.p.y + (v.p.x - L.xT); };
    int sTail = S.add([=](const SV& v) {
        if (v.p.x > L.xR - L.Ra * 0.2f) return -1.f;
        float h = hR(v), z = v.p.z;
        float hc = L.hw * 0.78f;
        switch (tailStyle) {
        case 0: return rboxIn(h, z, L.hw * 0.40f, zTL, L.hw * 0.42f + 0.12f, 0.026f + 0.025f * tailSize, 0.018f);
        case 1: return std::max(rboxIn(h, z, hc, zTL, 0.16f + 0.08f * tailSize, 0.032f, 0.02f), rboxIn(h, z, hc + 0.13f, zTL - 0.05f, 0.035f, 0.08f, 0.02f));
        case 2: { float r = 0.05f + 0.02f * tailSize; return std::max(r - std::hypot(h - (hc - r * 1.2f), z - zTL), r - std::hypot(h - (hc + r * 1.2f), z - zTL)); }
        case 3: return rboxIn(h, z, hc + 0.06f, zTL - 0.06f, 0.06f + 0.03f * tailSize, 0.10f + 0.04f * tailSize, 0.02f);
        default: return rboxIn(h, z, L.hw * 0.40f, zTL + 0.01f, L.hw * 0.42f + 0.16f, 0.010f + 0.006f * tailSize, 0.006f);
        }
    });
    float zPlR = L.hatch ? (zTB + 0.04f) : std::max(L.zBotT + 0.14f, zTL - 0.13f);
    if (!L.hatch) zPlR = std::max(zPlR, zTB + 0.08f);
    int sPlateR = S.add([=](const SV& v) {
        if (v.p.x > L.xT + L.capR * 0.9f) return -1.f;
        return rboxIn(v.p.y, v.p.z, 0, zPlR, 0.26f, 0.057f, 0.008f);
    });
    // underbody band
    int sUnder = S.add([=](const SV& v) { return v.a[A_SEG] < 1 ? (-v.n.z - 0.55f) : -1.f; });
    // side vent behind front wheel
    float sv = s.get(P_SIDE_VENT);
    int sSideVent = S.add([=](const SV& v) {
        if (sv < 0.05f) return -1.f;
        float cx = L.xF - L.Ra - 0.20f - 0.05f * sv, cz = L.zW + 0.10f;
        if (L.fourDoor) { cx = L.xF - L.Ra - 0.02f; }
        if (v.p.y < L.hw * 0.7f) return -1.f;
        float zz = v.p.z - cz - (v.p.x - cx) * 0.25f;
        return rboxIn(v.p.x, zz, cx, 0, 0.05f + 0.14f * sv, 0.018f + 0.03f * sv, 0.015f);
    });
    // rear diffuser pocket with fins
    float dfu = s.get(P_DIFFUSER);
    float zDf0 = L.zBotT - 0.02f, zDf1 = L.zBotT + 0.06f + 0.10f * dfu;
    int sDiff = S.add([=](const SV& v) {
        if (dfu < 0.05f || v.p.x > L.xT + L.capR * 1.1f || v.n.x > 0.3f) return -1.f;
        return rboxIn(v.p.y, v.p.z, 0, (zDf0 + zDf1) * 0.5f, L.hw * (0.42f + 0.18f * dfu), (zDf1 - zDf0) * 0.5f, 0.03f);
    });
    int nFins = dfu > 0.6f ? 3 : 2;
    int sFins = S.add([=](const SV& v) {
        float best = 1e9f;
        for (int k = 0; k < nFins; ++k) best = std::min(best, std::fabs(v.p.y - (0.09f + 0.16f * k)));
        return 0.005f - best;
    });
    // side skirt (sill trim) between the wheels
    float skirtAmt = std::max(s.get(P_ROCKER) / 0.04f, s.geti(P_SPLITTER) > 0 ? 1.f : 0.f);
    int sSkirt = S.add([=](const SV& v) {
        if (skirtAmt < 0.5f || v.p.y < L.hw * 0.7f) return -1.f;
        float f = std::min(v.p.x - (L.xR + L.Ra + 0.03f), (L.xF - L.Ra - 0.03f) - v.p.x);
        return std::min(f, (L.gc + 0.085f) - v.p.z);
    });
    // hood vents
    int hv = s.geti(P_HOOD_VENT);
    int sHoodVent = S.add([=](const SV& v) {
        if (hv == 0 || v.a[A_SEG] < 2) return -1.f;
        float cx = L.xC + (L.xHF - L.xC) * 0.45f;
        if (hv == 1) return rboxIn(v.p.x, v.p.y, cx, 0.26f, 0.13f, 0.06f, 0.02f);
        return rboxIn(v.p.x, v.p.y, cx, 0.0f, 0.16f, 0.10f, 0.03f);
    });
    // two-tone, cladding, roof zone
    int tt = s.geti(P_TWO_TONE);
    float zLow = lerp(L.gc, L.zBelt0, creaseH) - 0.01f;
    int sTT = S.add([=](const SV& v) {
        if (tt == 0) return -1.f;
        float gh = (v.a[A_CAB] > 0.5f) ? (v.p.z - (v.a[A_ZBELT] + 0.025f)) : -1.f;
        if (tt == 1) return gh;
        if (tt == 2) return zLow - v.p.z;
        float hood = std::min(v.p.x - (L.xC + 0.02f), v.p.y < v.a[A_W] * 0.86f ? 1.f : -1.f);
        return std::max(gh, std::min(hood, v.a[A_SEG] >= 2 ? 1.f : -1.f));
    });
    float clad = s.get(P_CLADDING);
    int sClad = S.add([=](const SV& v) {
        if (clad < 0.05f) return -1.f;
        float dF = std::hypot(v.p.x - L.xF, v.p.z - L.zW), dR = std::hypot(v.p.x - L.xR, v.p.z - L.zW);
        float band = L.Ra + 0.025f + 0.05f * clad;
        float a = std::max(band - dF, band - dR);
        float low = (L.gc + 0.07f + 0.10f * clad) - v.p.z;
        float f = std::max(a, low);
        if (v.p.y < yIn) f = -1;
        return f;
    });
    int roofType = s.geti(P_ROOF_TYPE);
    int sRoof = S.add([=](const SV& v) {
        if (roofType == 0 || v.a[A_SEG] < 2) return -1.f;
        float f = std::min(v.a[A_X0] - 0.07f, std::min((L.xRF - 0.10f) - v.p.x, v.p.x - (L.xRR + 0.10f)));
        return roofType == 1 ? f : std::min(v.a[A_X0] + 0.01f, std::min((L.xRF + 0.02f) - v.p.x, v.p.x - (L.xRR - 0.02f)));
    });
    // fuel flap (right rear quarter)
    int sFuel = S.add([=](const SV& v) {
        if (v.p.y < L.hw * 0.7f) return -1.f;
        float cx = L.xR + L.Ra + 0.13f, cz = L.zBelt(cx) - 0.10f;
        return 0.055f - std::hypot(v.p.x - cx, v.p.z - cz);
    });
    // door handle recess
    int handleStyle = s.geti(P_HANDLE);
    float zHandle = L.zBelt0 - 0.085f;
    info.zDoorHandle = zHandle;
    auto handleFn = [=](float x1) {
        return [=](const SV& v) {
            if (v.p.y < L.hw * 0.7f) return -1.f;
            return rboxIn(v.p.x, v.p.z, x1 + 0.17f, zHandle, 0.085f, 0.020f, 0.018f);
        };
    };
    int sHandleF = S.add(handleFn(doorF1)), sHandleR = L.fourDoor ? S.add(handleFn(doorR1)) : -1;
    // cabin interior skin zone
    int sCabin = S.add([=](const SV& v) {
        float f = std::min(v.p.x - (L.xDK - 0.05f), (L.xC + 0.05f) - v.p.x);
        if (L.hatch) f = std::min(v.p.x - (L.xT + L.capR * 0.6f), (L.xC + 0.05f) - v.p.x);
        return std::min(f, v.p.z - (L.gc + 0.14f));
    });

    // ---------------- trim choices
    int trim = s.geti(P_TRIM);
    float chrome = s.get(P_CHROME);
    int trimMat = trim == 0 ? M_TRIM_GLOSS : trim == 1 ? M_TRIM_MATTE : trim == 2 ? M_CHROME : M_PAINT;
    int frameMat = chrome > 0.5f ? M_CHROME : (trim == 3 ? M_TRIM_GLOSS : (trim == 2 ? M_TRIM_GLOSS : trimMat));

    // ---------------- parts
    int pDoorF = B.part("door_front", PK_DOOR, MIR_SPLIT);
    int pDoorR = L.fourDoor ? B.part("door_rear", PK_DOOR, MIR_SPLIT) : -1;
    int pHood = B.part("hood", PK_HOOD, MIR_SAME);
    int pTrunk = B.part("trunk", PK_TRUNK, MIR_SAME);
    {
        V3 hp, hn;
        info.sidePoint(doorF0 - 0.02f, L.zBelt0 - 0.05f, hp, hn);
        B.parts[pDoorF].pivot = V3(doorF0 - 0.03f, hp.y - 0.03f, L.zBelt0 - 0.15f);
        B.parts[pDoorF].axis = normalize(V3(0.05f, 0.04f, 1));
        B.parts[pDoorF].openAngle = deg(-62);
        if (pDoorR >= 0) {
            info.sidePoint(doorR0 - 0.02f, L.zBelt0 - 0.05f, hp, hn);
            B.parts[pDoorR].pivot = V3(doorR0 - 0.03f, hp.y - 0.03f, L.zBelt0 - 0.15f);
            B.parts[pDoorR].axis = normalize(V3(0.03f, 0.03f, 1));
            B.parts[pDoorR].openAngle = deg(-66);
        }
        B.parts[pHood].pivot = V3(L.xC + 0.02f, 0, L.zCowl - 0.01f);
        B.parts[pHood].axis = V3(0, 1, 0);
        B.parts[pHood].openAngle = deg(-52);
        float zt0 = P.at(P.zt, xTF);
        B.parts[pTrunk].pivot = V3(xTF + 0.02f, 0, zt0 - 0.01f);
        B.parts[pTrunk].axis = V3(0, 1, 0);
        B.parts[pTrunk].openAngle = deg(L.hatch ? 75 : 60);
    }
    info.doorF0 = doorF0; info.doorF1 = doorF1; info.doorR0 = doorR0; info.doorR1 = doorR1; info.zSill = zSill;

    struct Panel { int shape; int part; };
    std::vector<Panel> panels = {{sDoorF, pDoorF}, {sHood, pHood}, {sTrunk, pTrunk}};
    if (sDoorR >= 0) panels.push_back({sDoorR, pDoorR});

    auto in = [](int sh, float thr = 0, float wd = 0, int wm = -1) { Clip c; c.shape = sh; c.sign = 1; c.thr = thr; c.wallDepth = wd; c.wallMat = wm; return c; };
    auto out = [](int sh, float thr = 0, float wd = 0, int wm = -1) { Clip c; c.shape = sh; c.sign = -1; c.thr = thr; c.wallDepth = wd; c.wallMat = wm; return c; };
    auto emit = [&](int part, int mat, float off, std::vector<Clip> clips, bool flip = false) {
        Region r; r.part = part; r.mat = mat; r.offset = off; r.clips = std::move(clips); r.flip = flip;
        emitRegion(B, g, S, r);
    };
    // A feature region spread across body + the panels it overlaps
    auto feature = [&](int mat, float off, const std::vector<Clip>& clips) {
        std::vector<Clip> cb = clips;
        for (auto& p : panels) cb.push_back(out(p.shape, 0));
        emit(body, mat, off, cb);
        for (auto& p : panels) { std::vector<Clip> cp = clips; cp.push_back(in(p.shape, 0)); emit(p.part, mat, off, cp); }
    };

    const float pocketD = 0.05f;
    // holes cut into painted skin (shared by body and panels)
    std::vector<Clip> openings = {
        out(sArchF, 0, 0.06f), out(sArchR, 0, 0.06f),
        out(sDLO, -frameW, 0.03f, M_INT_DARK), out(sWS, -frameW, 0.03f, M_INT_DARK), out(sRW, -frameW, 0.03f, M_INT_DARK),
        out(sHead, 0, pocketD, M_LIGHT_HOUSING), out(sTail, 0, pocketD, M_LIGHT_HOUSING),
        out(sGrille, 0, 0.07f, M_TRIM_GLOSS), out(sIntake, 0, 0.07f, M_TRIM_MATTE),
        out(sPlateF, 0, 0.01f), out(sPlateR, 0, 0.01f), out(sSideVent, 0, 0.04f, M_TRIM_GLOSS),
        out(sHoodVent, 0, 0.03f, M_TRIM_GLOSS), out(sBP, 0, 0.02f, M_TRIM_GLOSS), out(sUnder, 0),
        out(sDiff, 0, 0.05f, M_TRIM_MATTE), out(sSkirt, 0, 0.006f, M_TRIM_GLOSS)};
    if (handleStyle == 0) { openings.push_back(out(sHandleF, 0, 0.012f)); if (sHandleR >= 0) openings.push_back(out(sHandleR, 0, 0.012f)); }
    openings.push_back(out(sRoof, roofType == 1 ? -frameW : 0, roofType == 1 ? 0.03f : 0.f, M_INT_DARK));
    // paint split (two-tone / cladding)
    auto paintRegions = [&](int part, std::vector<Clip> base) {
        base.insert(base.end(), openings.begin(), openings.end());
        std::vector<Clip> p1 = base; p1.push_back(out(sTT)); p1.push_back(out(sClad));
        emit(part, M_PAINT, 0, p1);
        std::vector<Clip> p2 = base; p2.push_back(in(sTT)); p2.push_back(out(sClad));
        emit(part, M_PAINT2, 0, p2);
        std::vector<Clip> p3 = base; p3.push_back(in(sClad, 0, 0.004f));
        Region r; r.part = part; r.mat = M_TRIM_MATTE; r.offset = 0.004f; r.clips = p3; r.uvScale = 3.f;
        // raised cladding: walls go from +4mm down to the skin
        r.clips.back().wallOffset = 0.0f;
        emitRegion(B, g, S, r);
    };
    // BODY skin: outside every panel (+gap) and the fuel flap gap
    {
        std::vector<Clip> c;
        for (auto& p : panels) c.push_back(out(p.shape, -gap * 0.5f, 0.014f));
        c.push_back(out(sFuel, -gap * 0.5f, 0.01f));
        paintRegions(body, c);
        // fuel flap
        std::vector<Clip> cf = {in(sFuel, gap * 0.5f, 0.008f)};
        for (auto& p : panels) cf.push_back(out(p.shape, 0));
        paintRegions(body, cf);
    }
    // PANELS
    for (auto& p : panels) {
        std::vector<Clip> c = {in(p.shape, gap * 0.5f, 0.045f)};
        paintRegions(p.part, c);
        // inner panel skin (visible when open / through glass)
        emit(p.part, p.part == pDoorF || p.part == pDoorR ? M_INT_MAIN : M_UNDERBODY, -0.045f,
             {in(p.shape, gap * 0.5f), out(sDLO, -frameW), out(sRW, -frameW), out(sArchF), out(sArchR)}, true);
    }
    // gap backing (dark), body side only
    for (auto& p : panels) emit(body, M_GAP, -0.013f, {in(p.shape, -gap * 0.5f - 0.004f), out(p.shape, gap * 0.5f - 0.0006f), out(sArchF), out(sArchR), out(sUnder)});
    emit(body, M_GAP, -0.009f, {in(sFuel, -gap * 0.5f - 0.003f), out(sFuel, gap * 0.5f - 0.0006f)});

    // underbody
    feature(M_UNDERBODY, 0, {in(sUnder), out(sArchF, 0, 0.06f), out(sArchR, 0, 0.06f)});

    // glass: DLO, windshield, rear window, roof
    auto glassSet = [&](int shape, std::vector<Clip> extra, int frameM) {
        std::vector<Clip> fr = {in(shape, -frameW), out(shape, 0.002f, 0.010f, M_TRIM_GLOSS)};
        fr.insert(fr.end(), extra.begin(), extra.end());
        feature(frameM, 0.0015f, fr);
        std::vector<Clip> gl = {in(shape, -0.004f)};
        gl.insert(gl.end(), extra.begin(), extra.end());
        feature(M_GLASS, -0.004f, gl);
    };
    glassSet(sDLO, {out(sBP)}, frameMat);
    feature(M_TRIM_GLOSS, 0.001f, {in(sBP), in(sDLO, -frameW)});
    glassSet(sWS, {}, M_TRIM_GLOSS);
    glassSet(sRW, {}, M_TRIM_GLOSS);
    if (roofType == 1) glassSet(sRoof, {}, M_TRIM_GLOSS);
    if (roofType == 2) feature(M_TRIM_GLOSS, 0, {in(sRoof), out(sWS, -frameW), out(sRW, -frameW), out(sDLO, -frameW)});

    // head lamps: housing floor, DRL contour, lens
    feature(M_LIGHT_HOUSING, -pocketD, {in(sHead)});
    feature(M_EMIT_DRL, -pocketD + 0.012f, {in(sHead, 0.006f, 0.010f, M_LIGHT_HOUSING), out(sHead, 0.016f, 0.010f, M_LIGHT_HOUSING)});
    feature(M_CHROME, -pocketD + 0.004f, {in(sHead, 0.024f, 0.004f)});
    feature(M_LENS_CLEAR, -0.0025f, {in(sHead, -0.001f)});
    // tail lamps: outer ring = tail, inner = brake
    feature(M_LIGHT_HOUSING, -pocketD, {in(sTail)});
    feature(M_EMIT_TAIL, -pocketD + 0.010f, {in(sTail, 0.004f, 0.010f, M_LIGHT_HOUSING), out(sTail, 0.013f, 0.010f, M_LIGHT_HOUSING)});
    feature(M_EMIT_BRAKE, -pocketD + 0.006f, {in(sTail, 0.020f, 0.006f, M_LIGHT_HOUSING)});
    feature(M_LENS_RED, -0.0025f, {in(sTail, -0.001f)});
    // grille pocket floor + intakes + vents + plates
    if (grilleStyle == 0) feature(M_TRIM_MATTE, -0.07f, {in(sGrille)});
    feature(M_TRIM_MATTE, -0.07f, {in(sIntake)});
    feature(M_TRIM_MATTE, -0.04f, {in(sSideVent)});
    feature(M_TRIM_MATTE, -0.05f, {in(sDiff)});
    { Clip cf = in(sFins, 0, 0.045f, M_CARBON); feature(M_CARBON, -0.005f, {in(sDiff), cf}); }
    feature(s.geti(P_SPLITTER) == 2 ? M_CARBON : M_TRIM_GLOSS, 0.006f, {in(sSkirt, 0, 0.012f)});
    feature(M_TRIM_MATTE, -0.03f, {in(sHoodVent)});
    feature(M_PLATE, -0.01f, {in(sPlateF, 0.004f, 0.002f, M_TRIM_GLOSS)});
    feature(M_GAP, -0.01f, {in(sPlateF), out(sPlateF, 0.004f)});
    feature(M_PLATE, -0.01f, {in(sPlateR, 0.004f, 0.002f, M_TRIM_GLOSS)});
    feature(M_GAP, -0.01f, {in(sPlateR), out(sPlateR, 0.004f)});
    if (handleStyle == 0) {
        feature(M_GAP, -0.012f, {in(sHandleF)});
        if (sHandleR >= 0) feature(M_GAP, -0.012f, {in(sHandleR)});
    }
    // interior skin (headliner, pillar trims) seen through glass
    emit(body, M_INT_DARK, -0.03f, {in(sCabin), out(sDLO, -frameW), out(sWS, -frameW), out(sRW, -frameW), out(sDoorF, -gap), sDoorR >= 0 ? out(sDoorR, -gap) : out(sBP, 1e3f), out(sArchF), out(sArchR), out(sUnder), out(sRoof, roofType == 1 ? -frameW : 1e3f)}, true);
    // wheel well liners are built in vg_parts

    // ---------------- inserts: grille mesh and head-lamp projectors
    {
        std::vector<const SV*> front;
        for (auto& v : g.v) if (v.p.x > L.xN - L.capF * 1.6f && v.n.x > 0.2f) front.push_back(&v);
        // bucket the front-facing vertices on (y, z) so lookups stay O(1)
        const float cell = 0.03f;
        std::unordered_map<int64_t, std::vector<const SV*>> buckets;
        auto key = [&](int a, int b) { return (int64_t(a) << 32) ^ int64_t(uint32_t(b)); };
        for (const SV* v : front) buckets[key(int(std::floor(v->p.y / cell)), int(std::floor(v->p.z / cell)))].push_back(v);
        auto frontX = [&](float y, float z, V3* nrm) {
            const SV* best[3] = {nullptr, nullptr, nullptr}; float bd[3] = {1e9f, 1e9f, 1e9f};
            int cy = int(std::floor(y / cell)), cz = int(std::floor(z / cell));
            for (int r = 1; r <= 4 && !best[2]; ++r)
                for (int a = cy - r; a <= cy + r; ++a)
                    for (int b = cz - r; b <= cz + r; ++b) {
                        auto it = buckets.find(key(a, b));
                        if (it == buckets.end()) continue;
                        for (const SV* v : it->second) {
                            float d = (v->p.y - y) * (v->p.y - y) + (v->p.z - z) * (v->p.z - z);
                            for (int k = 0; k < 3; ++k) if (d < bd[k]) { for (int m = 2; m > k; --m) { bd[m] = bd[m - 1]; best[m] = best[m - 1]; } bd[k] = d; best[k] = v; break; }
                        }
                    }
            float ws = 0, xs = 0; V3 nn;
            for (int k = 0; k < 3; ++k) if (best[k]) { float w = 1.f / (std::sqrt(bd[k]) + 1e-4f); ws += w; xs += best[k]->p.x * w; nn += best[k]->n * w; }
            if (nrm) *nrm = normalize(nn);
            return ws > 0 ? xs / ws : L.xN;
        };
        // grille pattern patch
        if (grilleStyle != 0 && !front.empty()) {
            int res = lod == 0 ? 180 : lod == 1 ? 120 : lod == 2 ? 70 : 36;
            float y1 = gHalfW + 0.03f, z0 = zGr - gHalfH - 0.03f, z1 = zGr + gHalfH + 0.03f;
            int ny = std::max(8, int(res * y1 / 0.6f)), nz = std::max(6, int(res * (z1 - z0) / 0.6f));
            Grid pg; pg.resize(ny, nz);
            for (int i = 0; i < ny; ++i)
                for (int j = 0; j < nz; ++j) {
                    float y = y1 * i / (ny - 1), z = lerp(z0, z1, float(j) / (nz - 1));
                    SV& v = pg.at(i, j);
                    v.p = V3(frontX(y, z, nullptr) - 0.032f, y, z); v.n = V3(1, 0, 0);
                    v.a[A_U] = y * 4; v.a[A_V] = z * 4; v.a[A_W] = L.hw; v.a[A_SEG] = 1;
                }
            ShapeSet PS; PS.grid = &pg;
            // the outline is the same implicit grille shape as on the body
            auto gl = [&](const SV& v) {
                SV t = v; t.p.x = L.xN;  // outline evaluated on the face plane
                float y = t.p.y, z = t.p.z;
                if (grilleStyle == 3) { float tt = clamp01((zGr + gHalfH - z) / (2 * gHalfH)); float hwz = gHalfW * (1 - 0.45f * tt); return std::min(hwz - y, gHalfH - std::fabs(z - zGr)); }
                if (grilleStyle == 5) return rboxIn(y, z, 0, zGr, gHalfW * 0.55f, gHalfH, 0.04f);
                return rboxIn(y, z, 0, zGr, gHalfW, gHalfH, 0.035f);
            };
            int sOut = PS.add(gl);
            int sPat = PS.add([&](const SV& v) {
                float y = v.p.y, z = v.p.z - zGr;
                switch (grilleStyle) {
                case 1: { // honeycomb
                    const float cs = 0.030f;
                    float qx = y / (cs * 1.7320508f), qy = z / cs;
                    float best = 1e9f;
                    for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) {
                        float cy = std::floor(qy) + b, cx = std::floor(qx) + a + (int(cy) & 1 ? 0.5f : 0.f);
                        float dx = (qx - cx) * cs * 1.7320508f, dz = (qy - cy) * cs;
                        best = std::min(best, std::sqrt(dx * dx + dz * dz));
                    }
                    return best - cs * 0.42f; }   // >0 near cell borders = bars
                case 2: { float per = 0.030f; float t = std::fmod(z + 100 * per, per) - per * 0.5f; return 0.0045f - std::fabs(t) + 0.f * y; }
                case 3: { float per = 0.036f; float a = std::fmod(y + z + 100 * per, per) - per * 0.5f, b = std::fmod(y - z + 100 * per, per) - per * 0.5f; return 0.004f - std::min(std::fabs(a), std::fabs(b)); }
                case 4: { float per = 0.034f; float t = std::fmod(y + 100 * per, per) - per * 0.5f; return 0.0055f - std::fabs(t); }
                default: { float per = 0.05f; float a = std::fmod(y + 100 * per, per) - per * 0.5f, b = std::fmod(z + 100 * per, per) - per * 0.5f; return 0.016f - (std::fabs(a) + std::fabs(b)); }
                }
            });
            int barMat = (grilleStyle == 4 || grilleStyle == 5) && chrome > 0.4f ? M_CHROME : M_TRIM_GLOSS;
            Region r; r.part = body; r.mat = barMat; r.offset = 0.f;
            Clip c0; c0.shape = sOut; c0.thr = 0.004f;
            Clip c1; c1.shape = sPat; c1.thr = 0; c1.wallDepth = 0.022f;
            r.clips = {c0, c1};
            emitRegion(B, pg, PS, r);
            // dark backing behind the bars (flat, so it never pokes through the pattern)
            Region rb; rb.part = body; rb.mat = M_TRIM_MATTE; rb.offset = -0.035f;
            Clip b0; b0.shape = sOut; b0.thr = -0.01f; rb.clips = {b0};
            emitRegion(B, pg, PS, rb);
            // grille surround (thin chrome / gloss frame just inside the opening)
            Region rf; rf.part = body; rf.mat = chrome > 0.4f ? M_CHROME : M_TRIM_GLOSS; rf.offset = 0.018f;
            Clip f0; f0.shape = sOut; f0.thr = -0.002f; f0.wallDepth = 0.05f;
            Clip f1; f1.shape = sOut; f1.sign = -1; f1.thr = 0.008f; f1.wallDepth = 0.012f;
            rf.clips = {f0, f1};
            emitRegion(B, pg, PS, rf);
        }
        // projector lenses inside the head lamps
        if (!front.empty()) {
            auto findWrap = [&](float h, float z, V3& p, V3& n) {
                float bd = 1e9f; const SV* best = nullptr;
                for (auto& v : g.v) {
                    if (v.p.x < L.xF || v.n.x < -0.2f) continue;
                    float hv = v.p.y + (L.xN - v.p.x);
                    float d = (hv - h) * (hv - h) + (v.p.z - z) * (v.p.z - z);
                    if (d < bd) { bd = d; best = &v; }
                }
                if (!best) return false;
                p = best->p; n = best->n; return true;
            };
            float hl = 0.20f + 0.16f * headSize;
            std::vector<std::pair<float, float>> spots;   // (h, radius)
            switch (headStyle) {
            case 0: spots = {{hHead - hl * 0.35f, 0.018f}, {hHead + hl * 0.15f, 0.018f}}; break;
            case 1: spots = {{hHead - hl * 0.30f, 0.017f}, {hHead + hl * 0.20f, 0.017f}}; break;
            case 2: { float r = 0.045f + 0.02f * headSize; spots = {{hHead - r * 1.15f, r * 0.72f}, {hHead + r * 1.15f, r * 0.72f}}; break; }
            case 3: spots = {{hHead - hl * 0.4f, 0.030f}, {hHead, 0.030f}, {hHead + hl * 0.4f, 0.024f}}; break;
            case 4: spots = {{hHead, 0.055f + 0.02f * headSize}}; break;
            default: break;
            }
            for (auto& sp : spots) {
                float zz = zHead + (sp.first - hHead) * (0.10f + 0.35f * slant) * 0.6f;
                V3 p, n;
                if (!findWrap(sp.first, zz, p, n)) continue;
                V3 c = p - n * (pocketD - 0.014f);
                float r = sp.second;
                LatheOpts o; o.segs = lod <= 1 ? 32 : 16;
                std::vector<V2> bezel = {{r * 1.45f, -0.004f}, {r * 1.45f, 0.003f}, {r * 1.08f, 0.006f}, {r * 1.02f, 0.0f}};
                lathe(B, body, M_CHROME, bezel, c, n, o);
                std::vector<V2> lens = {{r, 0.0f}, {r * 0.75f, 0.010f}, {r * 0.35f, 0.015f}, {0.0f, 0.016f}};
                std::reverse(lens.begin(), lens.end());
                lathe(B, body, M_EMIT_HEAD, lens, c, n, o);
            }
        }
    }

    // ---------------- info for attached parts
    V3 mp, mn;
    float xm0 = std::max(L.xC - 0.10f, doorF0 - 0.12f);
    if (info.sidePoint(xm0, L.zBelt(xm0) + 0.02f, mp, mn)) { info.mirrorBase = mp; info.mirrorN = mn; }
    else { info.mirrorBase = V3(xm0, L.hw - 0.05f, L.zBelt0); info.mirrorN = V3(0, 1, 0); }
    info.cowlX = L.xC; info.cowlZ = L.zCowl; info.wsTopX = L.xRF; info.wsTopZ = L.H;
    info.roofRearX = L.xRR; info.roofZ = L.zRR; info.deckX = L.xDK; info.deckZ = L.zDeck;
    (void)sHandleR;
}

} // namespace vg
