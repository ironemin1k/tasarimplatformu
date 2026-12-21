# Valtorre headlamp generator: a catalogue of parts that mix into always-clean headlamps.
#
# A headlamp is a small "genome" (a dict of numbers and choices, a few hundred bytes as JSON):
#   outline   length, inner/outer height, taper, end rounding and slant, sweep, curvature, depth
#   main      main beam: 'projector' (round projector modules), 'reflector' (chrome bowls with
#             a bulb and shield), 'cells' (square micro-lens cells); count, size, style
#   drl       daytime signature: 'bracket', 'brow', 'L', 'ring', 'double'; thickness, inset
#   accent    'matrix' (small chrome cups), 'fins' (satin vertical blades), 'none'
#   turn      sequential amber chip row: count, chip width, height in the lamp
#   finish    bezel colour, lens edge print width
# Every part is placed by fit rules (distance to the lamp's outline, gap to the lens), then the
# finished lamp is checked: no two parts may cut each other and no part may touch the lens; if a
# check fails the parts are shrunk and the lamp is rebuilt. Each lamp brings its own bay: the cut
# line for the body and the pocket (tub) behind it.
#
#   python far_uretici.py --seed 7 --out dir              one lamp: .glb, _yuva.glb, .json
#   python far_uretici.py --mix 7 23 0.5 --out dir         blend of two lamps (t = 0..1)
#   python far_uretici.py --test 200 --out dir             build and check 200 random lamps
#   python far_uretici.py --sheet 1-12 --out dir           render a sheet of lamps
# (bpy module or: blender -b -P far_uretici.py -- --seed 7 --out dir)
import bpy, bmesh, math, os, sys, json, random, itertools, time
from mathutils import Vector
from mathutils.bvhtree import BVHTree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib_mesh import *

# ------------------------------------------------------------------ genome
RANGES = {
    'L': (0.48, 0.66), 'h_in': (0.075, 0.125), 'h_out': (0.038, 0.090), 'taper_pow': (0.6, 2.0),
    'dz_out': (-0.015, 0.030), 'p_end': (2.4, 6.0), 'slant_in': (-0.015, 0.020), 'slant_out': (0.0, 0.050),
    'sweep': (0.050, 0.130), 'vcurv': (0.6, 2.0), 'depth': (0.135, 0.170),
    'main_n': (1, 3), 'main_r': (0.020, 0.034), 'main_span': (0.32, 0.58), 'main_style': (0, 2),
    'drl_h': (0.0040, 0.0075), 'drl_inset': (0.009, 0.013),
    'accent_n': (3, 6), 'turn_n': (8, 14), 'turn_w': (0.008, 0.012), 'turn_z': (-0.6, 0.6),
    'order': (0, 1), 'frit': (1, 3),
}
INTS = {'main_n', 'main_style', 'accent_n', 'turn_n', 'order', 'frit'}
CHOICES = {
    'main': ['projector', 'reflector', 'cells'],
    'drl': ['bracket', 'brow', 'L', 'ring', 'double'],
    'accent': ['matrix', 'fins', 'none'],
    'bezel': ['gunmetal', 'black', 'darkchrome', 'titanium'],
}


def random_genome(seed):
    r = random.Random(seed)
    g = {'seed': seed}
    for k, (a, b) in RANGES.items():
        g[k] = r.randint(a, b) if k in INTS else round(r.uniform(a, b), 4)
    for k, opts in CHOICES.items():
        g[k] = r.choice(opts)
    if g['main'] == 'cells':
        g['main_n'] = r.randint(4, 7)
    return g


def mix_genomes(a, b, t, seed=0):
    """blend: numbers interpolate, choices come from one parent (more often the nearer one)"""
    r = random.Random(seed * 7919 + a.get('seed', 0) * 31 + b.get('seed', 0))
    g = {'seed': f"{a.get('seed')}x{b.get('seed')}@{t}"}
    for k in RANGES:
        v = a[k] + (b[k] - a[k]) * t
        g[k] = int(round(v)) if k in INTS else round(v, 4)
    for k in CHOICES:
        g[k] = b[k] if r.random() < t else a[k]
    if g['main'] == 'cells' and g['main_n'] < 4:
        g['main_n'] = int(round(4 + 3 * t))
    if g['main'] != 'cells' and g['main_n'] > 3:
        g['main_n'] = 2
    return g


# ------------------------------------------------------------------ materials
def materials():
    M = {
        'Lamp_Housing': principled('Lamp_Housing', (0.012, 0.012, 0.013), rough=0.55),
        'Lamp_Reflector': principled('Lamp_Reflector', (0.92, 0.92, 0.93), metallic=1.0, rough=0.04),
        'Lamp_Shroud': principled('Lamp_Shroud', (0.55, 0.56, 0.58), metallic=1.0, rough=0.22),
        'Lamp_Chrome': principled('Lamp_Chrome', (0.9, 0.9, 0.92), metallic=1.0, rough=0.06),
        'Lamp_Black': principled('Lamp_Black', (0.006, 0.006, 0.007), rough=0.25, coat=0.6),
        'Lamp_Frit': principled('Lamp_Frit', (0.004, 0.004, 0.005), rough=0.08, coat=1.0),
        'Glass_Lamp_Outer': principled('Glass_Lamp_Outer', (1, 1, 1), rough=0.0, transmission=1.0, ior=1.58),
        'Glass_Projector': principled('Glass_Projector', (1, 1, 1), rough=0.0, transmission=1.0, ior=1.52),
        'Lamp_DRL': principled('Lamp_DRL', (0.85, 0.86, 0.88), rough=0.35, emission=(1.00, 0.97, 0.92)),
        'Lamp_Low': principled('Lamp_Low', (0.70, 0.72, 0.74), rough=0.15, emission=(1.00, 0.96, 0.90)),
        'Lamp_High': principled('Lamp_High', (0.70, 0.72, 0.74), rough=0.15, emission=(0.92, 0.95, 1.00)),
        'Lamp_Turn_Front': principled('Lamp_Turn_Front', (0.55, 0.42, 0.25), rough=0.15, emission=(1.00, 0.30, 0.00)),
        'Body_Paint': principled('Body_Paint', (0.010, 0.032, 0.029), metallic=0.55, rough=0.30, coat=1.0),
        'Bay_Liner': principled('Bay_Liner', (0.018, 0.018, 0.020), rough=0.75),
    }
    bez = {'gunmetal': ((0.035, 0.037, 0.042), 1.0, 0.34), 'black': ((0.006, 0.006, 0.007), 0.0, 0.20),
           'darkchrome': ((0.09, 0.09, 0.10), 1.0, 0.12), 'titanium': ((0.13, 0.125, 0.12), 1.0, 0.40)}
    for k, (c, met, ro) in bez.items():
        M['Bezel_' + k] = principled('Lamp_Bezel_' + k, c, metallic=met, rough=ro)
    for nm, on in {'Lamp_DRL': 25.0, 'Lamp_Low': 40.0, 'Lamp_High': 55.0, 'Lamp_Turn_Front': 28.0}.items():
        M[nm]['lamp_on'] = on
    return M


# ------------------------------------------------------------------ lamp
class Lamp:
    NU, NV = 72, 18

    def __init__(self, g, shrink=1.0):
        self.g = g = dict(g); self.k = shrink
        # keep the ends from turning into sharp spikes (also after mixing)
        g['slant_out'] = min(g['slant_out'], 0.65 * g['h_out'])
        g['slant_in'] = max(min(g['slant_in'], 0.18 * g['h_in']), -0.14 * g['h_in'])
        self.Y0, self.Y1 = -g['L'] / 2, g['L'] / 2
        self.r_in = min(0.020, g['h_in'] * 0.22)
        self.r_out = min(0.030, g['h_out'] * 0.45)
        bp = []
        NU, NV = self.NU, self.NV
        bp += [(i / NU, 0.0) for i in range(NU)]
        bp += [(1.0, j / NV) for j in range(NV)]
        bp += [(1 - i / NU, 1.0) for i in range(NU)]
        bp += [(0.0, 1 - j / NV) for j in range(NV)]
        self.bp = bp
        self.border = [self.outline(s, t) for (s, t) in bp]

    # outline of the lamp's face in (y, z)
    def h(self, s): g = self.g; return g['h_in'] + (g['h_out'] - g['h_in']) * s ** g['taper_pow']
    def cz(self, s): return self.g['dz_out'] * s
    def v_bot(self, s): return self.cz(s) - self.h(s) / 2
    def v_top(self, s): return self.cz(s) + self.h(s) / 2

    def outline(self, s, t, shrink=1.0):
        g = self.g
        e = abs(2 * t - 1)
        ret = 1 - (1 - e ** g['p_end']) ** (1 / g['p_end'])
        y_in = self.Y0 + self.r_in * ret + g['slant_in'] * t
        y_out = self.Y1 - g['slant_out'] * t - self.r_out * ret
        y = y_in + s * (y_out - y_in)
        z = self.v_bot(s) + t * (self.v_top(s) - self.v_bot(s))
        if shrink != 1.0:
            zc = (self.v_bot(s) + self.v_top(s)) / 2
            y, z = y * shrink, zc + (z - zc) * shrink
        return y, z

    def face_x(self, y, z):
        u = min(max((y - self.Y0) / (self.Y1 - self.Y0), 0.0), 1.2)
        return -self.g['sweep'] * u * u - self.g['vcurv'] * z * z

    def ys(self, s):
        return self.outline(s, 0.5)[0]

    # signed distance from (y, z) to the outline (positive inside)
    def clear(self, y, z):
        B = self.border; n = len(B); inside = False; d = 1e9
        for i in range(n):
            (y0, z0), (y1, z1) = B[i], B[(i + 1) % n]
            if (z0 > z) != (z1 > z) and y < y0 + (z - z0) * (y1 - y0) / (z1 - z0):
                inside = not inside
            dy, dz = y1 - y0, z1 - z0
            L2 = dy * dy + dz * dz or 1e-12
            t = max(0.0, min(1.0, ((y - y0) * dy + (z - z0) * dz) / L2))
            d = min(d, math.hypot(y - (y0 + t * dy), z - (z0 + t * dz)))
        return d if inside else -d

    def margin(self):
        g = self.g
        band = g['drl_inset'] + g['drl_h'] / 2
        if g['drl'] == 'double':
            band = g['drl_inset'] + 1.5 * g['drl_h'] + 0.004
        return band + 0.0035

    def depth_x(self, y, z, radius, front):
        """x of an element's centre so its front stays 8 mm behind the lens's outer face"""
        x0 = self.face_x(y, z)
        delta = 0.0
        for k in range(12):
            a = 2 * math.pi * k / 12
            delta = max(delta, self.face_x(y + radius * math.cos(a), z + radius * math.sin(a)) - x0)
        return x0 - 0.008 - delta - front

    # ---------------------------------------------------------- build
    def build(self, col, M):
        self.col, self.M, self.objs = col, M, []
        self.lens(); self.housing(); self.drl(); self.main(); self.accent_and_turn()
        return self.objs

    def add(self, name, v, f, mats, mid=None, sharp=40, closed=True):
        ob = make_obj(name, v, f, mats, mid, col=self.col, sharp_deg=sharp)
        ob['closed'] = closed
        self.objs.append(ob); return ob

    def lens(self):
        NU, NV = self.NU, self.NV
        verts, faces = [], []
        for i in range(NU + 1):
            for j in range(NV + 1):
                y, z = self.outline(i / NU, j / NV)
                verts.append(Vector((self.face_x(y, z), y, z)))
        faces += grid_faces(NU, NV)
        nb = len(verts)
        verts += [v + Vector((-0.003, 0, 0)) for v in verts[:nb]]
        faces += [f[::-1] for f in grid_faces(NU, NV, base=nb)]
        bp = self.bp; L = len(bp)
        idx = lambda s, t: round(s * NU) * (NV + 1) + round(t * NV)
        grown = offset_loop(self.border, 0.0006)
        mid0 = len(verts)
        for (y, z) in grown:
            verts.append(Vector((self.face_x(y, z) - 0.0015, y, z)))
        for k in range(L):
            k1 = (k + 1) % L
            a, b = idx(*bp[k]), idx(*bp[k1])
            faces.append((b, mid0 + k1, mid0 + k, a))
            faces.append((mid0 + k1, nb + b, nb + a, mid0 + k))
        fr = self.g['frit']
        midx = [0] * (NU * NV) + [1 if (i < fr + 1 or i >= NU - fr - 1 or j < 1 or j >= NV - 1) else 0 for i in range(NU) for j in range(NV)] + [1] * (2 * L)
        self.add('Headlamp_Lens_L', verts, faces, [self.M['Glass_Lamp_Outer'], self.M['Lamp_Frit']], midx, sharp=60)

    def housing_ring(self, s, t, k, K):
        f = k / K
        y0, z0 = offset_loop([self.outline(s, t)], 0)[0] if False else self.outline(s, t)
        # flange 1.5 mm inside the lens outline
        q = self.bp.index((s, t)) if (s, t) in self.bp else None
        if q is not None:
            y0, z0 = offset_loop(self.border, -0.0015)[q] if not hasattr(self, '_in15') else self._in15[q]
        x0 = self.face_x(y0, z0) - 0.0045
        y1, z1 = self.outline(s, t, shrink=0.86)
        u = max((y1 - self.Y0) / (self.Y1 - self.Y0), 0)
        x1 = -self.g['depth'] - 0.52 * self.g['sweep'] * u * u
        w = f ** 1.4
        return Vector((x0 + (x1 - x0) * f, y0 + (y1 - y0) * w, z0 + (z1 - z0) * w))

    def back_x(self, y, z):
        u = max((y - self.Y0) / (self.Y1 - self.Y0), 0)
        return -self.g['depth'] - 0.52 * self.g['sweep'] * u * u

    def housing(self):
        K = 10; bp = self.bp; L = len(bp)
        self._in15 = offset_loop(self.border, -0.0015)
        rings = [[self.housing_ring(s, t, k, K) for (s, t) in bp] for k in range(K + 1)]
        rings += cap_rings(rings[-1], self.back_x, n=8)
        v, f, mid = ring_mesh(rings, mats_per_band=[0] * K + [1] * 8)
        close_with_fan(v, f, mid, rings, 1)
        ob = self.add('Headlamp_Housing_L', v, f, [self.M['Lamp_Housing'], self.M['Bezel_' + self.g['bezel']]], mid)
        solidify_away(ob, 0.002, Vector((-1, 0, 0)), even=False)

    # ---- daytime signature
    def route(self, s0, t0, s1, t1, closed=False):
        bp = self.bp
        q0 = min(range(len(bp)), key=lambda q: abs(bp[q][0] - s0) + abs(bp[q][1] - t0))
        q1 = min(range(len(bp)), key=lambda q: abs(bp[q][0] - s1) + abs(bp[q][1] - t1))
        pts, q = [], q0
        while True:
            pts.append(self.border[q])
            if (not closed and q == q1) or (closed and len(pts) == len(bp)): break
            q = (q + 1) % len(bp)
        return pts

    def inset_path(self, route, d, n=180, closed=False):
        P = [Vector((0, y, z)) for (y, z) in route] + ([Vector((0, *route[0]))] if closed else [])
        Ls = [0.0]
        for a, b in zip(P[:-1], P[1:]): Ls.append(Ls[-1] + (b - a).length)
        R, i = [], 0
        for k in range(n + (0 if closed else 1)):
            dd = Ls[-1] * k / n
            while i < len(Ls) - 2 and Ls[i + 1] < dd: i += 1
            f = (dd - Ls[i]) / max(Ls[i + 1] - Ls[i], 1e-12)
            R.append(P[i].lerp(P[i + 1], min(1.0, f)))
        for _ in range(6):
            m = len(R)
            if closed:
                R = [(R[i - 1] + 2 * R[i] + R[(i + 1) % m]) / 4 for i in range(m)]
            else:
                R = [R[0]] + [(R[i - 1] + 2 * R[i] + R[i + 1]) / 4 for i in range(1, m - 1)] + [R[-1]]
        out = []
        m = len(R)
        if not closed:
            keep = [i for i in range(m) if True]
            lo, hi = 0, m - 1
            def okp(i):
                a = R[max(i - 1, 0)]; b = R[min(i + 1, m - 1)]; t = (b - a).normalized()
                p = R[i] + Vector((0, -t.z, t.y)) * d
                return self.clear(p.y, p.z) >= d - 0.0015 and self.clear(p.y, p.z) <= d + 0.004
            while lo < hi and not okp(lo): lo += 1
            while hi > lo and not okp(hi): hi -= 1
            R = R[max(lo, 0):hi + 1]; m = len(R)
        for i in range(m):
            a = R[(i - 1) % m] if closed else R[max(i - 1, 0)]
            b = R[(i + 1) % m] if closed else R[min(i + 1, m - 1)]
            t = (b - a).normalized()
            p = R[i] + Vector((0, -t.z, t.y)) * d
            out.append(Vector((self.face_x(p.y, p.z) - 0.012, p.y, p.z)))
        return out

    def drl(self):
        g = self.g; d = g['drl_inset']; sec = rounded_rect(0.0055 if False else g['drl_h'], 0.004, 0.0015, seg=3)
        paths = []
        if g['drl'] == 'bracket':
            paths.append((self.inset_path(self.route(g['main_span'] * 0.85, 0.0, 0.10, 1.0), d), False))
        elif g['drl'] == 'brow':
            paths.append((self.inset_path(self.route(0.97, 1.0, 0.05, 1.0), d), False))
        elif g['drl'] == 'L':
            paths.append((self.inset_path(self.route(1.0, 0.15, 0.06, 1.0), d), False))
        elif g['drl'] == 'ring':
            paths.append((self.inset_path(self.route(0.0, 0.0, 0.0, 0.0, closed=True), d, n=240, closed=True), True))
        elif g['drl'] == 'double':
            paths.append((self.inset_path(self.route(0.97, 1.0, 0.05, 1.0), d), False))
            paths.append((self.inset_path(self.route(0.90, 1.0, 0.14, 1.0), d + g['drl_h'] + 0.004), False))
        parts = [sweep(p, sec, closed=c, up=Vector((1, 0, 0))) for p, c in paths]
        v, f = merge(parts)
        self.add('Lamp_DRL_L', v, f, [self.M['Lamp_DRL']], sharp=50)

    # ---- main beam
    def zone_points(self, s0, s1, n):
        ys = [self.ys(s0 + (s1 - s0) * (i + 0.5) / n) for i in range(n)]
        zs = [self.cz(s0 + (s1 - s0) * (i + 0.5) / n) for i in range(n)]
        return ys, zs

    def fit_radius(self, y, z, want):
        return min(want, self.clear(y, z) - self.margin())

    def main(self):
        g = self.g; M = self.M
        s0, s1 = 0.05, g['main_span']
        # first the asked type and size, then smaller, then fall back to small cells
        for kind, rmin, s1 in ((g['main'], 0.013 if g['main'] != 'cells' else 0.006, g['main_span']),
                               (g['main'], 0.010 if g['main'] != 'cells' else 0.005, max(g['main_span'], 0.55)),
                               ('cells', 0.0045, max(g['main_span'], 0.62))):
            n = g['main_n'] if kind == g['main'] else 4
            while n > 0:
                ys, zs = self.zone_points(s0, s1, n)
                pitch = (ys[1] - ys[0]) if n > 1 else 1.0
                r = min(g['main_r'] * self.k, pitch / 2 - 0.006)
                if kind == 'cells':
                    r = min(r, pitch / 2 - 0.003)
                r = min([r] + [self.fit_radius(y, z, r) / (1.25 if kind == 'cells' else 1.06) for y, z in zip(ys, zs)])
                if r >= rmin:
                    break
                n -= 1
            if n > 0:
                break
        self.main_kind = kind; self.main_s1 = s1
        self.main_r_used, self.main_n_used = r, n
        if n == 0:
            return
        if kind == 'projector':
            self.projectors(ys, zs, r)
        elif kind == 'reflector':
            self.reflectors(ys, zs, r)
        else:
            self.cells(ys, zs, r)

    def projectors(self, ys, zs, R):
        M = self.M; st = self.g['main_style']; k = R / 0.034
        refl, shr, gls, emi = [], [], [], []
        for i, (y, z) in enumerate(zip(ys, zs)):
            c = Vector((self.depth_x(y, z, R + 0.0015, 0.021 * k), y, z))
            r_lens, r_bowl = 0.026 * k, R
            prof = [(-0.055 * k + 0.050 * k * (j / 12) ** 0.55, r_bowl * (j / 12) ** 0.5 if j else 0.0) for j in range(13)]
            prof += [(x - 0.0015, r + 0.0015) for (x, r) in reversed(prof[1:])] + [(-0.055 * k - 0.0032, 0.0)]
            refl.append(lathe(prof, c))
            sh = [(-0.004 * k, r_bowl + 0.0015), (0.000, r_bowl + 0.0015), (0.004 * k, r_lens + 0.0045 * k), (0.012 * k, r_lens + 0.0040 * k),
                  (0.014 * k, r_lens + 0.0022 * k), (0.0138 * k, r_lens + 0.0010), (0.008 * k, r_lens + 0.0010), (0.001 * k, r_bowl - 0.0005),
                  (-0.004 * k, r_bowl - 0.0005)]
            if st == 1:   # thin ring
                sh = [(-0.004 * k, r_bowl + 0.0012), (0.0138 * k, r_lens + 0.0022 * k), (0.0136 * k, r_lens + 0.0010),
                      (-0.004 * k, r_bowl - 0.0005)]
            shr.append(lathe_loop(sh, c))
            gl = [(0.0105 * k + 0.0105 * k * (1 - (r / r_lens) ** 2) ** 0.9, r) for r in
                  [0.0] + [(r_lens - 0.0004) * math.sin(j / 12 * math.pi / 2) for j in range(1, 13)]]
            gl += [(0.0095 * k, r_lens - 0.0004), (0.0095 * k, 0.0)]
            gls.append(lathe(gl, c))
            er = 0.0105 * 0.007 / 0.0105 * k
            emi.append((lathe([(-0.040 * k, 0.0), (-0.040 * k, 0.007 * k), (-0.043 * k, 0.007 * k), (-0.043 * k, 0.0)], c, axis_seg=32), i))
        v, f = merge(refl); self.add('Headlamp_Reflectors_L', v, f, [M['Lamp_Reflector']], sharp=50)
        v, f = merge(shr); self.add('Headlamp_Shrouds_L', v, f, [M['Lamp_Chrome'] if st == 2 else M['Lamp_Shroud']], sharp=40)
        v, f = merge(gls); self.add('Headlamp_ProjGlass_L', v, f, [M['Glass_Projector']], sharp=45)
        self.emitters(emi)

    def emitters(self, emi):
        lo = [e for e, i in emi if i % 2 == 0]; hi = [e for e, i in emi if i % 2 == 1]
        if lo: v, f = merge(lo); self.add('Lamp_Low_L', v, f, [self.M['Lamp_Low']])
        if hi: v, f = merge(hi); self.add('Lamp_High_L', v, f, [self.M['Lamp_High']])

    def reflectors(self, ys, zs, R):
        """chrome paraboloid bowls (focus F = R^2/4D), a bulb at the focus and a chrome shield cap"""
        M = self.M; st = self.g['main_style']
        D = 0.55 * R; F = R * R / (4 * D)
        bowls, caps, emi = [], [], []
        for i, (y, z) in enumerate(zip(ys, zs)):
            c = Vector((self.depth_x(y, z, R + 0.0015, 0.13 * R), y, z))
            prof = [(-D + D * (j / 16) ** 2, R * j / 16) for j in range(17)]
            prof += [(x - 0.0015, r + 0.0015 * (1 if r > 0 else 0)) for (x, r) in reversed(prof[1:])] + [(-D - 0.0015, 0.0)]
            bowls.append(lathe(prof, c))
            fx, br = -D + F, 0.14 * R
            bulb = [(fx - br * math.cos(math.pi * j / 12), br * math.sin(math.pi * j / 12)) for j in range(13)]
            bulb[0] = (bulb[0][0], 0.0); bulb[-1] = (bulb[-1][0], 0.0)
            emi.append((lathe(bulb[::-1], c, axis_seg=32), i))
            cr = (0.30 + 0.04 * st) * R
            cap = [(fx + 0.22 * R, 0.0), (fx + 0.22 * R, cr - 0.002), (fx + 0.20 * R, cr), (fx + 0.16 * R, cr), (fx + 0.16 * R, 0.0)]
            caps.append(lathe(cap, c, axis_seg=40))
        v, f = merge(bowls); self.add('Headlamp_Bowls_L', v, f, [M['Lamp_Reflector']], sharp=50)
        v, f = merge(caps); self.add('Headlamp_BulbCaps_L', v, f, [M['Lamp_Chrome']], sharp=40)
        self.emitters(emi)

    def cells(self, ys, zs, R):
        """square micro-lens cells: chrome cup (lofted rounded squares) + glass block + emitter"""
        M = self.M
        cups, glass, emi = [], [], []
        w = 2 * R
        for i, (y, z) in enumerate(zip(ys, zs)):
            x0 = self.depth_x(y, z, R * 1.25, 0.0035)
            def ring(wd, x, inset=0.0):
                return [Vector((x, y + a, z + b)) for (a, b) in rounded_rect(wd - 2 * inset, wd - 2 * inset, wd * 0.18, seg=3)]
            outer = [ring(w * 0.45, x0 - 0.019), ring(w * 0.75, x0 - 0.013), ring(w, x0 - 0.0075), ring(w, x0 - 0.001)]
            inner = [ring(w, x0 - 0.001, 0.0008), ring(w, x0 - 0.0075, 0.0008), ring(w * 0.75, x0 - 0.013, 0.0008), ring(w * 0.45, x0 - 0.0182, 0.0008)]
            rings = outer + inner
            v, f, _ = ring_mesh(rings)
            # close both ends (back of the cup) with fans
            for rr_, flip in ((0, True), (len(rings) - 1, False)):
                c0 = len(v); nn = len(rings[0]); v.append(sum(rings[rr_], Vector()) / nn)
                for q in range(nn):
                    tri = (rr_ * nn + q, rr_ * nn + (q + 1) % nn, c0)
                    f.append(tri[::-1] if flip else tri)
            cups.append((v, f))
            sec = [(b, a) for a, b in rounded_rect(w - 0.0030, w - 0.0030, (w - 0.003) * 0.16, seg=3)]
            glass.append(sweep([Vector((x0 - 0.0060, y, z)), Vector((x0 + 0.0015, y, z))], sec, up=Vector((0, 0, 1))))
            emi.append((lathe([(-0.0150, 0.0), (-0.0150, 0.18 * w), (-0.0158, 0.18 * w), (-0.0158, 0.0)], Vector((x0, y, z)), axis_seg=24), i))
        v, f = merge(cups); self.add('Headlamp_Cells_L', v, f, [M['Lamp_Chrome']], sharp=40)
        v, f = merge(glass); self.add('Headlamp_CellGlass_L', v, f, [M['Glass_Projector']], sharp=40)
        self.emitters(emi)

    # ---- accent and turn signal
    def accent_and_turn(self):
        g = self.g; a0 = getattr(self, 'main_s1', g['main_span']) + 0.04
        mid = a0 + (0.96 - a0) * 0.5
        zones = [(a0, mid - 0.015), (mid + 0.015, 0.96)]
        if g['order']: zones.reverse()
        if g['accent'] == 'none':
            zones = [(a0, 0.96), None]
        self.turn(*zones[1] if zones[1] else zones[0]) if zones[1] else self.turn(*zones[0])
        if g['accent'] == 'matrix': self.matrix(*zones[0])
        elif g['accent'] == 'fins': self.fins(*zones[0])

    def turn(self, s0, s1):
        g = self.g; M = self.M
        cw, chh = g['turn_w'] * self.k, 0.0045
        n = g['turn_n']
        while n > 2:
            pitch = (self.ys(s1) - self.ys(s0)) / n
            if pitch > cw + 0.0012: break
            n -= 1
        chips, ok = [], []
        for i in range(n):
            s = s0 + (s1 - s0) * (i + 0.5) / n
            y = self.ys(s)
            band = self.h(s) / 2 - self.margin() - (chh + 0.008) / 2 - 0.0015
            if band < 0: continue
            z = self.cz(s) + g['turn_z'] * band
            hh = (chh + 0.008) / 2
            corners_ok = all(self.clear(y + dy, z + dz) >= self.margin() + 0.001 for dy in (-cw / 2 - 0.002, cw / 2 + 0.002) for dz in (-hh, hh))
            if not corners_ok: continue
            x = self.depth_x(y, z, cw / 2 + 0.001, 0.0) - 0.002
            e = 1e-4
            nrm = Vector((1, -(self.face_x(y + e, z) - self.face_x(y - e, z)) / (2 * e), -(self.face_x(y, z + e) - self.face_x(y, z - e)) / (2 * e))).normalized()
            c = Vector((x, y, z))
            chips.append(sweep([c - nrm * 0.0015, c], [(b, a) for a, b in rounded_rect(chh, cw, 0.0012, seg=2)], up=Vector((0, 0, 1))))
            ok.append((y, z, x))
        if not chips: return
        v, f = merge(chips); self.add('Lamp_Turn_Front_L', v, f, [M['Lamp_Turn_Front']])
        # black carrier strip behind the chips, following them
        pts = [Vector((x - 0.0045, y, z)) for (y, z, x) in ok]
        if len(pts) >= 2:
            ext = (pts[1] - pts[0]).normalized() * (cw * 0.6)
            pts = [pts[0] - ext] + pts + [pts[-1] + ext]
            v, f = sweep(pts, rounded_rect(chh + 0.008, 0.002, 0.0008, seg=2), up=Vector((1, 0, 0)))
            self.add('Headlamp_TurnCarrier_L', v, f, [M['Lamp_Black']])

    def matrix(self, s0, s1):
        g = self.g; M = self.M; n = g['accent_n']
        cups, emi = [], []
        while n > 0:
            ys, zs = self.zone_points(s0, s1, n)
            pitch = abs(ys[1] - ys[0]) if n > 1 else 1.0
            r = min([0.0085 * self.k, pitch / 2 - 0.002] + [self.fit_radius(y, z, 0.0085) / 1.1 for y, z in zip(ys, zs)])
            if r >= 0.0045: break
            n -= 1
        if n == 0: return
        for y, z in zip(ys, zs):
            c = Vector((self.depth_x(y, z, r + 0.001, 0.0005), y, z))
            q = r / 0.0075
            prof = [(-0.009 * q, 0.0)] + [(-0.009 * q + 0.0085 * q * (f / 8) ** 0.6, r * (f / 8) ** 0.5) for f in range(1, 9)]
            prof += [(x - 0.0008, rr + 0.0008) for (x, rr) in reversed(prof[1:])] + [(-0.009 * q - 0.0011, 0.0)]
            cups.append(lathe(prof, c, axis_seg=40))
            emi.append(lathe([(-0.0060 * q, 0.0), (-0.0060 * q, 0.0018 * q), (-0.0066 * q, 0.0018 * q), (-0.0066 * q, 0.0)], c, axis_seg=24))
        v, f = merge(cups); self.add('Headlamp_Matrix_L', v, f, [M['Lamp_Reflector']], sharp=50)
        v, f = merge(emi); self.add('Lamp_High_Matrix_L', v, f, [M['Lamp_High']])

    def fins(self, s0, s1):
        g = self.g; M = self.M; n = g['accent_n']
        blades = []
        for i in range(n):
            s = s0 + (s1 - s0) * (i + 0.5) / n
            y = self.ys(s)
            zs = [self.cz(s) + (j / 40 - 0.5) * self.h(s) for j in range(41)]
            inside = [z for z in zs if self.clear(y, z) >= self.margin() + 0.002]
            if len(inside) < 4: continue
            za, zb = min(inside), max(inside)
            pts = [Vector((self.depth_x(y, za + (zb - za) * j / 12, 0.004, 0.0) - 0.004, y, za + (zb - za) * j / 12)) for j in range(13)]
            blades.append(sweep(pts, rounded_rect(0.0015, 0.010, 0.0006, seg=2), up=Vector((1, 0, 0))))
        if blades:
            v, f = merge(blades); self.add('Headlamp_Fins_L', v, f, [M['Lamp_Shroud']], sharp=40)

    # ---------------------------------------------------------- bay (body side)
    def bay(self, col, M, gap=0.0034):
        cut = offset_loop(self.border, gap + 0.0006)
        cut3 = [Vector((self.face_x(y, z), y, z)) for (y, z) in cut]
        rings = [cut3]
        K = 10
        for k in range(K + 1):
            f = k / K
            inner = [self.housing_ring(s, t, k, K) for (s, t) in self.bp]
            off = offset_loop([(v.y, v.z) for v in inner], 0.002 + 0.0045 + 0.002 * f)
            rings.append([Vector((v.x, y, z)) for v, (y, z) in zip(inner, off)])
        bx = lambda y, z: self.back_x(y, z) - 0.008
        rings.append([Vector((bx(v.y, v.z), v.y, v.z)) for v in rings[-1]])
        rings += cap_rings(rings[-1], bx)
        v, f, mid = ring_mesh(rings, mats_per_band=[0] + [1] * (len(rings) - 2))
        close_with_fan(v, f, mid, rings, 1)
        ob = make_obj('Bay_Headlamp_L', v, f, [M['Body_Paint'], M['Bay_Liner']], mid, col=col, sharp_deg=40)
        orient_into(ob, Vector((1, 0, 0)))
        self.cut_line = cut3
        return ob

    def mock_panel(self, col, M):
        """render only: a painted body panel around the bay's cut line"""
        rings = []
        for d in (0.0, 0.004, 0.012, 0.03, 0.06, 0.10, 0.16, 0.24):
            loop = offset_loop(self.border, 0.0040 + d)
            rings.append([Vector((self.face_x(y, z) - 0.0003 - 0.35 * d * d, y, z)) for (y, z) in loop])
        v, f, _ = ring_mesh(rings)
        ob = make_obj('Mock_Body_Panel', v, f, [M['Body_Paint']], col=col, sharp_deg=60)
        orient_into(ob, Vector((1, 0, 0)), mat_index=0)
        return ob


# ------------------------------------------------------------------ checks
def tree_of(o, dg):
    ev = o.evaluated_get(dg); me = ev.to_mesh()
    bm = bmesh.new(); bm.from_mesh(me); bm.transform(o.matrix_world); bmesh.ops.triangulate(bm, faces=bm.faces)
    open_e = sum(1 for e in bm.edges if len(e.link_faces) == 1)
    nonman = sum(1 for e in bm.edges if len(e.link_faces) > 2)
    tris = len(bm.faces)
    t = BVHTree.FromBMesh(bm); vs = [v.co.copy() for v in bm.verts]
    bm.free(); ev.to_mesh_clear()
    return t, vs, open_e, nonman, tris


def check(objs, bay=None):
    dg = bpy.context.evaluated_depsgraph_get()
    T = {o.name: tree_of(o, dg) for o in objs}
    res = {'tris': sum(T[n][4] for n in T), 'open': sum(T[n][2] for n in T), 'nonmanifold': sum(T[n][3] for n in T),
           'cross': 0, 'pairs': [], 'min_gap_mm': 1e9}
    for a, b in itertools.combinations(T, 2):
        ov = T[a][0].overlap(T[b][0])
        if ov:
            res['cross'] += len(ov); res['pairs'].append(f'{a} x {b}: {len(ov)}')
        d = min(min(T[b][0].find_nearest(v)[3] for v in T[a][1][::4]), min(T[a][0].find_nearest(v)[3] for v in T[b][1][::4]))
        res['min_gap_mm'] = min(res['min_gap_mm'], d * 1000)
    if bay is not None:
        tb = tree_of(bay, dg)
        bc = {n: len(tb[0].overlap(T[n][0])) for n in T}
        res['bay_cross'] = sum(bc.values())
        res['pairs'] += [f'Bay x {n}: {c}' for n, c in bc.items() if c]
        res['bay_gap_mm'] = min(min(T[n][0].find_nearest(v)[3] for v in tb[1][::3]) for n in T) * 1000
        res['cross'] += res['bay_cross']
    res['min_gap_mm'] = round(res['min_gap_mm'], 2)
    if 'bay_gap_mm' in res: res['bay_gap_mm'] = round(res['bay_gap_mm'], 2)
    return res


def clear_scene():
    for c in list(bpy.data.collections):
        for o in list(c.objects): bpy.data.objects.remove(o, do_unlink=True)
        bpy.data.collections.remove(c)
    for me in list(bpy.data.meshes):
        if me.users == 0: bpy.data.meshes.remove(me)


def build_lamp(g, M, name='Headlamp'):
    """build with fit rules; if the check finds a cut, shrink the parts and build again"""
    for attempt in range(4):
        col = bpy.data.collections.new(name); bpy.context.scene.collection.children.link(col)
        bcol = bpy.data.collections.new(name + '_Yuva'); bpy.context.scene.collection.children.link(bcol)
        lamp = Lamp(g, shrink=1.0 - 0.1 * attempt)
        objs = lamp.build(col, M)
        if lamp.main_n_used == 0 and g['drl'] == 'double':
            # no room for a main beam inside a double daytime line: use a single line
            g = dict(g, drl='brow'); lamp = None
            for c in (col, bcol):
                for o in list(c.objects): bpy.data.objects.remove(o, do_unlink=True)
                bpy.data.collections.remove(c)
            col = bpy.data.collections.new(name); bpy.context.scene.collection.children.link(col)
            bcol = bpy.data.collections.new(name + '_Yuva'); bpy.context.scene.collection.children.link(bcol)
            lamp = Lamp(g, shrink=1.0 - 0.1 * attempt); objs = lamp.build(col, M)
        bay = lamp.bay(bcol, M)
        res = check(objs, bay)
        res['attempt'] = attempt
        if res['cross'] == 0 and res['open'] == 0 and res['nonmanifold'] == 0:
            return lamp, col, bcol, objs, bay, res
        if attempt < 3:
            for c in (col, bcol):
                for o in list(c.objects): bpy.data.objects.remove(o, do_unlink=True)
                bpy.data.collections.remove(c)
    return lamp, col, bcol, objs, bay, res


def export(lamp, col, bcol, bay, out, stem, g, res):
    root = bpy.data.objects.new('MOD_Headlamp_L', None); col.objects.link(root)
    for o in col.objects:
        if o is not root: o.parent = root
    root['module'] = 'headlamp'; root['bay'] = 'BAY_HEADLAMP'; root['mirror_for_right'] = True
    root['genome'] = json.dumps(lamp.g)
    for c, fn in ((col, stem + '.glb'), (bcol, stem + '_yuva.glb')):
        bpy.ops.object.select_all(action='DESELECT')
        for o in c.objects: o.select_set(True)
        bpy.ops.export_scene.gltf(filepath=os.path.join(out, fn), use_selection=True, export_apply=True,
                                  export_yup=True, export_extras=True, export_format='GLB')
    info = {'genome': lamp.g, 'check': res,
            'cut_line_blender': [[round(c, 6) for c in p] for p in lamp.cut_line],
            'cut_line_gltf': [[round(p.x, 6), round(p.z, 6), round(-p.y, 6)] for p in lamp.cut_line],
            'size_m': [round(lamp.g['L'], 3), round(max(lamp.h(s / 20) for s in range(21)), 3), round(lamp.g['depth'] + 0.52 * lamp.g['sweep'] + 0.01, 3)]}
    json.dump(info, open(os.path.join(out, stem + '.json'), 'w'), indent=1)


# ------------------------------------------------------------------ renders
def studio():
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 12; sc.cycles.transmission_bounces = 12
    sc.cycles.caustics_reflective = False; sc.cycles.caustics_refractive = False
    sc.view_settings.view_transform = 'AgX'; sc.view_settings.look = 'AgX - Medium High Contrast'
    w = bpy.data.worlds.new('studio'); sc.world = w; w.use_nodes = True
    w.node_tree.nodes['Background'].inputs['Color'].default_value = (0.012, 0.012, 0.014, 1)
    lights = []
    for nm, loc, size, pw, colr in (('Key', (1.6, 2.4, 1.6), (1.6, 0.8), 260, (1, 1, 1)), ('Top', (0.3, 0, 2.6), (3.0, 1.0), 160, (1, 1, 1)),
                                    ('Rim', (-1.0, -2.2, 0.8), (1.5, 1.5), 120, (0.85, 0.9, 1.0))):
        l = bpy.data.lights.new(nm, 'AREA'); l.shape = 'RECTANGLE'; l.size, l.size_y = size; l.energy = pw; l.color = colr
        o = bpy.data.objects.new(nm, l); sc.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, 0, 0)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        lights.append(o)
    cam_d = bpy.data.cameras.new('cam'); cam = bpy.data.objects.new('cam', cam_d); sc.collection.objects.link(cam); sc.camera = cam
    return cam


def lamps_on(on):
    for nm in ('Lamp_DRL', 'Lamp_Low', 'Lamp_High', 'Lamp_Turn_Front'):
        m = bpy.data.materials.get(nm)
        if m: m.node_tree.nodes['Principled BSDF'].inputs['Emission Strength'].default_value = m['lamp_on'] if nm in on else 0.0


def render_lamp(cam, lamp, path, lit, samples=64, res=(900, 540)):
    sc = bpy.context.scene
    sc.cycles.samples = samples; sc.render.resolution_x, sc.render.resolution_y = res
    target = Vector((lamp.face_x(0, 0) - 0.04, 0.0, 0.0))
    loc = Vector((0.66, 0.70, 0.10))
    cam.location = loc; cam.rotation_euler = (target - loc).to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = 68 * (0.56 / max(lamp.g['L'], 0.4))
    lamps_on(['Lamp_DRL', 'Lamp_Turn_Front'] if lit else [])
    for l in [o for o in bpy.data.objects if o.type == 'LIGHT']:
        l.data.energy = l.data.energy * (0.2 if lit else 1.0)
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    for l in [o for o in bpy.data.objects if o.type == 'LIGHT']:
        l.data.energy = l.data.energy / (0.2 if lit else 1.0)


# ------------------------------------------------------------------ main
def main():
    args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else sys.argv[1:]
    def opt(name, n=1):
        if name in args:
            i = args.index(name); return args[i + 1:i + 1 + n]
        return None
    out = (opt('--out') or ['far_cikti'])[0]
    os.makedirs(out, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    M = materials()
    if opt('--seed'):
        g = random_genome(int(opt('--seed')[0]))
        lamp, col, bcol, objs, bay, res = build_lamp(g, M)
        export(lamp, col, bcol, bay, out, f'far_{g["seed"]:04d}', g, res)
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, f'far_{g["seed"]:04d}.blend'))
        print(json.dumps(res))
    elif opt('--mix', 3):
        a, b, t = opt('--mix', 3)
        g = mix_genomes(random_genome(int(a)), random_genome(int(b)), float(t))
        lamp, col, bcol, objs, bay, res = build_lamp(g, M)
        stem = f'far_karisim_{a}_{b}_{t}'
        export(lamp, col, bcol, bay, out, stem, g, res)
        print(json.dumps(res))
    elif opt('--test'):
        n = int(opt('--test')[0]); rows = []; t0 = time.time()
        start = int((opt('--from') or ['1'])[0])
        mixes = int((opt('--mixes') or ['0'])[0]); rr = random.Random(99)
        jobs = [(sd, random_genome(sd)) for sd in range(start, start + n)]
        for _ in range(mixes):
            a, b, t = rr.randint(1, 9999), rr.randint(1, 9999), round(rr.random(), 2)
            jobs.append((f'{a}x{b}@{t}', mix_genomes(random_genome(a), random_genome(b), t)))
        for sd, g in jobs:
            lamp, col, bcol, objs, bay, res = build_lamp(g, M)
            rows.append({'seed': sd, 'main': getattr(lamp, 'main_kind', g['main']), 'main_n': lamp.main_n_used, 'pairs': res['pairs'], 'drl': g['drl'], 'accent': g['accent'], **{k: res[k] for k in ('tris', 'open', 'nonmanifold', 'cross', 'min_gap_mm', 'bay_gap_mm', 'attempt')}})
            print(json.dumps(rows[-1]), flush=True)
            clear_scene()
        json.dump(rows, open(os.path.join(out, 'test.json'), 'w'), indent=0)
        bad = [r for r in rows if r['cross'] or r['open'] or r['nonmanifold']]
        print(f'{len(rows)} far ({mixes} karisim), {len(bad)} hatali, {time.time() - t0:.0f} s')
    elif opt('--sheet'):
        spec = opt('--sheet')[0]
        seeds = []
        for part in spec.split(','):
            if '-' in part: a, b = part.split('-'); seeds += list(range(int(a), int(b) + 1))
            elif 'x' in part: seeds.append(part)
            else: seeds.append(int(part))
        lit = '--lit' in args
        cam = studio()
        for sd in seeds:
            if isinstance(sd, str):     # "AxB@t"
                ab, t = sd.split('@'); a, b = ab.split('x')
                g = mix_genomes(random_genome(int(a)), random_genome(int(b)), float(t))
                stem = f'karisim_{a}_{b}_{t}'
            else:
                g = random_genome(sd); stem = f'{sd:04d}'
            lamp, col, bcol, objs, bay, res = build_lamp(g, M)
            lamp.mock_panel(bcol, M)
            render_lamp(cam, lamp, os.path.join(out, f'far_{stem}{"_yanik" if lit else ""}.png'), lit)
            print('rendered', stem, json.dumps(res), flush=True)
            clear_scene()


if __name__ == '__main__':
    main()
