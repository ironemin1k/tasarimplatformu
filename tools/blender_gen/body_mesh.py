# tools/blender_gen/body_mesh.py
# Turns a body_surface.Body into one welded, symmetric triangle mesh (left half meshed, then mirrored).
#
# Charts and their shared seams (every seam is sampled once, in 3D, and handed to both charts):
#
#           TOP  (l = centre line arclength, u = section arclength from the centre line)
#    rear edge |  shoulder seam E(z)                               | front edge
#           REAR (sigma, v)  |  SIDE (z, v = profile arclength)    |  FRONT (sigma, v)
#                       z_rc column                          z_fc column
#
# Feature lines (glass outlines, panel gaps, door cuts) are constraint polylines inside the charts. Face
# labels come from region polygons, so a face is glass, paint, gap, hood, door ... with no stair steps.

import math
import numpy as np
from chart_mesher import Chart, resample_polyline, pip
from body_surface import sstep, smin, arclen
from body_features import GAP


# ----------------------------------------------------------------------------------------- helpers
def contour_closed(F, xs, ys, level=0.0):
    """Marching squares on F[j, i] (ys[j], xs[i]); returns the longest closed contour of F == level
    as an (N,2) array of (x, y), or None. F must be < level outside (the region is F > level)."""
    F = np.asarray(F, float) - level
    ny, nx = F.shape
    segs = {}
    def interp(a, b, fa, fb):
        t = fa / (fa - fb)
        return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
    pts_edges = []
    # edge id: ('h', j, i) between (i,j)-(i+1,j); ('v', j, i) between (i,j)-(i,j+1)
    for j in range(ny - 1):
        f00 = F[j, :-1]; f10 = F[j, 1:]; f01 = F[j + 1, :-1]; f11 = F[j + 1, 1:]
        code = (f00 > 0) * 1 + (f10 > 0) * 2 + (f11 > 0) * 4 + (f01 > 0) * 8
        idx = np.nonzero((code != 0) & (code != 15))[0]
        for i in idx:
            c = int(code[i])
            e = {}
            a00 = (xs[i], ys[j]); a10 = (xs[i + 1], ys[j]); a01 = (xs[i], ys[j + 1]); a11 = (xs[i + 1], ys[j + 1])
            v00, v10, v01, v11 = F[j, i], F[j, i + 1], F[j + 1, i], F[j + 1, i + 1]
            E = {}
            if (v00 > 0) != (v10 > 0): E["b"] = (("h", j, i), interp(a00, a10, v00, v10))
            if (v10 > 0) != (v11 > 0): E["r"] = (("v", j, i + 1), interp(a10, a11, v10, v11))
            if (v01 > 0) != (v11 > 0): E["t"] = (("h", j + 1, i), interp(a01, a11, v01, v11))
            if (v00 > 0) != (v01 > 0): E["l"] = (("v", j, i), interp(a00, a01, v00, v01))
            ks = list(E.keys())
            if len(ks) == 2:
                pairs = [(ks[0], ks[1])]
            elif len(ks) == 4:
                ctr = 0.25 * (v00 + v10 + v01 + v11)
                if (c == 5) == (ctr > 0):
                    pairs = [("b", "r"), ("t", "l")] if c == 5 else [("b", "l"), ("t", "r")]
                else:
                    pairs = [("b", "l"), ("t", "r")] if c == 5 else [("b", "r"), ("t", "l")]
            else:
                continue
            for p, q in pairs:
                ida, pa = E[p]
                idb, pb = E[q]
                segs.setdefault(ida, [pa, []])[1].append(idb)
                segs.setdefault(idb, [pb, []])[1].append(ida)
    # chain
    seen = set()
    best = None
    for start in segs:
        if start in seen:
            continue
        chain = [start]
        seen.add(start)
        prev, cur = None, start
        closed = False
        while True:
            nb = [n for n in segs[cur][1] if n != prev]
            if not nb:
                break
            nxt = nb[0]
            if nxt == start:
                closed = True
                break
            if nxt in seen:
                break
            seen.add(nxt)
            chain.append(nxt)
            prev, cur = cur, nxt
        if closed and (best is None or len(chain) > len(best)):
            best = chain
    if best is None:
        return None
    return np.array([segs[k][0] for k in best])


def smooth_closed(P, iters=2):
    P = np.asarray(P, float)
    for _ in range(iters):
        P = 0.25 * np.roll(P, 1, axis=0) + 0.5 * P + 0.25 * np.roll(P, -1, axis=0)
    return P


def clip_halfplane_x(P, x0=0.0):
    """Sutherland-Hodgman clip of polygon P (N,2 with col 0 = x) to x >= x0."""
    out = []
    n = len(P)
    for i in range(n):
        a, b = P[i], P[(i + 1) % n]
        ia, ib = a[0] >= x0, b[0] >= x0
        if ia:
            out.append(a)
        if ia != ib:
            t = (x0 - a[0]) / (b[0] - a[0])
            q = a + (b - a) * t
            q[0] = x0
            out.append(q)
    return np.array(out)


def resample_closed(P, h):
    P = np.asarray(P, float)
    Q = np.vstack([P, P[:1]])
    s = arclen(Q)
    n = max(8, int(math.ceil(s[-1] / h)))
    t = np.linspace(0.0, s[-1], n + 1)[:-1]
    return np.stack([np.interp(t, s, Q[:, 0]), np.interp(t, s, Q[:, 1])], axis=1)


# ----------------------------------------------------------------------------------------- adaptive sampling
H_MIN, H_MAX, THETA = 0.005, 0.030, 0.11


def curvature_spacing(P, s, h_min=H_MIN, h_max=H_MAX, theta=THETA):
    """Spacing along a dense curve P (N,k) with arclength s: theta / curvature, clamped."""
    P = np.asarray(P, float)
    ds = np.maximum(np.gradient(s), 1e-9)
    t = np.gradient(P, axis=0) / ds[:, None]
    t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-12)
    k = np.linalg.norm(np.gradient(t, axis=0), axis=1) / ds
    # spread high curvature a little so the refinement starts before the bend
    w = max(1, int(0.012 / max(float(np.median(ds)), 1e-4)))
    if w > 1:
        kp = np.pad(k, w, mode="edge")
        k = np.max(np.stack([kp[i:i + len(k)] for i in range(2 * w + 1)]), axis=0)
    return np.clip(theta / np.maximum(k, 1e-6), h_min, h_max)


def adaptive_positions(s, spacing, margin=0.5, anchor=None):
    """Positions along [s0, s1] distributed with the local spacing; end points excluded.
    anchor: a position that is hit exactly, so neighbouring rows line up along a crease."""
    inv = 1.0 / spacing
    n = np.concatenate([[0.0], np.cumsum(0.5 * (inv[1:] + inv[:-1]) * np.diff(s))])
    N = int(round(n[-1]))
    if N < 2:
        return np.zeros(0), np.zeros(0)
    if anchor is None:
        k = np.arange(1, N) * (n[-1] / N)
    else:
        na = float(np.interp(anchor, s, n))
        k = na + np.arange(-int(na), int(n[-1] - na) + 1)
    pos = np.interp(k, n, s)
    sp = np.interp(pos, s, spacing)
    keep = (pos - s[0] > margin * sp) & (s[-1] - pos > margin * sp)
    return pos[keep], sp[keep]


# ----------------------------------------------------------------------------------------- builder
def _cross_unit(a, b):
    n = np.nan_to_num(np.cross(a, b))                     # the very tip of the nose has no width: the end chart gives it
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


# Normals come from the surface functions, not from the triangles: averaging the faces around a vertex of an
# irregular mesh leans the normal by up to a degree, and that shows as a comb along every highlight.
EPS_L = 0.002      # half step along the body, metres
EPS_A = 0.006      # half step of the cosine parameter across it (about 2 mm)


class BodyMesher:
    def __init__(self, body, h=0.024, hc=0.012):
        self.b = body
        self.h = h
        self.hc = hc
        b = body
        # ---- shared seam samples -------------------------------------------------------------
        # shoulder seam: z from z_rc to z_fc, plus special z values (door cuts) inserted exactly
        self.special_z = []

    def add_special_z(self, zs):
        self.special_z.extend(zs)

    # ..................................................................... seams
    def _top_rows(self):
        """Row positions (centre-line arclength) of the TOP chart, refined where the long lines bend.
        The shoulder seam and the side chart columns use the same stations, so the triangles on both
        sides of the seam line up (no zig-zag highlight along the shoulder)."""
        b = self.b
        l0, l1 = float(b.ell(b.z_tail_top)), float(b.ell(b.z_nose_top))
        ls = np.linspace(l0, l1, 1500)
        zs = b.z_of_ell(ls)
        sp = np.full(len(ls), 0.016)
        for fx in (0.0, 0.2, 0.4, 0.55, 0.7, 0.8, 0.88):
            xx = np.minimum(fx * b.x_gh, b.x_e(zs) - 0.02)
            yy = b.top_y(xx, zs)
            sp = np.minimum(sp, curvature_spacing(np.stack([zs, yy], 1), ls, h_max=0.016))
        # the shoulder line itself
        yy = b.y_e(zs)
        xx = b.x_e(zs)
        sp = np.minimum(sp, curvature_spacing(np.stack([zs, yy, xx], 1), ls, h_max=0.016))
        rows, rsp = adaptive_positions(ls, sp, margin=0.3)
        self.rows_l, self.rows_sp = rows, rsp

    def _shoulder_samples(self):
        b = self.b
        zr = b.z_of_ell(self.rows_l)
        zs = np.concatenate([[b.z_rc], zr[(zr > b.z_rc + 0.004) & (zr < b.z_fc - 0.004)], [b.z_fc]])
        sp = [z for z in self.special_z if b.z_rc < z < b.z_fc]
        if sp:
            keep = [z for z in zs if min(abs(z - q) for q in sp) > 0.004]
            zs = np.array(sorted(set(keep) | set(sp)))
        pts = np.array([[*b.E(z), z] for z in zs])
        return zs, pts

    def _column_samples(self, z):
        b = self.b
        xs, ys, v = b.side_profile(z)
        sp = curvature_spacing(np.stack([xs, ys], 1), v, h_max=self.hc)
        pos, _ = adaptive_positions(v, sp, margin=0.3)
        vs = np.concatenate([[0.0], pos, [v[-1]]])
        pts = np.stack([np.interp(vs, v, xs), np.interp(vs, v, ys), np.full_like(vs, z)], axis=1)
        pts[-1] = [*b.E(z), z]
        return vs, pts

    def _end_top_samples(self, ec, special=()):
        """Top edge of an end chart, phi 0 -> 1, sampled at ~hc 3D spacing (plus the special phis, exactly).
        Returns phis, pts."""
        ph = np.linspace(0.0, 1.0, 1200)
        P = np.array([ec.points(p, np.array([1.0]))[0] for p in ph])
        s = arclen(P)
        n = max(8, int(math.ceil(s[-1] / self.hc)))
        st = np.linspace(0.0, s[-1], n + 1)
        phis = np.interp(st, s, ph)
        phis[0], phis[-1] = 0.0, 1.0
        if len(special):
            tol = 0.35 * self.hc / s[-1]
            keep = [p for p in phis if min(abs(p - q) for q in special) > tol or p in (0.0, 1.0)]
            phis = np.array(sorted(set(keep) | set(special)))
        pts = np.array([ec.points(p, np.array([1.0]))[0] for p in phis])
        pts[-1][0] = 0.0
        return phis, pts

    # ..................................................................... charts
    def side_chart(self, sh_z, sh_pts, colF, colR):
        b = self.b
        D = b.d

        def mp(uv):
            out = np.empty((len(uv), 3))
            zs = uv[:, 0]
            for z in np.unique(zs):
                m = zs == z
                xs, ys, vv = b.side_profile(z)
                v = uv[m, 1]
                out[m, 0] = np.interp(v, vv, xs)
                out[m, 1] = np.interp(v, vv, ys)
                out[m, 2] = z
            return out

        def nrm(uv):
            z = uv[:, 0]
            y = np.empty(len(uv))
            for q in np.unique(z):
                m = z == q
                _, ys, vv = b.side_profile(q)
                y[m] = np.interp(uv[m, 1], vv, ys)
            yl, ye = b.y_low(z), b.y_e(z)
            th = np.arccos(np.clip(1.0 - 2.0 * (y - yl) / (ye - yl), -1.0, 1.0))

            def pt(zz, tt):
                lo, hi = b.y_low(zz), b.y_e(zz)
                yy = lo + (hi - lo) * (0.5 - 0.5 * np.cos(np.clip(tt, 0.0, math.pi)))
                return np.stack([b.X(zz, yy), yy, zz], axis=1)
            return _cross_unit(pt(z + EPS_L, th) - pt(z - EPS_L, th), pt(z, th + EPS_A) - pt(z, th - EPS_A))

        ch = Chart("side", mp, self.h, self.hc)
        ch.normal_fn = nrm

        def pts_fn():
            out, spc = [], []
            hz = 0.016
            zs = sh_z[1:-1]
            for z in zs:
                xs, ys, vv = b.side_profile(z)
                sp = curvature_spacing(np.stack([xs, ys], 1), vv)
                pos, ps = adaptive_positions(vv, sp)
                for v, q in zip(pos, ps):
                    out.append((z, v)); spc.append(min(q, hz))
            return np.array(out), np.array(spc)
        ch.points_fn = pts_fn
        # boundary: bottom (with arch notches) rear->front, front column up, shoulder front->rear, rear column down
        bnd, ex = [], []
        def arch_poly(axle):
            zh = b.zF if axle == 0 else b.zR
            yh = D["rf"] if axle == 0 else D["rr"]
            R = D["Raf"] if axle == 0 else D["Rar"]
            p = 2.0 + 1.4 * D["arch_trap"]
            pts = []
            # rear foot -> over the top -> front foot (z increasing)
            ylo = float(b.y_low(zh - R))
            n0 = max(2, int((yh - ylo) / self.hc))
            for k in range(n0):
                pts.append((zh - R, ylo + (yh - ylo) * k / n0))
            na = max(24, int(math.pi * R / self.hc))
            for k in range(na + 1):
                t = math.pi * (1.0 - k / na)                    # pi -> 0
                c, s = math.cos(t), math.sin(t)
                rr = 1.0 / (abs(c) ** p + abs(s) ** p) ** (1.0 / p)
                pts.append((zh + R * c * rr, yh + R * s * rr))
            ylo2 = float(b.y_low(zh + R))
            for k in range(1, n0 + 1):
                pts.append((zh + R, yh + (ylo2 - yh) * k / n0))
            return [(z, b.side_v_of_y(z, y)) for z, y in pts]
        # bottom
        z_cut = [(b.zR - D["Rar"], b.zR + D["Rar"], 1), (b.zF - D["Raf"], b.zF + D["Raf"], 0)]
        z = b.z_rc
        segs = [(b.z_rc, z_cut[0][0]), (z_cut[0][1], z_cut[1][0]), (z_cut[1][1], b.z_fc)]
        for si, (z0, z1) in enumerate(segs):
            n = max(2, int((z1 - z0) / self.hc))
            for k in range(n):
                bnd.append((z0 + (z1 - z0) * k / n, 0.0)); ex.append(None)
            if si < 2:
                ap = arch_poly(z_cut[si][2])
                for q in ap[:-1]:
                    bnd.append(q); ex.append(None)
        # front column (z_fc) bottom -> top
        vF, pF = colF
        for k in range(len(vF) - 1):
            bnd.append((b.z_fc, vF[k])); ex.append(pF[k])
        # shoulder front -> rear
        for k in range(len(sh_z) - 1, 0, -1):
            z = sh_z[k]
            bnd.append((z, b.side_profile(z)[2][-1])); ex.append(sh_pts[k])
        # rear column top -> bottom
        vR, pR = colR
        for k in range(len(vR) - 1, 0, -1):
            bnd.append((b.z_rc, vR[k])); ex.append(pR[k])
        ch.set_boundary(np.array(bnd), ex)
        return ch

    def top_chart(self, sh_z, sh_pts, fe, re):
        b = self.b

        def mp(uv):
            out = np.empty((len(uv), 3))
            ls = uv[:, 0]
            for l in np.unique(ls):
                m = ls == l
                z = float(b.z_of_ell(l))
                s = b.section(z)
                u = np.clip(uv[m, 1], 0.0, s["L"])
                x = np.interp(u, s["u"], s["x"])
                y = np.interp(u, s["u"], s["y"])
                out[m, 0] = x
                # on the surface itself, not on the chord between two samples (the last step belongs to the shoulder)
                out[m, 1] = np.where(x < s["x"][-2], b.top_y(x, z), y)
                out[m, 2] = z
            return out

        def nrm(uv):
            z = np.asarray(b.z_of_ell(uv[:, 0]), float)
            x = np.empty(len(uv))
            for q in np.unique(uv[:, 0]):
                m = uv[:, 0] == q
                s = b.section(float(b.z_of_ell(q)))
                x[m] = np.interp(uv[m, 1], s["u"], s["x"])
            w = np.clip(x / np.maximum(b.x_e(z), 1e-6), 0.0, 1.0)

            def pt(zz, ww):
                xx = np.clip(ww, 0.0, 1.0) * b.x_e(zz)
                return np.stack([xx, b.top_y(xx, zz), zz], axis=1)
            # along the car at constant x: at constant w the point would run sideways where the nose and tail round off
            zf, zb = z + EPS_L, z - EPS_L
            along = np.stack([np.zeros_like(x), b.top_y(x, zf) - b.top_y(x, zb), zf - zb], axis=1)
            return _cross_unit(along, pt(z, w + 0.0025) - pt(z, w - 0.0025))

        ch = Chart("top", mp, self.h, self.hc)
        ch.normal_fn = nrm
        # The arc length from the centre line grows with the roof, so a line along the car (the belt under the
        # side glass) runs steeply across the (l, u) plane and triangles would cut it at a slant. The triangles
        # are made in a plane where the belt sits at its distance from the centre line instead.
        gl = np.linspace(float(b.ell(b.z_tail_top)), float(b.ell(b.z_nose_top)), 1600)
        uB = np.empty(len(gl)); xB = np.empty(len(gl))
        for i, l in enumerate(gl):
            s = b.section(float(b.z_of_ell(l)))
            uB[i] = s["uB"]; xB[i] = np.interp(s["uB"], s["u"], s["x"])

        def warp(uv, inv=False):
            uv = np.asarray(uv, float)
            a, c = np.interp(uv[:, 0], gl, uB), np.interp(uv[:, 0], gl, xB)
            if inv:
                a, c = c, a
            r = np.where(a > 1e-3, c / np.maximum(a, 1e-3), 1.0)
            v = np.where(uv[:, 1] < a, uv[:, 1] * r, uv[:, 1] + (c - a))
            return np.stack([uv[:, 0], v], axis=1)
        ch.warp = (warp, lambda q: warp(q, True))

        def pts_fn():
            rows, rsp = self.rows_l, self.rows_sp
            out, spc = [], []
            for l, q in zip(rows, rsp):
                z = float(b.z_of_ell(l))
                sec = b.section(z)
                spu = curvature_spacing(np.stack([sec["x"], sec["y"]], 1), sec["u"])
                pos, ps = adaptive_positions(sec["u"], spu, anchor=sec["uB"] if sec["has_gh"] else None)
                for u, w in zip(pos, ps):
                    out.append((l, u)); spc.append(min(w, q))
            return np.array(out), np.array(spc)
        ch.points_fn = pts_fn
        bnd, ex = [], []
        # centre line tail -> nose
        l0, l1 = float(b.ell(b.z_tail_top)), float(b.ell(b.z_nose_top))
        n = int((l1 - l0) / self.hc)
        for k in range(n):
            l = l0 + (l1 - l0) * k / n
            bnd.append((l, 0.0)); ex.append(None)
        # front edge: centre -> corner (fe phis 0 = corner ... 1 = centre)
        fph, fpts = fe
        for k in range(len(fph) - 1, 0, -1):
            P = fpts[k]
            z = float(P[2])
            bnd.append((float(b.ell(z)), b.top_u_at_x(z, P[0]) if k < len(fph) - 1 else 0.0)); ex.append(P)
        # shoulder: front -> rear
        for k in range(len(sh_z) - 1, -1, -1):
            z = sh_z[k]
            bnd.append((float(b.ell(z)), b.section(z)["L"])); ex.append(sh_pts[k])
        # rear edge: corner -> centre
        rph, rpts = re
        for k in range(1, len(rph)):
            P = rpts[k]
            z = float(P[2])
            bnd.append((float(b.ell(z)), b.top_u_at_x(z, P[0]) if k < len(rph) - 1 else 0.0)); ex.append(P)
        # the first centre-line point duplicates the last rear point (centre at tail)
        bnd = bnd[1:] if abs(bnd[0][0] - bnd[-1][0]) < 1e-9 and abs(bnd[-1][1]) < 1e-9 else bnd
        ex = ex[1:] if len(ex) > len(bnd) else ex
        # nose: drop the centre-line sample that duplicates the front centre point
        ch.set_boundary(np.array(bnd), ex)
        return ch

    def end_chart(self, ec, col, top):
        b = self.b
        S = ec.S_ref

        def mp(uv):
            out = np.empty((len(uv), 3))
            ss = uv[:, 0]
            for s in np.unique(ss):
                m = ss == s
                ph = min(max(s / S, 0.0), 1.0)
                _, vv, tt = ec.profile(ph)
                out[m] = ec.points(ph, np.interp(uv[m, 1], vv, tt))
            return out

        def nrm(uv):
            out = np.empty((len(uv), 3))
            ss = uv[:, 0]
            for s in np.unique(ss):
                m = ss == s
                ph = min(max(s / S, 0.0), 1.0)
                _, vv, tt = ec.profile(ph)
                th = np.arccos(np.clip(1.0 - 2.0 * np.interp(uv[m, 1], vv, tt), -1.0, 1.0))

                def at(p, t):
                    return ec.points(min(max(p, 0.0), 1.0), 0.5 - 0.5 * np.cos(np.clip(t, 0.0, math.pi)))
                out[m] = _cross_unit(at(ph + EPS_L / S, th) - at(ph - EPS_L / S, th), at(ph, th + EPS_A) - at(ph, th - EPS_A))
            return out

        ch = Chart("front" if ec.sgn > 0 else "rear", mp, self.h, self.hc)
        ch.normal_fn = nrm

        def pts_fn():
            out, spc = [], []
            hs = 0.016
            for sg in top[0][1:-1] * S:
                pts, vv, _ = ec.profile(sg / S)
                sp = curvature_spacing(pts, vv)
                pos, ps = adaptive_positions(vv, sp)
                for v, q in zip(pos, ps):
                    out.append((sg, v)); spc.append(min(q, hs))
            return np.array(out), np.array(spc)
        ch.points_fn = pts_fn
        bnd, ex = [], []
        # bottom phi 0 -> 1
        n = max(4, int(S / self.hc))
        for k in range(n):
            bnd.append((S * k / n, 0.0)); ex.append(None)
        # centre column bottom -> top (phi = 1)
        pts1, vv1, _ = ec.profile(1.0)
        n = max(4, int(vv1[-1] / self.hc))
        for k in range(n):
            bnd.append((S, vv1[-1] * k / n)); ex.append(None)
        # top phi 1 -> 0
        phis, tp = top
        for k in range(len(phis) - 1, 0, -1):
            ph = phis[k]
            bnd.append((ph * S, ec.profile(ph)[1][-1])); ex.append(tp[k])
        # side column top -> bottom (phi = 0), shared with the side chart
        vS, pS = col
        yl, ye = ec.yl_end, ec.ye_end
        for k in range(len(vS) - 1, 0, -1):
            tau = (pS[k][1] - yl) / (ye - yl)
            bnd.append((0.0, ec.v_of_tau(0.0, tau) if k < len(vS) - 1 else ec.profile(0.0)[1][-1])); ex.append(pS[k])
        ch.set_boundary(np.array(bnd), ex)
        return ch

    def build_charts(self):
        b = self.b
        self._top_rows()
        sh_z, sh_pts = self._shoulder_samples()
        self.sh_z = sh_z
        colF = self._column_samples(b.z_fc)
        colR = self._column_samples(b.z_rc)
        fe = self._end_top_samples(b.front)
        self.gate_phis = b.gate_phis(GAP) if b.gate else []
        re = self._end_top_samples(b.rear, self.gate_phis)
        # make the three-chart corner points identical
        fe[1][0] = sh_pts[-1]; colF[1][-1] = sh_pts[-1]
        re[1][0] = sh_pts[0]; colR[1][-1] = sh_pts[0]
        self.side = self.side_chart(sh_z, sh_pts, colF, colR)
        self.top = self.top_chart(sh_z, sh_pts, fe, re)
        self.front = self.end_chart(b.front, colF, fe)
        self.rear = self.end_chart(b.rear, colR, re)
        return [self.side, self.top, self.front, self.rear]


# ----------------------------------------------------------------------------------------- full half body
def build_half(body, h=0.024, hc=0.012):
    """Left half of the body: welded vertices (N,3), triangles (M,3), face labels (M,), stations, charts, surface normals (N,3)."""
    import body_features as bf
    st = bf.stations(body)
    ms = BodyMesher(body, h, hc)
    sp = [st["z_df"], st["z_dr"]] + ([st["z_B"]] if st["z_B"] is not None else [])
    ms.add_special_z([z + s * bf.GAP / 2 for z in sp for s in (-1, 1)])
    charts = ms.build_charts()
    bf.top_features(body, ms.top, st, body.d["style"], ms)
    if body.gate:
        bf.rear_features(body, ms.rear, ms)
    bf.side_features(body, ms.side, st, ms)
    allP, allT, allL, allN = [], [], [], []
    base = 0
    D = body.d
    cz = 0.5 * (D["z_nose"] + D["z_tail"])
    for c in charts:
        c.build()
        # consistent outward winding: compare face normals with the direction away from the car centre
        tri = c.P[c.tris]
        n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        ctr = tri.mean(axis=1)
        out = ctr - np.array([0.0, 0.45 * D["H"], cz])
        if float((n * out).sum()) < 0:
            c.tris = c.tris[:, ::-1].copy()
        # the surface normals look the way the triangles do
        tri = c.P[c.tris]
        fn = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        vn = np.zeros_like(c.P)
        for k in range(3):
            np.add.at(vn, c.tris[:, k], fn)
        if float((vn * c.N).sum()) < 0:
            c.N = -c.N
        allN.append(c.N)
        allP.append(c.P)
        allT.append(c.tris + base)
        allL.append(c.labels)
        base += len(c.P)
    P = np.vstack(allP)
    N = np.vstack(allN)
    T = np.vstack(allT)
    L = np.concatenate(allL)
    # weld identical seam vertices
    key = np.round(P * 1e6).astype(np.int64)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    inv = inv.reshape(-1)
    P = P[first]
    M = np.zeros_like(P)
    np.add.at(M, inv, N)                                  # charts meet tangent: the mean of both sides
    M[np.abs(P[:, 0]) < 1e-6, 0] = 0.0
    N = M / np.maximum(np.linalg.norm(M, axis=1, keepdims=True), 1e-12)
    T = inv[T]
    # report triangles that run against the surface (needles aside): there should be none
    fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    ln = np.linalg.norm(fn, axis=1)
    bad = (ln > 2e-7) & (np.einsum("ij,ij->i", fn, N[T].sum(axis=1)) < 0)
    if bad.any():
        c = P[T[bad]].mean(axis=1)
        print("  mesh: %d turned triangles, e.g. %s" % (int(bad.sum()), np.round(c[0], 3)), flush=True)
    ok = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])
    return P, T[ok], L[ok], st, charts, N
