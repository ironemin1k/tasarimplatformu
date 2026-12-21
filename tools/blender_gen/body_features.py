# tools/blender_gen/body_features.py
# Feature layer of the body: glass outlines, frit bands, hood / trunk / tailgate / door cut lines and
# panel gaps. Everything is a level set of a smooth distance-like field evaluated on a fine grid in each
# chart's own 2D domain:
#
#   * the level sets become constraint polylines of the chart triangulation (crisp, smooth edges);
#   * faces are labelled by sampling the same fields at their centroids (no stair steps possible);
#   * every margin is a real surface distance (fields are normalised by their gradient), so pillars,
#     frit bands and shut lines keep their width on every car, whatever its proportions.

import math
import numpy as np
from body_surface import smin, smax

GAP = 0.0045          # panel gap (m)
FRIT = 0.030          # black ceramic band on the glass edge
STEP = 0.005          # field grid spacing


# ----------------------------------------------------------------------------------- field grid
class FieldGrid:
    def __init__(self, A, B):
        self.A = np.asarray(A, float)
        self.B = np.asarray(B, float)
        self.da = self.A[1] - self.A[0]
        self.db = self.B[1] - self.B[0]
        self.F = {}

    def sd(self, F):
        ga, gb = np.gradient(F, self.da, self.db)
        g = np.sqrt(ga * ga + gb * gb)
        return F / np.maximum(g, 0.05)

    def sample(self, F, pts):
        a = (pts[:, 0] - self.A[0]) / self.da
        b = (pts[:, 1] - self.B[0]) / self.db
        i = np.clip(np.floor(a).astype(int), 0, len(self.A) - 2)
        j = np.clip(np.floor(b).astype(int), 0, len(self.B) - 2)
        ta = np.clip(a - i, 0.0, 1.0)
        tb = np.clip(b - j, 0.0, 1.0)
        f00 = F[i, j]; f10 = F[i + 1, j]; f01 = F[i, j + 1]; f11 = F[i + 1, j + 1]
        return (f00 * (1 - ta) * (1 - tb) + f10 * ta * (1 - tb) + f01 * (1 - ta) * tb + f11 * ta * tb)

    def contours(self, F, level=0.0, min_len=0.03):
        """Marching squares. Returns a list of (N,2) polylines in (a, b); closed ones repeat no point."""
        G = np.asarray(F, float) - level
        A, B = self.A, self.B
        na, nb = G.shape
        P = {}
        adj = {}

        def node(key, p):
            if key not in P:
                P[key] = p
                adj[key] = []

        pos = G > 0
        for i in range(na - 1):
            g0 = G[i]; g1 = G[i + 1]
            p0 = pos[i]; p1 = pos[i + 1]
            code = p0[:-1] * 1 + p1[:-1] * 2 + p1[1:] * 4 + p0[1:] * 8
            idx = np.nonzero((code != 0) & (code != 15))[0]
            for j in idx:
                c = int(code[j])
                v00, v10, v11, v01 = g0[j], g1[j], g1[j + 1], g0[j + 1]
                E = {}
                if (v00 > 0) != (v10 > 0):
                    t = v00 / (v00 - v10); E["s"] = (("a", i, j), (A[i] + t * self.da, B[j]))
                if (v10 > 0) != (v11 > 0):
                    t = v10 / (v10 - v11); E["e"] = (("b", i + 1, j), (A[i + 1], B[j] + t * self.db))
                if (v01 > 0) != (v11 > 0):
                    t = v01 / (v01 - v11); E["n"] = (("a", i, j + 1), (A[i] + t * self.da, B[j + 1]))
                if (v00 > 0) != (v01 > 0):
                    t = v00 / (v00 - v01); E["w"] = (("b", i, j), (A[i], B[j] + t * self.db))
                ks = list(E.keys())
                if len(ks) == 2:
                    pairs = [(ks[0], ks[1])]
                elif len(ks) == 4:
                    ctr = 0.25 * (v00 + v10 + v01 + v11)
                    if c == 5:      # (0,0) and (1,1) positive
                        pairs = [("s", "e"), ("n", "w")] if ctr <= 0 else [("s", "w"), ("n", "e")]
                    else:
                        pairs = [("s", "w"), ("n", "e")] if ctr <= 0 else [("s", "e"), ("n", "w")]
                else:
                    continue
                for p, q in pairs:
                    ka, pa = E[p]
                    kb, pb = E[q]
                    node(ka, pa); node(kb, pb)
                    adj[ka].append(kb); adj[kb].append(ka)
        out = []
        seen = set()
        starts = [k for k in adj if len(adj[k]) == 1] + list(adj.keys())
        for s in starts:
            if s in seen:
                continue
            chain = [s]
            seen.add(s)
            prev, cur = None, s
            closed = False
            while True:
                nxt = [n for n in adj[cur] if n != prev]
                if not nxt:
                    break
                n = nxt[0]
                if n == s:
                    closed = True
                    break
                if n in seen:
                    break
                seen.add(n)
                chain.append(n)
                prev, cur = cur, n
            pts = np.array([P[k] for k in chain])
            if len(pts) < 3:
                continue
            L = float(np.sqrt((np.diff(pts, axis=0) ** 2).sum(axis=1)).sum())
            if L < min_len:
                continue
            out.append((pts, closed))
        return out


def resample(pts, closed, h):
    P = np.asarray(pts, float)
    if closed:
        P = np.vstack([P, P[:1]])
    seg = np.sqrt((np.diff(P, axis=0) ** 2).sum(axis=1))
    s = np.concatenate([[0.0], np.cumsum(seg)])
    n = max(3 if closed else 1, int(math.ceil(s[-1] / h)))
    t = np.linspace(0.0, s[-1], n + 1)
    if closed:
        t = t[:-1]
    return np.stack([np.interp(t, s, P[:, 0]), np.interp(t, s, P[:, 1])], axis=1)


def clip_line(pts, inside, snaps):
    """Runs of an open or closed polyline where inside(p) > 0. The ends are moved to the zero crossing, and
    onto the nearest snap point (an existing seam vertex) when one is closer than 6 mm."""
    f = [inside(p) for p in pts]

    def cross(a, b):
        fa, fb = f[a], f[b]
        t = fa / (fa - fb) if fa != fb else 0.5
        q = np.asarray(pts[a]) + (np.asarray(pts[b]) - np.asarray(pts[a])) * t
        k = min(snaps, key=lambda s: float(np.hypot(*(np.asarray(s) - q))))
        return np.asarray(k, float) if np.hypot(*(np.asarray(k) - q)) < 0.006 else q
    runs, cur = [], []
    for k in range(len(pts)):
        if f[k] > 0:
            if not cur and k > 0:
                cur.append(cross(k - 1, k))
            cur.append(pts[k])
        elif cur:
            cur.append(cross(k - 1, k))
            runs.append(np.array(cur)); cur = []
    if cur:
        runs.append(np.array(cur))
    return [r for r in runs if len(r) >= 3]


# ----------------------------------------------------------------------------------- stations
def stations(body):
    """Door / panel stations along z for a resolved body."""
    D = body.d
    zF, zR = body.zF, body.zR
    st = {}
    st["z_df"] = min(zF - D["Raf"] - 0.07, D["z_cowl"] + 0.02)
    if D["doors"] >= 4:
        st["z_dr"] = zR + 0.30 * D["Rar"]
        st["z_B"] = st["z_df"] - 0.53 * (st["z_df"] - st["z_dr"])
    else:
        st["z_dr"] = max(zR + D["Rar"] + 0.10, st["z_df"] - 1.22)
        st["z_B"] = None
    st["y_db"] = D["y_sill"] + 0.07
    return st


# ----------------------------------------------------------------------------------- TOP chart
def top_features(body, chart, st, style, mesher=None):
    b = body
    D = b.d
    is_hatch = D["is_hatch"]
    l0, l1 = float(b.ell(b.z_tail_top)), float(b.ell(b.z_nose_top))
    A = np.arange(l0 - 2 * STEP, l1 + 2 * STEP, STEP)
    Lmax = max(b.section(float(b.z_of_ell(l)))["L"] for l in np.linspace(l0, l1, 60))
    Bv = np.arange(0.0, Lmax + 0.04, STEP)
    G = FieldGrid(A, Bv)
    nA, nB = len(A), len(Bv)
    X = np.empty((nA, nB)); Z = np.empty((nA, nB)); ES = np.empty((nA, nB))
    for i, l in enumerate(A):
        z = float(b.z_of_ell(min(max(l, l0), l1)))
        s = b.section(z)
        u = Bv
        x = np.interp(u, s["u"], s["x"])
        over = u > s["L"]
        x[over] = s["x"][-1] + (u[over] - s["L"])
        X[i] = x
        Z[i] = z
        ES[i] = s["L"] - u
    Hh = b.H(X, Z)
    W = b.W(X, Z)
    Rf = b.Rf(X, Z)
    Bk = b.Bk(X, Z)
    yw = b.wall(X, Z)
    Gt = b.Gt(X, Z)
    sd = G.sd
    sW, sWy, sWH = sd(Rf - W), sd(yw - W), sd(W - Hh)
    sB, sBy, sBH = sd(Rf - Bk), sd(yw - Bk), sd(Bk - Hh)
    sR, sBelt = sd(Gt - yw), sd(yw - Hh)
    big = 10.0
    fz = np.where(X <= b.fe_x[-1], np.interp(X, b.fe_x, b.fe_z), big + Z)
    rz = np.where(X <= b.re_x[-1], np.interp(X, b.re_x, b.re_z), Z - big)
    eF, eR = sd(fz - Z), sd(Z - rz)
    kc = 0.03

    # glass
    a_belt = 0.006
    Gws = smin(smin(sW - 0.045, sWy - 0.050, kc), sWH - 0.012, kc)          # the glass starts above the rounded foot
    Gbk = smin(smin(sB - 0.040, sBy - 0.050, kc), sBH - 0.012, kc)
    Gs = smin(sR - 0.030, sBelt - a_belt, kc)
    pieces = []
    z_df, z_dr, z_B = st["z_df"], st["z_dr"], st["z_B"]
    # a quarter light only when the glasshouse really reaches behind the last door (>= 15 cm of glass)
    zin = Z[Gs > FRIT]
    has_q = len(zin) > 0 and (z_dr - float(zin.min())) > 0.15
    if z_B is not None:
        pieces.append(("glass_sf", z_B, None))
        pieces.append(("glass_sr", z_dr if has_q else None, z_B))
    else:
        pieces.append(("glass_sf", z_dr if has_q else None, None))
    if has_q:
        pieces.append(("glass_sq", None, z_dr))
    Gp = []
    for lab, za, zb in pieces:
        g = Gs
        if za is not None:
            g = smin(g, Z - za, 0.012)
        if zb is not None:
            g = smin(g, zb - Z, 0.012)
        Gp.append((lab, g))

    # panels
    s_side, s_front, s_rear = 0.060, 0.035, 0.035
    Gh = smin(smin(ES - s_side, eF - s_front, 0.06), -sWH - 0.08, 0.05)
    if b.gate:
        # over the rear edge: only the backlight frame and the side shut line bound it here
        # (everything behind the foot of the glass belongs to the gate, right up to the rear edge)
        g = b.gate
        c = g["c"] + (1.0 - g["c"]) * np.clip((Z - g["z"]) / 0.08, 0.0, 1.0)
        lat = (g["x"] - X) / c
        frame = smax(sd(smax(yw, Hh, 0.02) - Bk) - 0.015, sd(Hh - Bk) + 0.045, 0.03)
        Gtr = smin(smin(sB + 0.05, frame, 0.04), lat, 0.05)
    elif is_hatch:
        Gtr = smin(smin(smin(sB + 0.05, sBy - 0.015, 0.04), ES - s_side, 0.05), eR - s_rear, 0.05)
    else:
        Gtr = smin(smin(ES - s_side, eR - s_rear, 0.06), -sBH - 0.06, 0.05)
    Gdz = a_belt - sBelt

    # ---- constraint lines
    lines = []
    def add(F, level, zclip=None):
        for pts, closed in G.contours(F, level):
            if zclip is not None:
                zz = np.array([float(b.z_of_ell(p[0])) for p in pts])
                m = (zz > zclip[0]) & (zz < zclip[1])
                if not m.any():
                    continue
                # keep the longest run inside the clip range
                runs, cur = [], []
                for k in range(len(pts)):
                    if m[k]:
                        cur.append(pts[k])
                    elif cur:
                        runs.append(cur); cur = []
                if cur:
                    runs.append(cur)
                for r in runs:
                    if len(r) > 2:
                        lines.append((resample(np.array(r), False, chart.hc), False))
                continue
            lines.append((resample(pts, closed, chart.hc), closed))
    add(Gws, 0.0); add(Gws, FRIT)
    add(Gbk, 0.0); add(Gbk, FRIT)
    for lab, g in Gp:
        add(g, 0.0); add(g, FRIT)
    add(Gh, GAP / 2); add(Gh, -GAP / 2)
    if b.gate:
        snaps = []
        for ph in mesher.gate_phis:
            q = b.rear.points(ph, np.array([1.0]))[0]
            snaps.append((float(b.ell(q[2])), b.top_u_at_x(float(q[2]), float(q[0]))))

        def ahead_of_edge(p):
            z = float(b.z_of_ell(p[0]))
            return z - float(np.interp(b.top_x_at_u(z, p[1]), b.re_x, b.re_z)) if p[0] > l0 else p[0] - l0
        for lvl in (GAP / 2, -GAP / 2):
            for pts, closed in G.contours(Gtr, lvl):
                for run in clip_line(pts, ahead_of_edge, snaps):
                    r = resample(run, False, chart.hc)
                    r[0], r[-1] = run[0], run[-1]
                    lines.append((r, False))
    else:
        add(Gtr, GAP / 2); add(Gtr, -GAP / 2)
    add(Gdz, 0.0, zclip=(z_dr - 0.03, z_df + 0.03))
    # door cut lines across the ledge: shoulder -> past the belt line
    cuts = [z_df, z_dr] + ([z_B] if z_B is not None else [])
    for zc in cuts:
        for zz in (zc - GAP / 2, zc + GAP / 2):
            l = float(b.ell(zz))
            s = b.section(zz)
            # where does Gdz cross zero along this section?
            row = G.sample(Gdz, np.stack([np.full(nB, l), Bv], axis=1))
            inside = np.nonzero(row > 0)[0]
            u_end = float(Bv[inside.min()]) - 0.02 if len(inside) else s["L"] - 0.12
            u_end = max(0.0, u_end)
            n = max(2, int((s["L"] - u_end) / chart.hc))
            us = np.linspace(s["L"], u_end, n + 1)
            lines.append((np.stack([np.full_like(us, l), us], axis=1), False))
    for pts, closed in lines:
        chart.add_line(pts, closed=closed, resample=False)

    # ---- face labels
    door_ranges = []
    if z_B is not None:
        door_ranges = [("door_f", z_B, z_df), ("door_r", z_dr, z_B)]
    else:
        door_ranges = [("door_f", z_dr, z_df)]

    def label_fn(c):
        n = len(c)
        lab = np.full(n, "body", dtype=object)
        done = np.zeros(n, bool)
        zc_ = np.array([float(b.z_of_ell(a)) for a in c[:, 0]])
        def put(mask, name):
            m = mask & ~done
            lab[m] = name
            done[m] = True
        gws = G.sample(Gws, c)
        put(gws > FRIT, "glass_ws"); put(gws > 0, "frit_ws")
        gbk = G.sample(Gbk, c)
        put(gbk > FRIT, "glass_bk"); put(gbk > 0, "frit_bk")
        for name, g in Gp:
            v = G.sample(g, c)
            put(v > FRIT, name); put(v > 0, name.replace("glass", "frit"))
        gh = G.sample(Gh, c)
        put(gh > GAP / 2, "hood"); put(gh > -GAP / 2, "gap")
        gt = G.sample(Gtr, c)
        put(gt > GAP / 2, "trunk"); put(gt > -GAP / 2, "gap")
        gd = G.sample(Gdz, c) > 0
        for zc in cuts:
            put(gd & (np.abs(zc_ - zc) < GAP / 2), "gap")
        for name, za, zb in door_ranges:
            put(gd & (zc_ > za) & (zc_ < zb), name)
        return lab
    chart.label_fn = label_fn
    return G


# ----------------------------------------------------------------------------------- REAR chart
def rear_features(body, chart, mesher):
    """Lower part of the tailgate: down the rear face at constant width, across above the bumper."""
    b = body
    ec, g = b.rear, b.gate
    S = ec.S_ref
    A = np.linspace(0.0, S, int(math.ceil(S / STEP)) + 1)
    Vmax = max(ec.profile(p)[1][-1] for p in np.linspace(0.0, 1.0, 30))
    Bv = np.arange(0.0, Vmax + 0.05, STEP)
    G = FieldGrid(A, Bv)
    F = np.empty((len(A), len(Bv)))
    for i, a in enumerate(A):
        pts, vv, tau = ec.profile(min(a / S, 1.0))
        x = np.interp(Bv, vv, pts[:, 0])
        y = np.interp(Bv, vv, pts[:, 1]) + np.maximum(Bv - vv[-1], 0.0)
        yg = float(np.interp(g["tau"], tau, pts[:, 1]))
        F[i] = smin((g["x"] - x) / g["c"], y - yg, 0.07)
    snaps = [(ph * S, ec.profile(ph)[1][-1]) for ph in mesher.gate_phis]
    for lvl in (GAP / 2, -GAP / 2):
        for pts, closed in G.contours(F, lvl):
            for run in clip_line(pts, lambda p: ec.profile(min(p[0] / S, 1.0))[1][-1] - p[1], snaps):
                r = resample(run, False, chart.hc)
                r[0], r[-1] = run[0], run[-1]
                chart.add_line(r, closed=False, resample=False)

    def label_fn(c):
        f = G.sample(F, c)
        lab = np.full(len(c), "body", dtype=object)
        lab[f > -GAP / 2] = "gap"
        lab[f > GAP / 2] = "trunk"
        return lab
    chart.label_fn = label_fn


# ----------------------------------------------------------------------------------- SIDE chart
def side_features(body, chart, st, mesher):
    b = body
    D = b.d
    A = np.arange(b.z_rc - 2 * STEP, b.z_fc + 2 * STEP, STEP)
    Vmax = max(b.side_profile(z)[2][-1] for z in np.linspace(b.z_rc, b.z_fc, 40))
    Bv = np.arange(-0.02, Vmax + 0.06, STEP)
    G = FieldGrid(A, Bv)
    nA, nB = len(A), len(Bv)
    Y = np.empty((nA, nB)); Z = np.empty((nA, nB))
    for i, z in enumerate(A):
        zz = min(max(z, b.z_rc), b.z_fc)
        xs, ys, vv = b.side_profile(zz)
        y = np.interp(Bv, vv, ys)
        y = np.where(Bv > vv[-1], ys[-1] + (Bv - vv[-1]), y)
        y = np.where(Bv < 0, ys[0] + Bv, y)
        Y[i] = y
        Z[i] = z
    z_df, z_dr, z_B, y_db = st["z_df"], st["z_dr"], st["z_B"], st["y_db"]
    af, Rf_ = b.arch_dist(0, Z, Y)
    ar, Rr_ = b.arch_dist(1, Z, Y)
    arch = np.minimum((af - 1.0) * Rf_, (ar - 1.0) * Rr_) - 0.035
    bot = G.sd(Y - y_db)
    Fd = smin(np.minimum(z_df - Z, Z - z_dr), smin(bot, arch, 0.05), 0.05)

    specials = [z_df - GAP / 2, z_df + GAP / 2, z_dr - GAP / 2, z_dr + GAP / 2]
    if z_B is not None:
        specials += [z_B - GAP / 2, z_B + GAP / 2]

    def Vtop(z):
        return b.side_profile(z)[2][-1]

    def clip_top(pts):
        """Cut a polyline at the shoulder (v = V(z)); crossing points snap to the special z samples."""
        out_runs, cur = [], []
        inside = [p[1] <= Vtop(p[0]) for p in pts]
        for k in range(len(pts)):
            if inside[k]:
                if not cur and k > 0 and not inside[k - 1]:
                    cur.append(_cross(pts[k - 1], pts[k]))
                cur.append(pts[k])
            else:
                if cur:
                    cur.append(_cross(pts[k - 1], pts[k]))
                    out_runs.append(np.array(cur)); cur = []
        if cur:
            out_runs.append(np.array(cur))
        return out_runs

    def _cross(p, q):
        fp = p[1] - Vtop(p[0]); fq = q[1] - Vtop(q[0])
        t = fp / (fp - fq) if fp != fq else 0.5
        z = p[0] + (q[0] - p[0]) * t
        zs = min(specials, key=lambda s: abs(s - z))
        if abs(zs - z) < 0.003:
            z = zs
        return np.array([z, Vtop(z)])

    for lvl in (GAP / 2, -GAP / 2):
        for pts, closed in G.contours(Fd, lvl):
            if closed:
                chart.add_line(resample(pts, True, chart.hc), closed=True, resample=False)
                continue
            for run in clip_top(pts):
                if len(run) >= 2:
                    # keep the exact end points, resample the middle
                    r = resample(run, False, chart.hc)
                    r[0], r[-1] = run[0], run[-1]
                    chart.add_line(r, closed=False, resample=False)
    if z_B is not None:
        for zz in (z_B - GAP / 2, z_B + GAP / 2):
            xs, ys, vv = b.side_profile(zz)
            v0 = float(np.interp(y_db - GAP / 2 - 0.004, ys, vv))
            n = max(2, int((vv[-1] - v0) / chart.hc))
            vs = np.linspace(v0, vv[-1], n + 1)
            chart.add_line(np.stack([np.full_like(vs, zz), vs], axis=1), closed=False, resample=False)

    def label_fn(c):
        n = len(c)
        lab = np.full(n, "body", dtype=object)
        f = G.sample(Fd, c)
        z = c[:, 0]
        door = f > GAP / 2
        gap = (np.abs(f) <= GAP / 2)
        if z_B is not None:
            gap |= door & (np.abs(z - z_B) < GAP / 2)
            door &= ~gap
            lab[door & (z > z_B)] = "door_f"
            lab[door & (z < z_B)] = "door_r"
        else:
            lab[door] = "door_f"
        lab[gap] = "gap"
        return lab
    chart.label_fn = label_fn
    return G, specials
