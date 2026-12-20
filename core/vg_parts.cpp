// vg_parts.cpp - wheels, wheel wells, mirrors, interior and other attached parts
#include "vg_parts.h"

namespace vg {

// ------------------------------------------------------------------ wheel
// Built in internal frame with the wheel axis along +y (outer face at +y), hub at origin.
void buildWheel(Builder& W, const Spec& s, const Layout& L, int lod) {
    int pRot = W.part("wheel", PK_WHEEL_ROT, MIR_NONE);
    int pFix = W.part("caliper", PK_WHEEL_FIXED, MIR_NONE);
    const V3 AX(0, 1, 0);
    const float R = L.Rw, rr = L.rimR, tw = L.tireW;
    const int segA = lod == 0 ? 144 : lod == 1 ? 96 : lod == 2 ? 60 : 36;

    // ---- tyre: grid (angle x profile) with tread blocks
    {
        std::vector<V2> prof;  // (r, a) from inner bead to outer bead
        int ns = lod == 0 ? 16 : lod == 1 ? 12 : 8;
        float rs = rr + 0.012f;
        auto side = [&](float sgn, bool up) {
            for (int k = 0; k <= ns; ++k) {
                float t = float(up ? k : ns - k) / ns;  // 0 bead -> 1 shoulder
                float r = lerp(rs, R - 0.022f, t);
                float bul = std::sin(t * PI) * 0.013f + 0.004f;
                float a = sgn * (tw * 0.5f - 0.012f + bul) * (0.92f + 0.08f * t);
                prof.push_back({r, a});
            }
        };
        side(-1, true);
        int nt = lod == 0 ? 30 : lod == 1 ? 22 : 14;
        for (int k = 0; k <= nt; ++k) {
            float t = float(k) / nt;  // -1..1 across the tread
            float a = lerp(-tw * 0.5f + 0.004f, tw * 0.5f - 0.004f, t);
            float e = std::fabs(2 * t - 1);
            float r = R - 0.022f * std::pow(e, 6.f) - 0.004f * e * e;
            prof.push_back({r, a});
        }
        side(1, false);
        Grid g; g.wrapU = true;
        g.resize(segA, int(prof.size()));
        int npn = int(prof.size());
        for (int i = 0; i < segA; ++i) {
            float th = 2 * PI * i / segA;
            V3 rad(std::cos(th), 0, std::sin(th));
            for (int j = 0; j < npn; ++j) {
                float r = prof[j].x, a = prof[j].y;
                // tread pattern: 4 circumferential grooves + directional sipes on the shoulders
                if (j > ns && j < ns + 1 + nt + 1) {
                    float u = (a + tw * 0.5f) / tw;  // 0..1
                    float d = 0;
                    const float gpos[4] = {0.22f, 0.40f, 0.60f, 0.78f};
                    for (float gp : gpos) d = std::max(d, smoothstep(0.022f, 0.012f, std::fabs(u - gp)));
                    float ph = th * 34.f / (2 * PI) + std::fabs(u - 0.5f) * 3.2f;
                    float fr = ph - std::floor(ph);
                    float sipe = smoothstep(0.10f, 0.03f, std::fabs(fr - 0.5f)) * smoothstep(0.30f, 0.22f, std::fabs(u - 0.5f) * -1 + 0.5f);
                    if (std::fabs(u - 0.5f) < 0.08f) sipe = 0;
                    d = std::max(d, sipe * 0.8f);
                    r -= 0.0085f * d;
                }
                SV& v = g.at(i, j);
                v.p = AX * a + rad * r;
                v.a[A_U] = th / (2 * PI) * 12; v.a[A_V] = a;
            }
        }
        g.computeNormals();
        // outward check (tread normal must point away from axis)
        const SV& t0 = g.at(0, ns + 1 + nt / 2);
        if (dot(t0.n, V3(1, 0, 0)) < 0) for (auto& v : g.v) v.n = -v.n;
        emitGrid(W, pRot, M_TIRE, g);
    }

    // ---- rim barrel and lip
    float lipA = tw * 0.5f - 0.006f;
    {
        std::vector<V2> barrel = {
            {rr + 0.004f, -lipA}, {rr + 0.010f, -lipA + 0.004f}, {rr - 0.004f, -lipA + 0.012f},
            {rr - 0.030f, -lipA + 0.03f}, {rr - 0.032f, 0.02f}, {rr - 0.026f, lipA - 0.03f},
            {rr - 0.010f, lipA - 0.016f}, {rr - 0.004f, lipA - 0.004f}, {rr + 0.012f, lipA}, {rr + 0.016f, lipA + 0.004f},
            {rr + 0.010f, lipA + 0.010f}, {rr - 0.006f, lipA + 0.010f}, {rr - 0.020f, lipA + 0.002f}};
        // reverse so the visible side faces out: profile goes inside->outside along the barrel surface
        std::vector<V2> b2(barrel.rbegin(), barrel.rend());
        LatheOpts o; o.segs = segA / 2; o.creaseDeg = 35;
        lathe(W, pRot, M_RIM, b2, V3(0, 0, 0), AX, o);
    }

    // ---- rim face: polar grid clipped by the spoke pattern
    int style = s.geti(P_RIM_STYLE);
    int N = int(std::round(s.get(P_SPOKES)));
    int finish = s.geti(P_RIM_FINISH);
    float faceR0 = 0.0f, faceR1 = rr - 0.018f;
    float dish = (style == 6) ? 0.075f : 0.035f;
    float faceA = lipA - 0.012f - dish;   // spoke face axial position at hub
    {
        int nr = lod == 0 ? 34 : lod == 1 ? 26 : 16;
        int na = segA;
        Grid g; g.wrapU = true; g.resize(na, nr);
        for (int i = 0; i < na; ++i) {
            float th = 2 * PI * i / na;
            V3 rad(std::cos(th), 0, std::sin(th));
            for (int j = 0; j < nr; ++j) {
                float t = float(j) / (nr - 1);
                float r = lerp(faceR0, faceR1, t);
                float a = faceA + dish * std::pow(t, 1.6f) + 0.008f * std::sin(t * PI);  // concave face
                if (style == 6) a = faceA + dish * smoothstep(0.55f, 0.95f, t);
                SV& v = g.at(i, j);
                v.p = AX * a + rad * r;
                v.a[0] = r; v.a[1] = th; v.a[A_U] = std::cos(th) * r * 8; v.a[A_V] = std::sin(th) * r * 8;
            }
        }
        g.computeNormals();
        if (dot(g.at(0, nr / 2).n, AX) < 0) for (auto& v : g.v) v.n = -v.n;
        ShapeSet S; S.grid = &g;
        const float hubR = 0.072f;
        auto angDist = [](float th, int n, float off) {  // distance (radians) to nearest spoke centre
            float per = 2 * PI / n; float x = std::fmod(th - off + 100 * per, per);
            return std::fabs(x - per * 0.5f) - per * 0.5f;  // in [-per/2, 0]
        };
        int sSpk = S.add([=](const SV& v) {
            float r = v.a[0], th = v.a[1];
            float f = -1;
            float tt = clamp01((r - hubR) / (faceR1 - hubR));
            switch (style) {
            case 0: case 6: {
                float hw = lerp(0.030f, 0.022f, tt) * (5.5f / N + 0.4f);
                f = hw - std::fabs(angDist(th + 0.15f * tt, N, 0)) * r * -1 * -1;  // positive inside
                f = hw - std::fabs(-angDist(th + 0.15f * tt, N, 0) * r);
                break; }
            case 1: { float hw = lerp(0.012f, 0.009f, tt); f = hw - std::fabs(angDist(th, N * 2, 0) * r); break; }
            case 2: {
                float hw = lerp(0.024f, 0.012f, tt);
                float stem = hw - std::fabs(angDist(th, N, 0) * r) - (tt > 0.5f ? 1.f : 0.f) * (tt - 0.5f) * 0.3f;
                float br = 0.10f + 0.12f * smoothstep(0.35f, 1.f, tt);
                float b1 = hw * 0.75f - std::fabs(angDist(th - br * tt, N, 0) * r);
                float b2 = hw * 0.75f - std::fabs(angDist(th + br * tt, N, 0) * r);
                f = std::max(stem, tt > 0.35f ? std::max(b1, b2) : -1.f);
                break; }
            case 3: {
                float hw = 0.0085f; int n = std::max(8, N + 4);
                float a1 = hw - std::fabs(angDist(th + 1.6f * tt, n, 0) * r);
                float a2 = hw - std::fabs(angDist(th - 1.6f * tt, n, 0) * r);
                f = std::max(a1, a2);
                break; }
            case 4: { float hw = lerp(0.011f, 0.007f, tt); f = hw - std::fabs(angDist(th + 2.2f * tt * tt, std::max(12, N * 2), 0) * r); break; }
            case 5: {
                // aero disc: solid face with teardrop windows near the rim
                int n = std::max(5, N);
                float ad = angDist(th + 0.25f * tt, n, 0) * r;
                float hole = std::min(0.024f - std::fabs(ad) * 1.1f, std::min(r - (faceR1 * 0.62f), (faceR1 - 0.014f) - r));
                f = -hole;
                break; }
            }
            f = std::max(f, hubR - r);
            f = std::max(f, r - (faceR1 - 0.012f));
            return f;
        });
        int rimMat = M_RIM;
        Region r; r.part = pRot; r.mat = rimMat; r.offset = 0;
        Clip c; c.shape = sSpk; c.sign = 1; c.thr = 0; c.wallDepth = 0.032f;
        r.clips = {c};
        emitRegion(W, g, S, r);
        // back side of spokes
        Region rb = r; rb.offset = -0.032f; rb.flip = true; rb.clips[0].wallDepth = 0;
        emitRegion(W, g, S, rb);
        // two-tone (machined face) for finish 5: outer face of spokes polished
        if (finish == 5) {
            Region rp = r; rp.mat = M_RIM2; rp.offset = 0.0008f; rp.clips[0].wallDepth = 0;
            Clip c2; c2.shape = sSpk; c2.sign = 1; c2.thr = 0.004f; rp.clips = {c2};
            emitRegion(W, g, S, rp);
        }
    }
    // ---- hub cap, lug nuts
    {
        float a0 = faceA + 0.004f;
        std::vector<V2> cap = {{0.0f, a0 + 0.014f}, {0.030f, a0 + 0.012f}, {0.040f, a0 + 0.006f}, {0.042f, a0 - 0.004f}};
        LatheOpts o; o.segs = 36;
        lathe(W, pRot, M_RIM2, cap, V3(0, 0, 0), AX, o);
        std::vector<V2> ring = {{0.031f, a0 + 0.0125f}, {0.024f, a0 + 0.0142f}};
        lathe(W, pRot, M_CHROME, ring, V3(0, 0.0004f, 0), AX, o);
        int nn = N >= 6 && N % 5 != 0 ? 6 : 5;
        for (int k = 0; k < nn; ++k) {
            float th = 2 * PI * k / nn + PI / nn;
            V3 c(std::cos(th) * 0.058f, 0, std::sin(th) * 0.058f);
            std::vector<V2> nut = {{0.0f, a0 + 0.016f}, {0.007f, a0 + 0.015f}, {0.0105f, a0 + 0.010f}, {0.0105f, a0 - 0.002f}};
            LatheOpts on; on.segs = 6; on.smooth = false;
            lathe(W, pRot, M_CHROME, nut, c, AX, on);
        }
    }
    // ---- brake disc (drilled) + hat
    float rd = std::min(rr - 0.035f, rr * (0.70f + 0.18f * s.get(P_BRAKE_SIZE)));
    float discA = faceA - 0.075f - dish * 0.3f;
    {
        int nr = lod <= 1 ? 16 : 8, na = segA;
        Grid g; g.wrapU = true; g.resize(na, nr);
        float r0 = rd * 0.55f;
        for (int i = 0; i < na; ++i) {
            float th = 2 * PI * i / na; V3 rad(std::cos(th), 0, std::sin(th));
            for (int j = 0; j < nr; ++j) {
                float r = lerp(r0, rd, float(j) / (nr - 1));
                SV& v = g.at(i, j); v.p = AX * discA + rad * r; v.n = AX; v.a[0] = r; v.a[1] = th;
                v.a[A_U] = std::cos(th) * r * 20; v.a[A_V] = std::sin(th) * r * 20;
            }
        }
        ShapeSet S; S.grid = &g;
        int sH = S.add([=](const SV& v) {
            float r = v.a[0], th = v.a[1];
            float best = 1;
            for (int ring = 0; ring < 3; ++ring) {
                float rr2 = lerp(r0 + 0.02f, rd - 0.02f, ring / 2.f);
                int n = 24 + ring * 4;
                float per = 2 * PI / n;
                float ph = std::fmod(th + ring * per / 3 + 100 * per, per) - per * 0.5f;
                float d = std::hypot(ph * rr2, r - rr2);
                best = std::min(best, d - 0.0042f);
            }
            return best;  // >0 outside holes
        });
        Region r; r.part = pRot; r.mat = M_BRAKE_DISC; r.offset = 0;
        Clip c; c.shape = sH; c.sign = 1; c.wallDepth = 0.026f;
        r.clips = {c};
        emitRegion(W, g, S, r);
        Region rb = r; rb.offset = -0.026f; rb.flip = true; rb.clips[0].wallDepth = 0;
        emitRegion(W, g, S, rb);
        std::vector<V2> edge = {{rd, discA}, {rd, discA - 0.026f}};
        LatheOpts o; o.segs = segA / 2;
        lathe(W, pRot, M_BRAKE_DISC, edge, V3(0, 0, 0), AX, o);
        std::vector<V2> hat = {{0.0f, discA + 0.004f}, {r0 - 0.004f, discA + 0.004f}, {r0, discA}, {r0, discA - 0.028f}};
        lathe(W, pRot, M_TRIM_MATTE, hat, V3(0, 0, 0), AX, o);
    }
    // ---- caliper (fixed, does not spin), rear-upper position
    {
        float th = deg(118);  // measured from +x (forward) toward +z (up)
        float rc = rd - 0.025f;
        V3 c(std::cos(th) * rc, discA - 0.013f, std::sin(th) * rc);
        V3 t(-std::sin(th), 0, std::cos(th));   // tangent
        V3 rad(std::cos(th), 0, std::sin(th));
        float len = 0.10f + 0.10f * s.get(P_BRAKE_SIZE);
        roundBox(W, pFix, M_CALIPER, c + AX * 0.006f, V3(len * 0.5f, 0.030f, 0.034f), 0.012f, lod <= 1 ? 6 : 4, t, AX, rad);
        roundBox(W, pFix, M_CALIPER, c - AX * 0.032f, V3(len * 0.42f, 0.012f, 0.03f), 0.008f, 4, t, AX, rad);
        roundBox(W, pFix, M_TRIM_MATTE, c + AX * 0.002f - rad * 0.028f, V3(len * 0.46f, 0.018f, 0.008f), 0.004f, 2, t, AX, rad);
    }
}

// ------------------------------------------------------------------ attachments on the body
void buildAttachments(Builder& B, const Spec& s, const Layout& L, const BodyInfo& info, int lod, const GenOptions& opt) {
    int body = B.part("body", PK_STATIC, MIR_SAME);
    int segs = lod <= 1 ? 8 : 4;
    // wheel well liners
    for (int a = 0; a < 2; ++a) {
        float xa = a == 0 ? L.xF : L.xR;
        Grid g; int na = lod <= 1 ? 40 : 16, ny = 4;
        g.resize(na, ny);
        float yIn = L.yW - L.tireW * 0.5f - 0.05f;
        for (int i = 0; i < na; ++i) {
            float th = deg(-12) + (PI + deg(24)) * i / (na - 1);
            for (int j = 0; j < ny; ++j) {
                float y = lerp(yIn - 0.02f, L.hw - 0.01f, float(j) / (ny - 1));
                float r = L.Ra + 0.012f + 0.01f * std::sin(th);
                SV& v = g.at(i, j);
                v.p = V3(xa + std::cos(th) * r, y, L.zW + std::sin(th) * r);
                v.n = normalize(V3(-std::cos(th), 0, -std::sin(th)));
                v.a[A_U] = th; v.a[A_V] = y;
            }
        }
        emitGrid(B, body, M_UNDERBODY, g);
        // inner wall of the well
        std::vector<V2> dummy;
        (void)dummy;
        Grid w; w.resize(na, 2);
        for (int i = 0; i < na; ++i) {
            float th = deg(-12) + (PI + deg(24)) * i / (na - 1);
            for (int j = 0; j < 2; ++j) {
                float r = j == 0 ? 0.02f : L.Ra + 0.02f;
                SV& v = w.at(i, j);
                v.p = V3(xa + std::cos(th) * r, yIn - 0.02f, L.zW + std::sin(th) * r);
                v.n = V3(0, 1, 0);
            }
        }
        emitGrid(B, body, M_UNDERBODY, w);
    }

    // ---- side mirrors (move with the front door)
    {
        int door = B.find("door_front");
        int style = s.geti(P_MIRROR);
        V3 base = info.mirrorBase;
        V3 out(0, 1, 0);
        float sc = style == 2 ? 0.55f : 1.f;
        V3 c = base + out * (0.11f * sc + 0.02f) + V3(-0.03f, 0, 0.07f);
        V3 h(0.055f * sc, 0.10f * sc, 0.055f * sc);
        if (style == 1) h = V3(0.05f, 0.095f, 0.045f);
        int trim = s.geti(P_TRIM);
        int capMat = trim == 2 ? M_CHROME : (trim == 3 ? M_PAINT : (s.geti(P_TWO_TONE) == 1 ? M_PAINT2 : M_PAINT));
        roundBox(B, door, capMat, c, h, h.x * 0.85f, lod <= 1 ? 8 : 4);
        // glass on the rear face
        roundBox(B, door, M_MIRROR_GLASS, c - V3(h.x * 0.82f, 0, 0), V3(0.004f, h.y * 0.86f, h.z * 0.82f), 0.003f, 2);
        // indicator strip on the front-outer edge
        roundBox(B, door, M_EMIT_INDICATOR, c + V3(h.x * 0.55f, h.y * 0.62f, -h.z * 0.15f), V3(0.012f, h.y * 0.32f, 0.006f), 0.004f, 2);
        // arm
        std::vector<V3> arm = {base + V3(0.01f, -0.02f, 0.015f), base + V3(0.0f, 0.05f, 0.04f), c + V3(0.0f, -h.y * 0.6f, -h.z * 0.4f)};
        if (style == 1) { arm = {base + V3(0.02f, -0.02f, 0.01f), base + V3(0.03f, 0.06f, 0.03f), c + V3(0.01f, -h.y * 0.55f, -h.z * 0.5f)}; }
        tube(B, door, style == 1 ? M_TRIM_GLOSS : capMat, arm, 0.012f, segs + 4, true);
        roundBox(B, door, M_TRIM_GLOSS, base + V3(0.0f, -0.01f, 0.012f), V3(0.05f, 0.02f, 0.02f), 0.012f, 4);
    }

    // ---- door handles
    {
        int hs = s.geti(P_HANDLE);
        auto handle = [&](const char* part, float xEnd) {
            int p = B.find(part);
            if (p < 0) return;
            V3 hp, hn;
            float x = xEnd + 0.17f;
            if (!info.sidePoint(x, info.zDoorHandle, hp, hn)) return;
            if (hs == 0) {
                roundBox(B, p, s.geti(P_TRIM) == 2 ? M_CHROME : M_PAINT, hp + hn * 0.002f - V3(0, 0.006f, 0), V3(0.065f, 0.006f, 0.011f), 0.005f, 4);
            } else if (hs == 1) {
                V3 c = hp + hn * 0.018f;
                roundBox(B, p, s.geti(P_TRIM) == 2 ? M_CHROME : M_PAINT, c, V3(0.075f, 0.012f, 0.014f), 0.010f, 6);
                roundBox(B, p, M_GAP, hp - hn * 0.004f, V3(0.07f, 0.004f, 0.022f), 0.004f, 2);
            } else {
                roundBox(B, p, M_CHROME, hp + hn * 0.008f, V3(0.08f, 0.008f, 0.009f), 0.0085f, 6);
            }
        };
        handle("door_front", info.doorF1);
        if (L.fourDoor) handle("door_rear", info.doorR1);
    }

    // ---- wipers (two, resting on the cowl)
    {
        float x = info.cowlX - 0.04f, z = info.cowlZ + 0.03f;
        for (int k = 0; k < 2; ++k) {
            float y0 = k == 0 ? 0.32f * L.hw : -0.20f * L.hw;
            int p = B.part("wipers", PK_STATIC, MIR_NONE);
            std::vector<V3> arm = {V3(x, y0, z - 0.01f), V3(x - 0.02f, y0 - 0.25f * L.hw, z + 0.004f), V3(x - 0.035f, y0 - 0.62f * L.hw, z + 0.012f)};
            tube(B, p, M_TRIM_MATTE, arm, 0.006f, 6, true);
            roundBox(B, p, M_TRIM_MATTE, V3(x, y0, z - 0.006f), V3(0.02f, 0.02f, 0.012f), 0.008f, 2);
        }
    }

    // ---- roof antenna (shark fin)
    {
        V3 rp, rn;
        if (info.topPoint(info.roofRearX + 0.12f, 0.0f, rp, rn)) {
            int p = B.part("antenna", PK_STATIC, MIR_NONE);
            roundBox(B, p, s.geti(P_ROOF_TYPE) == 2 ? M_TRIM_GLOSS : M_PAINT, rp + V3(0, 0, 0.025f), V3(0.085f, 0.022f, 0.032f), 0.02f, 4, normalize(V3(1, 0, -0.35f)), V3(0, 1, 0), normalize(V3(0.35f, 0, 1)));
        }
    }

    // ---- exhausts
    {
        int ex = s.geti(P_EXHAUST);
        if (ex > 0) {
            int p = B.part("exhaust", PK_STATIC, MIR_SAME);
            int pAsym = B.part("exhaust_side", PK_STATIC, MIR_NONE);
            float z = L.zBotT + 0.055f;
            float x = L.xT + 0.06f;
            float r = ex == 2 ? 0.038f : 0.048f;
            auto tip = [&](int part, float y) {
                std::vector<V2> pr = {{r * 0.78f, -0.20f}, {r * 0.82f, 0.0f}, {r, 0.004f}, {r * 1.02f, 0.012f}, {r * 0.86f, 0.016f}, {r * 0.80f, 0.004f}, {r * 0.78f, -0.06f}};
                LatheOpts o; o.segs = 28;
                lathe(B, part, M_EXHAUST, pr, V3(x - 0.01f, y, z), V3(-1, 0, 0), o);
                std::vector<V2> in = {{0.0f, -0.06f}, {r * 0.78f, -0.06f}};
                lathe(B, part, M_GAP, in, V3(x - 0.01f, y, z), V3(-1, 0, 0), o);
            };
            if (ex == 1) tip(p, L.hw * 0.62f);
            if (ex == 2) { tip(p, L.hw * 0.62f); tip(p, L.hw * 0.62f - 0.10f); }
            if (ex == 3) { tip(pAsym, 0.055f); tip(pAsym, -0.055f); }
            if (ex == 4) { tip(pAsym, -L.hw * 0.62f); tip(pAsym, -L.hw * 0.62f + 0.11f); }
        }
    }

    // ---- front splitter: a thin blade that follows the nose outline
    {
        int sp = s.geti(P_SPLITTER);
        if (sp > 0) {
            int p = B.part("body", PK_STATIC, MIR_SAME);
            int mat = sp == 2 ? M_CARBON : M_TRIM_GLOSS;
            int nx = 18, ny = 6;
            float x0 = L.xF + L.Ra * 0.6f, z = L.zBotN - 0.006f;
            for (int side = 0; side < 2; ++side) {
                Grid g; g.resize(nx, ny);
                for (int i = 0; i < nx; ++i) {
                    float x = lerp(x0, L.xN - 0.004f, std::pow(float(i) / (nx - 1), 0.7f));
                    V3 sp3, sn3; float ymax = 0.05f;
                    if (info.sidePoint(x, L.zBotN + 0.02f, sp3, sn3)) ymax = sp3.y;
                    float ext = 0.022f * smoothstep(x0, x0 + 0.25f, x);
                    for (int j = 0; j < ny; ++j) {
                        float y = (ymax + ext) * float(j) / (ny - 1);
                        float xx = x + (i == nx - 1 ? ext : 0.f);
                        SV& v = g.at(i, j);
                        v.p = V3(xx, y, z - (side ? 0.008f : 0.f)); v.n = V3(0, 0, side ? -1.f : 1.f);
                        v.a[A_U] = xx; v.a[A_V] = y;
                    }
                }
                emitGrid(B, p, mat, g);
            }
        }
    }

    // ---- rear wing / lip
    {
        int sp = s.geti(P_SPOILER);
        V3 tp, tn;
        float xw = L.xT + L.capR * 0.6f;
        if (sp == 1 && info.topPoint(xw + 0.04f, 0.0f, tp, tn)) {
            int p = B.part("trunk", PK_TRUNK, MIR_SAME);
            roundBox(B, p, M_CARBON, tp + V3(-0.02f, 0, 0.012f), V3(0.05f, L.hw * 0.68f, 0.008f), 0.007f, 4, normalize(V3(1, 0, 0.25f)), V3(0, 1, 0), normalize(V3(-0.25f, 0, 1)));
        }
        if (sp == 3 && info.topPoint(xw + 0.08f, 0.0f, tp, tn)) {
            int p = B.part("trunk", PK_TRUNK, MIR_SAME);
            float zw = tp.z + 0.24f, xc = tp.x - 0.02f, span = L.hw * 0.86f;
            // airfoil blade as a lathe-free extrusion
            std::vector<V2> foil;
            for (int k = 0; k <= 16; ++k) {
                float t = float(k) / 16;
                foil.push_back({-0.16f * t, 0.018f * std::sin(t * PI) * (1.2f - t)});
            }
            Grid g; g.resize(int(foil.size()) * 2 - 1, 8);
            int nfo = int(foil.size());
            for (int j = 0; j < 8; ++j) {
                float y = span * j / 7.f;
                for (int i = 0; i < g.nu; ++i) {
                    int k = i < nfo ? i : (2 * nfo - 2 - i);
                    float sgn = i < nfo ? 1.f : -1.f;
                    V3 pnt(xc + 0.08f + foil[k].x, y, zw + sgn * foil[k].y - 0.04f * (foil[k].x));
                    g.at(i, j).p = pnt; g.at(i, j).a[A_U] = pnt.x; g.at(i, j).a[A_V] = y;
                }
            }
            g.computeNormals();
            if (g.at(4, 4).n.z < 0) for (auto& v : g.v) v.n = -v.n;
            emitGrid(B, p, M_CARBON, g);
            roundBox(B, p, M_CARBON, V3(xc, span, zw - 0.01f), V3(0.11f, 0.004f, 0.06f), 0.003f, 2);
            for (float yy : {span * 0.62f}) {
                roundBox(B, p, M_TRIM_GLOSS, V3(xc + 0.02f, yy, (zw + tp.z) * 0.5f), V3(0.035f, 0.006f, (zw - tp.z) * 0.5f), 0.005f, 2,
                         normalize(V3(1, 0, 0.35f)), V3(0, 1, 0), normalize(V3(-0.35f, 0, 1)));
            }
        }
    }

    // ---- badges
    {
        V3 tp, tn;
        float xb = L.xN - L.capF * 0.05f;
        (void)xb;
        int p = B.part("badge", PK_STATIC, MIR_NONE);
        float zb = info.zFaceTop - 0.03f;
        V3 fp(L.xN, 0, zb), fn(1, 0, 0);
        // find the front surface point near the centre line
        for (int i = info.grid.nu - 1; i > 0; --i) {
            const SV& a = info.grid.at(i, info.grid.nv - 1);
            if (a.p.z > zb) continue;
        }
        (void)fp; (void)fn; (void)p; (void)tp; (void)tn;
    }

    // ---- engine bay (seen when the hood opens): engine cover, strut towers, battery, coolant tank
    if (L.xHF - L.xC > 0.55f) {
        int pb = B.part("engine_bay", PK_STATIC, MIR_NONE);
        float xm = (L.xC + L.xHF) * 0.5f;
        float zTop = info.prof.at(info.prof.zt, xm) - 0.10f;
        float len = std::min(0.55f, (L.xHF - L.xC) * 0.55f);
        float zb0 = L.zW - 0.05f;
        float hgt = std::max(0.08f, zTop - zb0);
        roundBox(B, pb, M_TRIM_MATTE, V3(xm, 0, zb0 + hgt * 0.5f), V3(len * 0.5f, L.hw * 0.36f, hgt * 0.5f), 0.05f, 6);
        roundBox(B, pb, M_TRIM_GLOSS, V3(xm, 0, zb0 + hgt + 0.012f), V3(len * 0.42f, L.hw * 0.30f, 0.02f), 0.02f, 6);
        roundBox(B, pb, M_CHROME, V3(xm + len * 0.25f, 0, zb0 + hgt + 0.034f), V3(0.05f, L.hw * 0.18f, 0.004f), 0.003f, 2);
        for (float sy : {-1.f, 1.f}) {
            std::vector<V2> tower = {{0.0f, 0.03f}, {0.07f, 0.03f}, {0.09f, 0.0f}, {0.10f, -0.25f}};
            LatheOpts o; o.segs = 20;
            lathe(B, pb, M_UNDERBODY, tower, V3(L.xF - 0.02f, sy * (L.yW - 0.18f), zTop - 0.02f), V3(0, 0, 1), o);
        }
        roundBox(B, pb, M_INT_DARK, V3(L.xC + 0.18f, L.hw * 0.55f, zTop - 0.10f), V3(0.12f, 0.09f, 0.09f), 0.015f, 4);
        roundBox(B, pb, M_PLATE, V3(L.xC + 0.20f, -L.hw * 0.55f, zTop - 0.09f), V3(0.07f, 0.06f, 0.08f), 0.03f, 4);
        roundBox(B, pb, M_UNDERBODY, V3(xm, 0, zb0 - 0.05f), V3((L.xHF - L.xC) * 0.5f, L.hw * 0.75f, 0.01f), 0.008f, 2);
    }

    // ---- interior
    if (opt.interior) {
        int pi = B.part("interior", PK_STATIC, MIR_SAME);
        int pd = B.part("interior_driver", PK_STATIC, MIR_NONE);
        float zf = L.gc + 0.16f;
        float xs = lerp(L.xRF, L.xRR, 0.15f) - 0.05f;   // front seat back
        float ys = L.hw * 0.40f;
        int sm = lod <= 1 ? 6 : 4;
        auto seat = [&](float x, float y, float w, bool bench) {
            // fit the seat under the roof line at this station
            float zRoof = info.prof.at(info.prof.zt, x) - 0.07f;
            float k = clampf((zRoof - zf) / 1.06f, 0.55f, 1.0f);
            float rec = lerp(0.62f, 0.30f, (k - 0.55f) / 0.45f);      // recline: low cars lie back
            float zCush = zf + 0.20f * k;
            float cw = bench ? w : 0.27f;
            roundBox(B, pi, M_INT_MAIN, V3(x + 0.26f, y, zCush), V3(0.26f, cw, 0.065f), 0.05f, sm,
                     normalize(V3(1, 0, 0.12f)), V3(0, 1, 0), normalize(V3(-0.12f, 0, 1)));
            V3 bk = normalize(V3(-rec, 0, 1)), bf = normalize(V3(1, 0, rec));
            float bh = 0.32f * k;
            V3 bc = V3(x - 0.02f, y, zCush + 0.02f) + bk * (bh + 0.01f);
            roundBox(B, pi, M_INT_MAIN, bc, V3(0.07f, cw, bh), 0.055f, sm, bf, V3(0, 1, 0), bk);
            if (!bench) {
                // side bolsters
                for (float sy : {-1.f, 1.f})
                    roundBox(B, pi, M_INT_MAIN, bc + V3(0, sy * (cw - 0.03f), 0) + bf * 0.04f, V3(0.06f, 0.035f, bh * 0.92f), 0.03f, sm, bf, V3(0, 1, 0), bk);
                roundBox(B, pi, M_INT_ACCENT, bc + bf * 0.075f, V3(0.004f, cw * 0.5f, bh * 0.8f), 0.003f, 2, bf, V3(0, 1, 0), bk);
                roundBox(B, pi, M_INT_MAIN, bc + bk * (bh + 0.10f), V3(0.05f, 0.13f, 0.08f * k + 0.01f), 0.035f, sm, bf, V3(0, 1, 0), bk);
                roundBox(B, pi, M_INT_DARK, V3(x + 0.26f, y, zf + 0.06f * k), V3(0.18f, 0.18f, 0.05f * k), 0.02f, 2);
            }
        };
        seat(xs, ys, 0, false);
        bool rearSeats = L.fourDoor || (L.xRR - L.xDK) > 0.0f || L.hatch;
        float xr = xs - 0.85f;
        if (rearSeats && xr > std::max(L.xDK, L.xT + L.capR) + 0.25f) seat(xr, ys * 0.5f, L.hw * 0.62f, true);
        // floor, firewall, dash
        float yW = L.hw - 0.07f;
        roundBox(B, pi, M_INT_DARK, V3((L.xC + std::max(L.xDK, L.xT + L.capR * 0.6f)) * 0.5f, 0, zf), V3((L.xC - std::max(L.xDK, L.xT + L.capR * 0.6f)) * 0.5f, yW, 0.01f), 0.008f, 2);
        float zDash = L.zBelt(L.xC) - 0.02f;
        float xDash = L.xC - 0.18f;
        roundBox(B, pi, M_INT_DARK, V3(xDash, 0, zDash - 0.06f), V3(0.20f, yW, 0.10f), 0.07f, sm);
        roundBox(B, pi, M_INT_MAIN, V3(xDash - 0.10f, 0, zDash - 0.16f), V3(0.05f, yW - 0.02f, 0.04f), 0.03f, sm);
        roundBox(B, pi, M_INT_ACCENT, V3(xDash - 0.16f, 0, zDash - 0.04f), V3(0.012f, yW - 0.04f, 0.010f), 0.006f, 2);
        roundBox(B, pi, M_INT_DARK, V3(xDash + 0.15f, 0, zf + 0.15f), V3(0.06f, yW, 0.18f), 0.04f, 2);
        // centre console + screen (driver-side part, not mirrored)
        roundBox(B, pd, M_INT_DARK, V3(xs + 0.25f, 0, zf + 0.12f), V3(0.36f, 0.09f, 0.12f), 0.04f, sm);
        roundBox(B, pd, M_TRIM_GLOSS, V3(xDash - 0.14f, 0, zDash + 0.05f), V3(0.012f, 0.16f, 0.07f), 0.008f, 2,
                 normalize(V3(1, 0, -0.25f)), V3(0, 1, 0), normalize(V3(0.25f, 0, 1)));
        // steering wheel on the left (driver) side: internal y negative
        V3 sc(xDash - 0.30f, -ys, zDash - 0.05f);
        V3 col = normalize(V3(1, 0, 0.45f));
        std::vector<V3> ring;
        V3 e1(0, 1, 0), e2 = normalize(cross(col, e1));
        for (int k = 0; k <= 36; ++k) { float a = 2 * PI * k / 36; ring.push_back(sc + (e1 * std::cos(a) + e2 * std::sin(a)) * 0.185f); }
        tube(B, pd, M_INT_MAIN, ring, 0.016f, 10, false);
        roundBox(B, pd, M_INT_DARK, sc + col * 0.01f, V3(0.03f, 0.065f, 0.05f), 0.025f, 4, col, e1, e2);
        for (float a : {0.f, PI, -PI * 0.5f}) {
            V3 d = e1 * std::cos(a) + e2 * std::sin(a);
            tube(B, pd, M_INT_DARK, {sc + d * 0.05f, sc + d * 0.175f}, 0.012f, 6, false);
        }
        tube(B, pd, M_INT_DARK, {sc + col * 0.02f, sc + col * 0.30f}, 0.035f, 10, false);
        // instrument binnacle
        roundBox(B, pd, M_TRIM_GLOSS, sc + col * 0.12f + e2 * 0.13f, V3(0.02f, 0.17f, 0.05f), 0.012f, 2, col, e1, e2);
    }
}

} // namespace vg
