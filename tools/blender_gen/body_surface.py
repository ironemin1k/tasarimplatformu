# tools/blender_gen/body_surface.py
# Analytic, C1-continuous car body made of four charts that share their boundaries exactly:
#
#   SIDE   x = X(z, y)                      wrap-free flank between the front and rear corners
#   FRONT  plan outline O(phi, tau)         corner + front face, phi = 0 at the side, 1 at the centre line
#   REAR   same, behind the rear corner
#   TOP    sections at constant z           hood, ledge, greenhouse (windscreen, roof, side glass walls,
#                                           backlight) and deck, from the centre line (u = 0) to the shoulder
#
# Every function is built from smoothstep / elliptic roll / quadratic smooth-min pieces, so the surface has
# no creases except the ones that are deliberately placed on chart borders or panel gaps. Nothing here
# depends on Blender: it is plain numpy and can be unit tested.
#
# Engine coordinates: +X left, +Y up, +Z forward, metres. Only the left half (x >= 0) is described.

import math
import numpy as np


def sstep(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def smin(a, b, k):
    h = np.maximum(k - np.abs(a - b), 0.0) / k
    return np.minimum(a, b) - h * h * k * 0.25


def smax(a, b, k):
    return -smin(-a, -b, k)


def eroll(q):
    """Elliptic quarter roll: 0 at q=0 with zero slope, 1 at q=1 with infinite slope."""
    q = np.clip(q, 0.0, 1.0)
    return 1.0 - np.sqrt(np.maximum(0.0, 1.0 - q * q))


class Pchip:
    """Monotone cubic interpolation (Fritsch-Carlson): no overshoot, C1."""

    def __init__(self, xs, ys):
        x = np.asarray(xs, float)
        y = np.asarray(ys, float)
        h = np.diff(x)
        dlt = np.diff(y) / h
        m = np.zeros_like(y)
        m[0], m[-1] = dlt[0], dlt[-1]
        for i in range(1, len(x) - 1):
            if dlt[i - 1] * dlt[i] <= 0:
                m[i] = 0.0
            else:
                w1, w2 = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]
                m[i] = (w1 + w2) / (w1 / dlt[i - 1] + w2 / dlt[i])
        self.x, self.y, self.m = x, y, m

    def __call__(self, t):
        t = np.clip(np.asarray(t, float), self.x[0], self.x[-1])
        i = np.clip(np.searchsorted(self.x, t) - 1, 0, len(self.x) - 2)
        x0, x1 = self.x[i], self.x[i + 1]
        h = x1 - x0
        s = (t - x0) / h
        h00 = 2 * s ** 3 - 3 * s ** 2 + 1
        h10 = s ** 3 - 2 * s ** 2 + s
        h01 = -2 * s ** 3 + 3 * s ** 2
        h11 = s ** 3 - s ** 2
        return h00 * self.y[i] + h10 * h * self.m[i] + h01 * self.y[i + 1] + h11 * h * self.m[i + 1]


def arclen(pts):
    seg = np.sqrt((np.diff(pts, axis=0) ** 2).sum(axis=1))
    return np.concatenate([[0.0], np.cumsum(seg)])


def resample_poly(pts, s, s_new):
    out = np.empty((len(s_new), pts.shape[1]))
    for k in range(pts.shape[1]):
        out[:, k] = np.interp(s_new, s, pts[:, k])
    return out


class Body:
    def __init__(self, d):
        self.d = d
        D = d
        self.zF, self.zR = D["zF"], D["zR"]
        self.z_fc, self.z_rc = D["z_fc"], D["z_rc"]
        self.k_hdr, self.k_rail = 0.11, 0.065
        self._foot = None
        self.tanA = math.tan(math.radians(D["tumble"]))
        self.sW = 1.0 / math.tan(math.radians(D["ws_rake"]))
        self.sB = 1.0 / math.tan(math.radians(D["bl_rake"]))
        self.ws_crown, self.bk_crown = 0.035, 0.028
        self.x_gh = D["w_base"] * 0.80
        self.wall_curv = 0.8

        # ---- shoulder (side chart top edge) height along z
        z_A = min(D["z_cowl"], self.zF - 0.16)
        z_C = max(min(D["z_blb"], D["z_rhdr"] - 0.15), self.zR + 0.16)
        if z_A - z_C < 0.3:
            m = 0.5 * (z_A + z_C)
            z_A, z_C = m + 0.15, m - 0.15
        dl = D["d_ledge"]
        y_ax_r = max(D["y_fender_r"], min(D["y_belt_r"] - dl, D["y_tt"] + 0.10))
        y_ax_r = min(y_ax_r, D["y_belt_r"] - dl + 0.0)
        zs = [self.z_rc, self.zR, z_C, z_A]
        ys = [D["y_tt"], y_ax_r, D["y_belt_r"] - dl, D["y_belt_f"] - dl]
        self.ye_curve = Pchip(zs, ys)
        self.z_A, self.z_C = z_A, z_C
        # Hood line: one convex power curve from the cowl to the nose tip. Measured cars keep 97-100 % of the
        # belt height above the front axle and lose the rest progressively towards the nose; a line that dives
        # behind the axle and then runs flat reads as a crushed nose.
        self.hl = (z_A, D["y_belt_f"] - dl, float(self.ye_curve.m[-1]), D["z_nose"] - z_A, D["y_hf"], D["hood_pow"])

        # ---- character line under the shoulder: a soft crease that the light catches from lamp to lamp.
        # It keeps clear of the arches; without room above them it fades out.
        zz = np.linspace(self.zF - D["Raf"], self.zF + D["Raf"], 41)
        cl = [float(np.min(self.y_e(zz) - self._arch_y(0, zz)))]
        zz = np.linspace(self.zR - D["Rar"], self.zR + D["Rar"], 41)
        cl.append(float(np.min(self.y_e(zz) - self._arch_y(1, zz))))
        self.crease_off = min(max(0.52 * min(cl), 0.045), 0.092)
        self.crease_k = D["crease"] * float(sstep((self.crease_off - 0.040) / 0.035))

        # ---- lower edge
        zs = [self.z_rc, self.zR, 0.0, self.zF, self.z_fc]
        ys = [D["y_tail_bot"] + 0.025, D["y_sill"] + 0.004, D["y_sill"], D["y_sill"] + 0.004, D["y_chin"] + 0.025]
        self.yl_curve = Pchip(zs, ys)

        self._prof_cache = {}
        self._sec_cache = {}
        self._build_shoulder()
        self.front = EndChart(self, +1)
        self.rear = EndChart(self, -1)
        self._build_edge_loop()
        self._build_centerline()
        self._build_gate()

    # ------------------------------------------------------------------ tailgate
    def _build_gate(self):
        """Hatchback / SUV tailgates run over the rear edge and down the rear face to the bumper. The side
        shut line crosses the seam between TOP and REAR at a fixed half width x; `phis` are the seam samples
        that both charts must share there. `c` converts a step in x into a distance along the skin."""
        self.gate = None
        if not self.d["gate_rear"]:
            return
        x = 0.90 * float(self.sh_x[0])
        ph = np.linspace(0.0, 1.0, 1500)
        P = np.array([self.rear.points(p, np.array([1.0]))[0] for p in ph])
        s = arclen(P)
        i = int(np.argmin(np.abs(P[:, 0] - x)))
        c = float(np.clip(abs(P[i + 3, 0] - P[i - 3, 0]) / (s[i + 3] - s[i - 3]), 0.55, 1.0))
        self.gate = dict(x=x, c=c, tau=0.425, z=float(P[i, 2]))

    def gate_phis(self, gap):
        """phi of the two edges of the tailgate's side gap on the rear edge."""
        ph = np.linspace(0.0, 1.0, 3000)
        xs = np.array([self.rear.points(p, np.array([1.0]))[0][0] for p in ph])
        g = self.gate
        return [float(np.interp(-(g["x"] - k * g["c"] * gap / 2), -xs, ph)) for k in (1, -1)]

    # ------------------------------------------------------------------ side chart
    def y_e(self, z):
        """Shoulder height. Ahead of the front corner it continues as the height of the hood's outer edge."""
        z = np.asarray(z, float)
        zA, yA, mA, Lz, yN, p = self.hl
        dz = np.maximum(z - zA, 0.0)
        hood = yA + mA * dz - (yA + mA * Lz - yN) * (dz / Lz) ** p
        return np.where(z > zA, hood, self.ye_curve(np.clip(z, self.z_rc, zA)))

    def _arch_y(self, axle, z):
        D = self.d
        zh, yh, R = (self.zF, D["rf"], D["Raf"]) if axle == 0 else (self.zR, D["rr"], D["Rar"])
        p = 2.0 + 1.4 * D["arch_trap"]
        return yh + R * np.maximum(1.0 - np.minimum(np.abs(z - zh) / R, 1.0) ** p, 0.0) ** (1.0 / p)

    def crown(self, z):
        """Transverse crown (centre above shoulder) of the hood / deck at z."""
        wh, wd = self.zone(z)
        return self.d["hood_crown"] * wh + self.d["deck_crown"] * wd

    def y_low(self, z):
        return self.yl_curve(np.clip(z, self.z_rc, self.z_fc))

    def w_plan(self, z):
        D = self.d
        z = np.asarray(z, float)
        tf = sstep((z - self.zF) / (self.z_fc - self.zF + 1e-9))
        tr = sstep((self.zR - z) / (self.zR - self.z_rc + 1e-9))
        return D["w_base"] - D["taper_f"] * tf * tf - D["taper_r"] * tr * tr

    def arch_dist(self, axle, z, y):
        """Normalised arch distance: 1.0 on the arch lip (superellipse for SUV / 4x4 arches)."""
        D = self.d
        zh = self.zF if axle == 0 else self.zR
        yh = D["rf"] if axle == 0 else D["rr"]
        R = D["Raf"] if axle == 0 else D["Rar"]
        p = 2.0 + 1.4 * D["arch_trap"]
        a = np.abs(z - zh) / R
        b = np.maximum(y - yh, 0.0) / R
        return (a ** p + b ** p) ** (1.0 / p), R

    def X(self, z, y):
        """Half width of the flank at (z, y). Vectorised."""
        D = self.d
        z = np.asarray(z, float)
        y = np.asarray(y, float)
        yl, ye = self.y_low(z), self.y_e(z)
        h = np.maximum(ye - yl, 0.05)
        hb = np.minimum(0.15, 0.34 * h)
        ht = np.minimum(0.060, 0.20 * h)
        ins_b = D["undercut"] * eroll((yl + hb - y) / hb)
        # the shoulder roll ends tangent to the crowned hood, not flat: a flat end would leave a groove
        # between fender and hood
        m = 2.0 * self.crown(z) / D["w_base"] * D["r_top"] / ht
        ins_t = D["r_top"] * eroll(np.clip((y - (ye - ht)) / ht, 0.0, 1.0) / np.sqrt(1.0 + m * m))
        uc = y - (ye - self.crease_off)
        ins_t = ins_t + self.crease_k * 0.5 * (uc + np.sqrt(uc * uc + 0.009 ** 2))
        # body-side section: widest at ~40 % of the flank height, tucking in towards the shoulder
        s = np.clip((y - yl) / h, 0.0, 1.0)
        A = D.get("side_bulge", 0.026)
        barrel = A * np.clip(1.0 - ((s - 0.40) / 0.60) ** 2, 0.0, 1.0) - A
        wy = sstep((y - yl) / (0.30 * h))                    # flares fade out on the rocker
        fl = 0.0
        for axle, amp, fw in ((0, D["flare_f"], 0.27), (1, D["flare_r"], 0.33)):
            r, R = self.arch_dist(axle, z, y)
            fl = fl + amp * (1.0 - sstep((r - 1.0) * R / fw))
        zm = 0.5 * (self.zF + self.zR) + 0.05 * D["WB"]
        waist = D["waist"] * np.exp(-((z - zm) / (0.34 * D["WB"])) ** 2) * np.sin(np.pi * np.clip((y - yl) / h, 0, 1)) ** 2
        return self.w_plan(z) + fl * wy + barrel - waist - ins_b - ins_t

    def side_profile(self, z):
        """Section of the flank at z from the lower edge (v = 0) to the shoulder. Arrays x, y, v."""
        key = round(float(z), 7)
        p = self._prof_cache.get(key)
        if p is not None:
            return p
        yl, ye = float(self.y_low(z)), float(self.y_e(z))
        n = 240
        t = 0.5 - 0.5 * np.cos(np.linspace(0.0, np.pi, n))
        ys = yl + (ye - yl) * t
        xs = self.X(np.full(n, z), ys)
        pts = np.stack([xs, ys], axis=1)
        v = arclen(pts)
        p = (xs, ys, v)
        if len(self._prof_cache) > 60000:
            self._prof_cache.clear()
        self._prof_cache[key] = p
        return p

    def side_v_of_y(self, z, y):
        xs, ys, v = self.side_profile(z)
        if y <= ys[0]:
            return float(y - ys[0])
        return float(np.interp(y, ys, v))

    def side_point(self, z, v):
        xs, ys, vv = self.side_profile(z)
        if v <= 0.0:
            return (float(xs[0]), float(ys[0] + v), float(z))
        return (float(np.interp(v, vv, xs)), float(np.interp(v, vv, ys)), float(z))

    def E(self, z):
        """Shoulder point (side chart top edge)."""
        ye = float(self.y_e(z))
        return float(self.X(np.array([z]), np.array([ye]))[0]), ye

    # ------------------------------------------------------------------ edge loop and TOP sections
    def _build_shoulder(self):
        self.sh_z = np.linspace(self.z_rc, self.z_fc, 900)
        self.sh_x = np.array([self.E(z)[0] for z in self.sh_z])

    def _build_edge_loop(self):
        fz, fx = self.front.top_edge_plan()          # z ascending from z_fc to nose
        rz, rx = self.rear.top_edge_plan()           # z descending from z_rc to tail
        zs, sx = self.sh_z, self.sh_x
        Z = np.concatenate([rz[::-1][:-1], zs, fz[1:]])
        Xe = np.concatenate([rx[::-1][:-1], sx, fx[1:]])
        self.edge_z, self.edge_x = Z, Xe
        self.z_nose_top, self.z_tail_top = float(Z[-1]), float(Z[0])
        # front / rear edge as z(x) for the distance-to-edge field
        self.fe_x, self.fe_z = fx[::-1], fz[::-1]      # x ascending
        self.re_x, self.re_z = rx[::-1], rz[::-1]

    def x_e(self, z):
        return np.interp(z, self.edge_z, self.edge_x)

    def zone(self, z):
        D = self.d
        wh = sstep((z - (D["z_cowl"] - 0.30)) / 0.30)
        wd = sstep(((D["z_blb"] + 0.25) - z) / 0.25)
        tot = np.maximum(1.0, wh + wd)
        return wh / tot, wd / tot

    def x_sh(self, z):
        """Shoulder half width; constant ahead of / behind the corners (reference width of the crown)."""
        return np.interp(z, self.sh_z, self.sh_x)

    def H(self, x, z):
        D = self.d
        x = np.abs(x)
        wh, wd = self.zone(z)
        wc = 1.0 - wh - wd
        q = np.minimum(x / self.x_sh(z), 1.0)
        y = self.y_e(z) + self.crown(z) * (1.0 - q * q)
        y = y + D["d_ledge"] * wc * sstep((self.x_sh(z) - x) / 0.036)
        # raised centre of the hood: two soft lines that converge from the screen corners to the grille
        t = np.clip((z - self.z_A) / (D["z_nose"] - self.z_A), 0.0, 1.0)
        qd = 0.66 - 0.20 * t
        dome = D["hood_dome"] * (1.0 - 0.90 * sstep(t)) * sstep((z - self.z_A + 0.10) / 0.30)
        return y + dome * sstep((qd + 0.08 - q) / 0.16)

    def gh_taper(self, z):
        D = self.d
        return (D["gh_taper_f"] * sstep((z - (D["z_cowl"] - 0.55)) / 0.55) +
                D["gh_taper_r"] * sstep(((D["z_blb"] + 0.55) - z) / 0.55))

    def x_bw(self, z):
        wh, wd = self.zone(z)
        wc = 1.0 - wh - wd
        wr = 0.036 * wc + 0.15 * wh + 0.12 * wd
        return self.x_e(z) - wr - 0.004 - self.gh_taper(z)

    def W(self, x, z):
        D = self.d
        q = (x / self.x_gh) ** 2
        z_wsb = D["z_cowl"] - D["ws_wrap"] * q
        return D["y_cowl"] + (z_wsb - z) * self.sW - self.ws_crown * q

    def Rf(self, x, z):
        D = self.d
        zm = 0.5 * (D["z_hdr"] + D["z_rhdr"])
        span = 0.5 * D["roof_len"] + 0.35
        y = D["H_roof"] + self.k_hdr * 0.18 - 0.018 * ((z - zm) / span) ** 2
        return y - D["roof_crown"] * (x / self.x_gh) ** 2

    def _bk_foot(self, x):
        """z of the foot of the back window. It keeps clear of the line where the side wall comes round the tail:
        crossing it left a kinked, rippled edge under the glass."""
        D = self.d
        x = np.abs(np.asarray(x, float))
        base = D["z_blb"] + D["bk_wrap"] * (x / self.x_gh) ** 2
        if self._foot is None:
            z = np.linspace(D["z_tail"], D["z_tail"] + 0.60, 1200)
            xb = np.maximum.accumulate(self.x_bw(z))
            xs = np.linspace(0.0, 1.2, 4801)
            zs = np.interp(xs, xb, z)
            sl = np.minimum(np.gradient(zs, xs), 0.55)               # further out the glass goes on straight
            sl = np.where(np.maximum.accumulate(sl) >= 0.55, 0.55, sl)
            sl[0] = 0.0
            for _ in range(3):                                       # an even bend: reflections follow the slope
                w = 241
                pad = np.concatenate([-sl[w // 2:0:-1], sl, np.full(w // 2, sl[-1])])
                c = np.concatenate([[0.0], np.cumsum(pad)])
                sl = (c[w:] - c[:-w]) / w
            zs = zs[0] + np.concatenate([[0.0], np.cumsum(0.5 * (sl[1:] + sl[:-1]) * np.diff(xs))])
            self._foot = (xs, zs + 0.024)
        return smax(base, np.interp(x, *self._foot), 0.03)

    def Bk(self, x, z):
        D = self.d
        q = (x / self.x_gh) ** 2
        return D["y_blb"] + (z - self._bk_foot(x)) * self.sB - self.bk_crown * q

    def Gt(self, x, z):
        return smin(smin(self.W(x, z), self.Rf(x, z), self.k_hdr), self.Bk(x, z), self.k_hdr)

    def wall(self, x, z):
        """Side glass wall: leans in by the tumblehome angle at the belt and a little more towards the roof
        (curved side glass)."""
        xb = self.x_bw(z)
        P = self.H(np.asarray(xb, float), z)
        dl = xb - x
        return P + dl / self.tanA - self.wall_curv * np.maximum(dl, 0.0) ** 2

    @staticmethod
    def _stand(rise, s):
        """Height above the body of a glass plane of slope s that would stand `rise` above it, with a circular
        arc at its foot. A blend that works on height gets tighter with the square of the slope (2-4 mm under a
        steep window, a crease no mesh can follow); the arc is never tighter than 15 mm."""
        s = np.maximum(s, 0.25)
        R = np.clip(0.044 / (s * s), 0.015, 0.10)
        th = np.arctan(s)
        t = R * np.tan(0.5 * th)
        q = rise / s                                                  # distance from the foot
        arc = R - np.sqrt(np.maximum(R * R - np.clip(q + t, 0.0, R) ** 2, 0.0))
        return np.where(q <= -t, 0.0, np.where(q < t * np.cos(th), arc, rise))

    def _belt(self, x, z, h, gt, yw):
        """The glass house standing on the body: roof/screens and side glass, each with a rounded foot."""
        x, z = np.asarray(x, float), np.asarray(z, float)
        e = 0.0015
        g = np.hypot(self.Gt(x + e, z) - self.Gt(x - e, z), self.Gt(x, z + e) - self.Gt(x, z - e)) / (2.0 * e)
        wx = np.abs(self.wall(x + e, z) - self.wall(x - e, z)) / (2.0 * e)
        wz = np.abs(self.wall(x, z + e) - self.wall(x, z - e)) / (2.0 * e)
        a, c = self._stand(gt - h, g), self._stand(yw - h, np.hypot(wx, wz))
        return h + smin(a, c, np.maximum(np.minimum(self.k_rail, 2.0 * np.minimum(a, c)), 1e-9))

    def top_y(self, x, z, parts=False):
        h = self.H(x, z)
        ywall = self.wall(x, z)
        gt = self.Gt(x, z)
        ghw = smin(gt, ywall, self.k_rail)
        y = self._belt(x, z, h, gt, ywall)
        if parts:
            return y, h, gt, ywall, ghw
        return y

    def section(self, z):
        """TOP section at z: dict with x, y, u arrays (centre line -> shoulder) and key positions."""
        key = round(float(z), 7)
        s = self._sec_cache.get(key)
        if s is not None:
            return s
        xe = float(self.x_e(z))
        n = max(24, int(xe / 0.0018))
        xs = np.linspace(0.0, xe, n)
        # even steps along the curve, not across the car: on the steep glass wall 1.8 mm across is 9 mm of height
        u = arclen(np.stack([xs, self.top_y(xs, z)], axis=1))
        xs = np.interp(np.linspace(0.0, u[-1], max(n, int(u[-1] / 0.0016))), u, xs)
        xs[-1] = xe
        y, h, gt, yw, ghw = self.top_y(xs, z, parts=True)
        y[-1] = float(self.H(np.array([xe]), z)[0]) if (z > self.z_fc or z < self.z_rc) else float(self.y_e(z))
        pts = np.stack([xs, y], axis=1)
        u = arclen(pts)
        # key points: rail (glass top meets wall) and belt (wall meets ledge)
        f1 = gt - yw
        f2 = yw - h
        xb = float(self.x_bw(z))
        uB = float(np.interp(min(xb, xe), xs, u))
        uR = uB
        has_gh = bool(np.any(ghw > h + 0.004))
        if has_gh:
            i = np.where((f1[:-1] < 0) & (f1[1:] >= 0))[0]
            if len(i):
                k = i[0]
                t = -f1[k] / (f1[k + 1] - f1[k])
                uR = float(u[k] + t * (u[k + 1] - u[k]))
            j = np.where((f2[:-1] > 0) & (f2[1:] <= 0))[0]
            if len(j):
                k = j[-1]
                t = f2[k] / (f2[k] - f2[k + 1])
                uB = float(u[k] + t * (u[k + 1] - u[k]))
            uR = min(uR, uB)
        s = dict(z=float(z), x=xs, y=y, u=u, L=float(u[-1]), uR=uR, uB=uB, has_gh=has_gh, h=h, gt=gt, yw=yw)
        if len(self._sec_cache) > 30000:
            self._sec_cache.clear()
        self._sec_cache[key] = s
        return s

    def _build_centerline(self):
        zs = np.linspace(self.z_tail_top, self.z_nose_top, 2400)
        yc = self.top_y(np.zeros_like(zs), zs)
        pts = np.stack([zs, yc], axis=1)
        self.cl_z = zs
        self.cl_l = arclen(pts)

    def ell(self, z):
        return np.interp(z, self.cl_z, self.cl_l)

    def z_of_ell(self, l):
        return np.interp(l, self.cl_l, self.cl_z)

    def top_point(self, z, u):
        s = self.section(z)
        u = min(max(u, 0.0), s["L"])
        return (float(np.interp(u, s["u"], s["x"])), float(np.interp(u, s["u"], s["y"])), float(z))

    def top_x_at_u(self, z, u):
        s = self.section(z)
        return float(np.interp(u, s["u"], s["x"]))

    def top_u_at_x(self, z, x):
        s = self.section(z)
        return float(np.interp(x, s["x"], s["u"]))


class EndChart:
    """Front (sgn=+1) or rear (sgn=-1) corner + face. phi: 0 at the side chart, 1 at the centre line.
    tau: 0 at the lower edge, 1 at the top edge."""

    def __init__(self, body, sgn):
        self.b = body
        self.sgn = sgn
        D = body.d
        if sgn > 0:
            self.z_end = body.z_fc
            self.z_tip = D["z_nose"] - D["prow"]
            self.y_bot_c = D["y_chin"]
            self.r_top, self.r_bot = D["r_top_f"], D["r_chin"]
            self.rake, self.bow, self.face = D["front_rake"], D["bow_f"], D["front_face"]
            self.prow = D["prow"]
            self.tau_bump, self.step, self.t_step = 0.32, D["bumper_step"], (0.33, 0.44)
        else:
            self.z_end = body.z_rc
            self.z_tip = D["z_tail"]
            self.y_bot_c = D["y_tail_bot"]
            self.r_top, self.r_bot = D["r_top_r"], D["r_val"]
            self.rake, self.bow, self.face = D["rear_rake"], D["bow_r"], D["rear_face"]
            self.prow = 0.0
            self.tau_bump, self.step, self.t_step = 0.36, 0.8 * D["bumper_step"], ((0.31, 0.40) if D["gate_rear"] else (0.37, 0.47))
        # the face must stay ahead of the corner start: scale the insets down if the overhang is short
        room = abs(self.z_tip - self.z_end) - 0.10
        need = self.r_top + self.rake + self.bow + self.step
        if need > 0.85 * room:
            k = max(0.2, 0.85 * room / need)
            self.r_top *= k
            self.rake *= k
            self.bow *= k
            self.step *= k
        self.yl_end = float(body.y_low(self.z_end))
        self.ye_end = float(body.y_e(self.z_end))
        # The top edge lies on the hood / deck surface: its height is read from there, and the roll above the
        # face ends tangent to the surface's own slope, so hood and nose meet without a shelf or a dent.
        z1 = self.z_tip - sgn * (self.r_top + self.rake + self.step)
        self.y_top_c = float(body.H(np.array([0.0]), z1)[0])
        y2 = float(body.H(np.array([0.0]), z1 - sgn * 0.02)[0])
        self.top_slope = max(0.0, (y2 - self.y_top_c) / 0.02)
        self.top_phi = None
        # corner share of the parameter from the geometry at mid height
        P = self._plan(np.array([0.5]))
        lc = np.linalg.norm(P["Pf"] - P["Ps"]) * 1.12
        lf = P["xff"][0] * 1.02
        self.phi_c = float(lc / (lc + lf))
        self._cache = {}
        self.S_ref = float(lc + lf)
        ph = np.linspace(0.0, 1.0, 400)
        q = np.array([self.points(p, np.array([1.0]))[0] for p in ph])
        yt = np.array([float(body.H(np.array([a[0]]), float(a[2]))[0]) for a in q])
        yt[0] = self.ye_end
        self.top_phi = (ph, yt)

    def y_side(self, tau):
        return self.yl_end + (self.ye_end - self.yl_end) * tau

    def _zc(self, tau):
        """Face centre z at tau (bumper most forward at tau_bump, rolls under at the bottom, back at the top)."""
        h = max(self.y_top_c - self.y_bot_c, 0.1)
        tb = min(0.13 / h, 0.30)
        tt = min(0.11 / h, 0.28)
        ins = self.r_bot * eroll((tb - tau) / tb) + self.r_top * eroll(
            np.clip((tau - (1.0 - tt)) / tt, 0.0, 1.0) / math.hypot(1.0, self.top_slope * self.r_top / (tt * h)))
        ins = ins + self.rake * np.clip((tau - self.tau_bump) / (1.0 - self.tau_bump), 0, 1) ** 2
        ins = ins + 0.025 * np.clip((self.tau_bump - tau) / self.tau_bump, 0, 1) ** 2
        # the bumper stands proud of the upper face: one soft horizontal shoulder across the nose
        ins = ins + self.step * sstep((tau - self.t_step[0]) / (self.t_step[1] - self.t_step[0]))
        return self.z_tip - self.sgn * ins

    def _plan(self, tau):
        b = self.b
        ys = self.y_side(tau)
        ze = np.full_like(ys, self.z_end)
        xs = b.X(ze, ys)
        dz = 1e-3 * self.sgn
        # follow the shoulder as it falls or rises: at constant height the slope is unbounded next to the top edge
        dye = float(b.y_e(self.z_end)) - float(b.y_e(self.z_end - dz))
        dxdz = (xs - b.X(ze - dz, ys - tau * dye)) / dz
        ts = np.stack([dxdz * self.sgn, np.full_like(xs, 1.0) * self.sgn], axis=1)
        ts /= np.linalg.norm(ts, axis=1, keepdims=True)
        zc = self._zc(tau)
        xff = self.face * xs
        Pf = np.stack([xff, zc - self.sgn * self.bow], axis=1)
        tf = np.stack([-np.ones_like(xff), self.sgn * 2.0 * self.bow / xff], axis=1)
        tf /= np.linalg.norm(tf, axis=1, keepdims=True)
        Ps = np.stack([xs, ze], axis=1)
        return dict(Ps=Ps, ts=ts, Pf=Pf, tf=tf, zc=zc, xff=xff)

    def points(self, phi, tau):
        """phi scalar, tau array -> (N,3) points (x, y, z)."""
        tau = np.asarray(tau, float)
        P = self._plan(tau)
        if phi <= self.phi_c:
            t = phi / self.phi_c
            m = np.linalg.norm(P["Pf"] - P["Ps"], axis=1, keepdims=True) * 1.12
            h00 = 2 * t ** 3 - 3 * t ** 2 + 1
            h10 = t ** 3 - 2 * t ** 2 + t
            h01 = -2 * t ** 3 + 3 * t ** 2
            h11 = t ** 3 - t ** 2
            q = h00 * P["Ps"] + h10 * m * P["ts"] + h01 * P["Pf"] + h11 * m * P["tf"]
            x, z = q[:, 0], q[:, 1]
        else:
            t = (phi - self.phi_c) / (1.0 - self.phi_c)
            x = P["xff"] * (1.0 - t)
            z = P["zc"] - self.sgn * self.bow * (1.0 - t) ** 2
        if self.prow:
            # the centre of the nose stands forward and carries the grille: one wide swell that, together with the
            # bow, stays convex all the way across (a narrow step here reads as a dent beside the grille)
            q = x / self.b.sh_x[-1]
            w = sstep((tau - self.t_step[0]) / (self.t_step[1] - self.t_step[0]))
            z = z + self.sgn * self.prow * w * sstep((0.84 - q) / 0.84)
        bl = sstep(phi / max(self.phi_c, 1e-3))
        yb = self.yl_end * (1.0 - bl) + self.y_bot_c * bl
        if self.top_phi is None:
            yt = self.ye_end * (1.0 - bl) + self.y_top_c * bl
        else:
            yt = float(np.interp(phi, *self.top_phi))
        y = yb + (yt - yb) * tau
        return np.stack([x, y, z], axis=1)

    def profile(self, phi):
        key = round(float(phi), 8)
        p = self._cache.get(key)
        if p is not None:
            return p
        n = 150
        tau = 0.5 - 0.5 * np.cos(np.linspace(0.0, np.pi, n))
        pts = self.points(phi, tau)
        v = arclen(pts)
        p = (pts, v, tau)
        if len(self._cache) > 40000:
            self._cache.clear()
        self._cache[key] = p
        return p

    def point(self, phi, v):
        pts, vv, _ = self.profile(phi)
        if v <= 0.0:
            p = pts[0].copy()
            p[1] += v
            return tuple(float(a) for a in p)
        return tuple(float(np.interp(v, vv, pts[:, k])) for k in range(3))

    def v_of_tau(self, phi, tau):
        pts, vv, tt = self.profile(phi)
        return float(np.interp(tau, tt, vv))

    def top_edge_plan(self):
        phis = np.linspace(0.0, 1.0, 700)
        pts = np.array([self.points(p, np.array([1.0]))[0] for p in phis])
        z, x = pts[:, 2], pts[:, 0]
        x[-1] = 0.0
        return z, x

    def eval_xt(self, x, tau):
        """Point on the face/corner at lateral x (0..corner start) and height fraction tau (for bays)."""
        lo, hi = 0.0, 1.0
        for _ in range(40):
            mid = 0.5 * (lo + hi)
            if self.points(mid, np.array([tau]))[0][0] > x:
                lo = mid
            else:
                hi = mid
        return self.points(0.5 * (lo + hi), np.array([tau]))[0], 0.5 * (lo + hi)
