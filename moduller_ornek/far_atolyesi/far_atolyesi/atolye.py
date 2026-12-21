# Far atölyesi: headlamp shells of many shapes + an adjustable library of inner parts.
#
# A lamp is a spec (JSON):
#   sekil      outline family and its numbers (sekiller.py)
#   kacis, kavis, derinlik   how far the lens wraps back towards the side, vertical curvature, depth
#   kaplama, baski, led_renk inner housing finish, black print width at the lens edge, DRL colour
#   gruplar    list of part groups: tip, islev, duzen, adet, satir, bas, son, kayma, boy, aci, ic, pod, stil
#
#   blender -b -P atolye.py -- --seed 7 --out dir             random lamp from a seed
#   blender -b -P atolye.py -- --spec lamba.json --out dir     a lamp written by hand
#   blender -b -P atolye.py -- --mix 4 9 0.5 --out dir          blend of two lamps
#   blender -b -P atolye.py -- --kabuk bumerang --out dir       empty shell of one family
#   blender -b -P atolye.py -- --parcalar --out dir             the parts library, one glb per type
#   blender -b -P atolye.py -- --test 300 --out dir             build and check many lamps
#   blender -b -P atolye.py -- --sheet 1-12 [--lit] --out dir   render a sheet
import bpy, bmesh, math, os, sys, json, random, itertools, time
import numpy as np
from mathutils import Vector, geometry
from mathutils.bvhtree import BVHTree

if __package__:
    from . import sekiller as SK
    from . import parcalar as PC
    from .lib_mesh import principled, make_obj, solidify_away, offset_loop, ring_mesh, orient_into, merge, sweep, rounded_rect
else:
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import sekiller as SK
    import parcalar as PC
    from lib_mesh import principled, make_obj, solidify_away, offset_loop, ring_mesh, orient_into, merge, sweep, rounded_rect

FINISHES = ['gunmetal', 'black', 'darkchrome', 'titanium']
FINISH_NAMES = {'gunmetal': 'Tabanca metali', 'black': 'Parlak siyah', 'darkchrome': 'Koyu krom', 'titanium': 'Titanyum'}
LED_COLORS = {'soguk': (0.86, 0.92, 1.00), 'notr': (1.00, 0.97, 0.92), 'sicak': (1.00, 0.86, 0.68)}
GROUP_KEYS = ['tip', 'islev', 'duzen', 'adet', 'satir', 'bas', 'son', 'kayma', 'boy', 'aci', 'ic', 'pod', 'stil']
LAYOUTS = ['sira', 'kenar', 'tek']
LAYOUT_NAMES = {'sira': 'Sıra (orta çizgi boyunca)', 'kenar': 'Kenar boyunca', 'tek': 'Tek'}


def group(tip, islev='drl', duzen='sira', adet=1, satir=1, bas=0.1, son=0.9, kayma=0.0, boy=None, aci=0.0, ic=0.012, pod=0, stil=0):
    if boy is None:
        a, b = PC.SIZE_RANGE[tip]; boy = (a + b) / 2
    return dict(tip=tip, islev=islev, duzen=duzen, adet=adet, satir=satir, bas=bas, son=son, kayma=kayma,
                boy=boy, aci=aci, ic=ic, pod=pod, stil=stil)


# ------------------------------------------------------------------ materials
def materials(led='notr'):
    M = {
        'Lamp_Housing': principled('Lamp_Housing', (0.012, 0.012, 0.013), rough=0.55),
        'Lamp_Reflector': principled('Lamp_Reflector', (0.92, 0.92, 0.93), metallic=1.0, rough=0.04),
        'Lamp_Shroud': principled('Lamp_Shroud', (0.55, 0.56, 0.58), metallic=1.0, rough=0.22),
        'Lamp_Chrome': principled('Lamp_Chrome', (0.9, 0.9, 0.92), metallic=1.0, rough=0.06),
        'Lamp_Black': principled('Lamp_Black', (0.006, 0.006, 0.007), rough=0.25, coat=0.6),
        'Lamp_Frit': principled('Lamp_Frit', (0.004, 0.004, 0.005), rough=0.08, coat=1.0),
        'Glass_Lamp_Outer': principled('Glass_Lamp_Outer', (1, 1, 1), rough=0.0, transmission=1.0, ior=1.58),
        'Glass_Projector': principled('Glass_Projector', (1, 1, 1), rough=0.0, transmission=1.0, ior=1.52),
        'Glass_Crystal': principled('Glass_Crystal', (1, 1, 1), rough=0.0, transmission=1.0, ior=2.0),
        'Lamp_DRL': principled('Lamp_DRL', (0.85, 0.86, 0.88), rough=0.35, emission=LED_COLORS['notr']),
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
    M['Lamp_DRL'].node_tree.nodes['Principled BSDF'].inputs['Emission Color'].default_value = (*LED_COLORS.get(led, LED_COLORS['notr']), 1)
    return M


# ------------------------------------------------------------------ helpers
def fix_normals(ob):
    bm = bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(ob.data); bm.free()


def cdt_fill(boundary, extra):
    """triangles covering the inside of a closed (y, z) boundary; the boundary keeps its order as
    the first vertices. Returns (points, triangles)."""
    pts = [Vector(p) for p in boundary] + [Vector(p) for p in extra]
    n = len(boundary)
    v, e, f, ov, oe, of = geometry.delaunay_2d_cdt(pts, [], [list(range(n))], 1, 1e-9)
    # map back to input order
    remap = {}
    for out_i, orig in enumerate(ov):
        for o in orig:
            remap.setdefault(out_i, o)
    if len(v) != len(pts) or any(remap.get(i) is None for i in range(len(v))):
        raise RuntimeError('cdt merged points')
    tris = []
    for t in f:
        a, b, c = (remap[i] for i in t)
        pa, pb, pc = pts[a], pts[b], pts[c]
        ar = (pb.x - pa.x) * (pc.y - pa.y) - (pb.y - pa.y) * (pc.x - pa.x)
        tris.append((a, b, c) if ar > 0 else (a, c, b))
    return [(p.x, p.y) for p in pts], tris


def grid_inside(pod, step, margin):
    ys = [p[0] for p in pod.loop]; zs = [p[1] for p in pod.loop]
    out = []
    y = min(ys) + step / 2
    while y < max(ys):
        z = min(zs) + step / 2
        while z < max(zs):
            if pod.clear(y, z) > margin:
                out.append((y, z))
            z += step
        y += step
    return out


# ------------------------------------------------------------------ lamp
class Lamp:
    def __init__(self, spec):
        self.spec = spec
        self.pods = SK.make_pods(spec['sekil'])
        if not self.pods:
            raise ValueError('sekil')
        ys = [p[0] for pod in self.pods for p in pod.loop]; zs = [p[1] for pod in self.pods for p in pod.loop]
        self.Y0, self.Y1, self.Zmax = min(ys), max(ys), max(abs(z) for z in zs)
        span = self.Y1 - self.Y0
        self.sweep = spec.get('kacis', 0.08) * min(1.0, span / 0.5)
        self.vcurv = min(spec.get('kavis', 1.2), 0.022 / max(self.Zmax, 0.02) ** 2)
        self.depth = spec.get('derinlik', 0.15)
        self.placed = []; self.skipped = 0; self.boxes = []

    # surfaces
    def u(self, y): return min(max((y - self.Y0) / (self.Y1 - self.Y0), 0.0), 1.2)
    def face_x(self, y, z): return -self.sweep * self.u(y) ** 2 - self.vcurv * z * z
    def back_x(self, y, z): return -self.depth - 0.5 * self.sweep * self.u(y) ** 2

    def normal(self, y, z):
        e = 1e-4
        return Vector((1, -(self.face_x(y + e, z) - self.face_x(y - e, z)) / (2 * e),
                       -(self.face_x(y, z + e) - self.face_x(y, z - e)) / (2 * e))).normalized()

    def depth_x(self, y, z, radius, front):
        x0 = self.face_x(y, z); delta = 0.0
        for k in range(12):
            a = 2 * math.pi * k / 12
            delta = max(delta, self.face_x(y + radius * math.cos(a), z + radius * math.sin(a)) - x0)
        return x0 - 0.008 - delta - front

    def back_limit(self, y, z, radius):
        return max(self.back_x(y + dy, z + dz) for dy in (-radius, radius) for dz in (-radius, radius)) + 0.0065

    def pod_at(self, y, z):
        best, bi = -1e9, 0
        for i, pod in enumerate(self.pods):
            c = pod.clear(y, z)
            if c > best: best, bi = c, i
        return bi, best

    # ---------------------------------------------------------- shell
    def build_shell(self, col, M):
        objs = []
        LV, LF, LM = [], [], []
        HV, HF, HM = [], [], []
        frit = min(max(self.spec.get('baski', 0.005), 0.0025), 0.0065)
        for pod in self.pods:
            self._lens(pod, LV, LF, LM, frit)
            self._housing(pod, HV, HF, HM)
        ob = make_obj('Headlamp_Lens_L', LV, LF, [M['Glass_Lamp_Outer'], M['Lamp_Frit']], LM, col=col, sharp_deg=60)
        fix_normals(ob); ob['closed'] = True; objs.append(ob)
        ob = make_obj('Headlamp_Housing_L', HV, HF, [M['Lamp_Housing'], M['Bezel_' + self.spec.get('kaplama', 'gunmetal')]], HM, col=col, sharp_deg=40)
        fix_normals(ob); solidify_away(ob, 0.002, Vector((-1, 0, 0)), even=False); ob['closed'] = True; objs.append(ob)
        return objs

    def _lens(self, pod, V, F, MI, frit):
        B = pod.loop; n = len(B)
        # the black print band ends on its own constraint loop, so its edge is clean
        inner = SK.resample(offset_loop(B, -frit), 0.003)
        ipod = SK.Pod(inner, [])
        grid = [p for p in grid_inside(pod, 0.007, 0.0035) if abs(pod.clear(*p) - frit) > 0.0025]
        pts = [Vector(p) for p in B] + [Vector(p) for p in inner] + [Vector(p) for p in grid]
        ni = len(inner)
        edges = [(i, (i + 1) % n) for i in range(n)] + [(n + i, n + (i + 1) % ni) for i in range(ni)]
        v, e, f, ov, oe, of = geometry.delaunay_2d_cdt(pts, edges, [list(range(n))], 1, 1e-9)
        if len(v) != len(pts):
            raise RuntimeError('lens cdt')
        remap = {}
        for oi, orig in enumerate(ov):
            remap[oi] = orig[0]
        base = len(V); m = len(pts)
        V += [Vector((self.face_x(p.x, p.y), p.x, p.y)) for p in pts]
        V += [Vector((self.face_x(p.x, p.y) - 0.003, p.x, p.y)) for p in pts]
        for t in f:
            a, b, c = (remap[i] for i in t)
            pa, pb, pc = pts[a], pts[b], pts[c]
            if (pb.x - pa.x) * (pc.y - pa.y) - (pb.y - pa.y) * (pc.x - pa.x) < 0:
                b, c = c, b
            cy = (pa.x + pb.x + pc.x) / 3; cz = (pa.y + pb.y + pc.y) / 3
            F.append((base + a, base + b, base + c)); MI.append(0)
            F.append((base + m + a, base + m + c, base + m + b)); MI.append(1 if ipod.clear(cy, cz) < 0 else 0)
        grown = offset_loop(B, 0.0006)
        mid0 = len(V)
        V += [Vector((self.face_x(y, z) - 0.0015, y, z)) for y, z in grown]
        for k in range(n):
            k1 = (k + 1) % n
            a, b = base + k, base + k1
            F.append((b, mid0 + k1, mid0 + k, a)); MI.append(1)
            F.append((mid0 + k1, base + m + k1, base + m + k, mid0 + k)); MI.append(1)

    def _housing_rings(self, pod, K=8):
        draft = 0.0050
        rings = []
        for k in range(K + 1):
            f = k / K
            loop = offset_loop(pod.loop, -(0.0015 + draft * f ** 1.2))
            rings.append([Vector((self.face_x(*pod.loop[q]) - 0.0045 + (self.back_x(y, z) - self.face_x(*pod.loop[q]) + 0.0045) * f, y, z))
                          for q, (y, z) in enumerate(loop)])
        return rings

    def _housing(self, pod, V, F, MI):
        rings = self._housing_rings(pod)
        K = len(rings) - 1
        base = len(V)
        v, f, mid = ring_mesh(rings, mats_per_band=[0] * K)
        V += v; F += [tuple(base + i for i in q) for q in f]; MI += mid
        last = rings[-1]; n = len(last)
        inner = SK.Pod([(p.y, p.z) for p in last], [])
        pts, tris = cdt_fill([(p.y, p.z) for p in last], grid_inside(inner, 0.012, 0.006))
        cap0 = len(V)
        V += [Vector((self.back_x(y, z), y, z)) for y, z in pts[n:]]
        idx = lambda i: base + K * n + i if i < n else cap0 + i - n
        for a, b, c in tris:
            F.append((idx(a), idx(b), idx(c))); MI.append(1)

    def build_bay(self, col, M, gap=0.0034):
        V, F, MI = [], [], []
        self.cut_lines = []
        for pod in self.pods:
            cut = offset_loop(pod.loop, gap + 0.0006)
            cut3 = [Vector((self.face_x(y, z), y, z)) for (y, z) in cut]
            self.cut_lines.append(cut3)
            rings = [cut3]
            hr = self._housing_rings(pod)
            K = len(hr) - 1
            for k, ring in enumerate(hr):
                off = offset_loop([(p.y, p.z) for p in ring], 0.0085 + 0.002 * k / K)
                rings.append([Vector((p.x, y, z)) for p, (y, z) in zip(ring, off)])
            bx = lambda y, z: self.back_x(y, z) - 0.008
            rings.append([Vector((bx(p.y, p.z), p.y, p.z)) for p in rings[-1]])
            base = len(V)
            v, f, mid = ring_mesh(rings, mats_per_band=[0] + [1] * (len(rings) - 2))
            V += v; F += [tuple(base + i for i in q) for q in f]; MI += mid
            last = rings[-1]; n = len(last)
            inner = SK.Pod([(p.y, p.z) for p in last], [])
            pts, tris = cdt_fill([(p.y, p.z) for p in last], grid_inside(inner, 0.012, 0.006))
            cap0 = len(V)
            V += [Vector((bx(y, z), y, z)) for y, z in pts[n:]]
            idx = lambda i: base + (len(rings) - 1) * n + i if i < n else cap0 + i - n
            for a, b, c in tris:
                F.append((idx(a), idx(b), idx(c))); MI.append(1)
        ob = make_obj('Bay_Headlamp_L', V, F, [M['Body_Paint'], M['Bay_Liner']], MI, col=col, sharp_deg=40)
        fix_normals(ob)
        orient_into(ob, Vector((1, 0, 0)))
        return ob

    def mock_panel(self, col, M):
        """render only: painted body around the bays"""
        holes = [SK.Pod(SK.resample(offset_loop([(p.y, p.z) for p in cl], 0.004), 0.004), []) for cl in self.cut_lines]
        mg = 0.22
        rect = [(self.Y0 - mg, -self.Zmax - mg), (self.Y1 + mg, -self.Zmax - mg), (self.Y1 + mg, self.Zmax + mg), (self.Y0 - mg, self.Zmax + mg)]
        rect = SK.resample(rect, 0.02)
        pts = [Vector(p) for p in rect]; edges = [(i, (i + 1) % len(rect)) for i in range(len(rect))]
        for h in holes:
            b = len(pts); pts += [Vector(p) for p in h.loop]
            edges += [(b + i, b + (i + 1) % len(h.loop)) for i in range(len(h.loop))]
        y = self.Y0 - mg
        while y < self.Y1 + mg:
            z = -self.Zmax - mg
            while z < self.Zmax + mg:
                if all(h.clear(y, z) < -0.006 for h in holes):
                    pts.append(Vector((y, z)))
                z += 0.012
            y += 0.012
        v, e, f, ov, oe, of = geometry.delaunay_2d_cdt(pts, edges, [], 0, 1e-9)
        V = [Vector((self.face_x(p.x, p.y) - 0.0003 - 0.25 * max(0.0, -min(h.clear(p.x, p.y) for h in holes) - 0.03) ** 2, p.x, p.y)) for p in v]
        F = []
        for t in f:
            cy = sum(v[i].x for i in t) / 3; cz = sum(v[i].y for i in t) / 3
            if all(h.clear(cy, cz) < 0 for h in holes):
                F.append(tuple(t))
        ob = make_obj('Mock_Body_Panel', V, F, [M['Body_Paint']], col=col, sharp_deg=60)
        fix_normals(ob)
        if sum((p.normal for p in ob.data.polygons), Vector()).x < 0:
            bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.reverse_faces(bm, faces=bm.faces); bm.to_mesh(ob.data); bm.free()
        return ob

    # ---------------------------------------------------------- parts
    def fits(self, boxes):
        for b in boxes:
            pi, _ = self.pod_at(b.y, b.z)
            pod = self.pods[pi]
            if min(pod.clear(y, z) for y, z in b.samples()) - b.r < PC.WALL:
                return False
            for o in self.boxes:
                if PC.box_dist(b, o) < PC.GAP:
                    return False
        return True

    def group_positions(self, g):
        pod = self.pods[int(g.get('pod', 0)) % len(self.pods)]
        n = max(1, int(g['adet'])); rows = max(1, int(g.get('satir', 1)))
        bas, son = g['bas'], g['son']
        out = []
        if g['duzen'] == 'kenar':
            inset = max(g.get('ic', 0.012), PC.WALL + 0.004)
            path = SK.resample(offset_loop(pod.loop, -inset), 0.002)
            start = min(range(len(path)), key=lambda i: (path[i][0], path[i][1]))
            path = path[start:] + path[:start]
            Ltot = SK.polyline_length(path + [path[0]])
            span = (son - bas) % 1.0 or 1.0
            for i in range(n):
                t = (bas + span * ((i + 0.5) / n if n > 1 else 0.5)) % 1.0
                p, T = SK.at_length(path + [path[0]], t * Ltot)
                out.append((p[0], p[1], math.atan2(T[1], T[0]) + math.radians(g.get('aci', 0.0))))
            return out
        S = pod.spine; Ls = SK.polyline_length(S)
        size = g['boy']
        for i in range(n):
            if g['duzen'] == 'tek' or n == 1:
                t = bas if g['duzen'] == 'tek' else (bas + son) / 2
            else:
                t = bas + (son - bas) * i / (n - 1) if g['tip'] in ('cip', 'led_nokta', 'kristal', 'matris') and n > 1 else bas + (son - bas) * (i + 0.5) / n
            p, T = SK.at_length(S, max(0.0, min(1.0, t)) * Ls)
            N = (-T[1], T[0])
            half = max(0.0, pod.clear(*p) - PC.WALL)
            for j in range(rows):
                off = g.get('kayma', 0.0) * half + (j - (rows - 1) / 2) * (2.2 * size + 0.004 if g['tip'] not in ('bicak', 'cip') else 0.010)
                out.append((p[0] + N[0] * off, p[1] + N[1] * off, math.atan2(T[1], T[0]) + math.radians(g.get('aci', 0.0))))
        return out

    def place_strip(self, g):
        pod = self.pods[int(g.get('pod', 0)) % len(self.pods)]
        h = g['boy']
        if g['duzen'] == 'kenar':
            inset = max(g.get('ic', 0.012), PC.WALL + h / 2 + 0.0008)
            loop = offset_loop(pod.loop, -inset)
            for _ in range(4):
                m = len(loop); loop = [((loop[i - 1][0] + 2 * loop[i][0] + loop[(i + 1) % m][0]) / 4, (loop[i - 1][1] + 2 * loop[i][1] + loop[(i + 1) % m][1]) / 4) for i in range(m)]
            path = SK.resample(loop, 0.003)
            start = min(range(len(path)), key=lambda i: (path[i][0], path[i][1]))
            path = path[start:] + path[:start]
            n = len(path); span = (g['son'] - g['bas']) % 1.0
            closed = span == 0.0 or span > 0.995
            if closed:
                idx = list(range(n))
            else:
                i0 = int(g['bas'] % 1.0 * n); cnt = max(2, int(span * n))
                idx = [(i0 + k) % n for k in range(cnt)]
            pts = [path[i] for i in idx]
            okp = [pod.clear(*p) >= PC.WALL + h / 2 - 0.0002 and pod.clear(*p) >= inset - 0.0015 for p in pts]
        else:
            S = pod.spine; Ls = SK.polyline_length(S)
            a, b = sorted((g['bas'], g['son']))
            cnt = max(3, int((b - a) * Ls / 0.003))
            pts = []
            for k in range(cnt + 1):
                p, T = SK.at_length(S, (a + (b - a) * k / cnt) * Ls)
                half = max(0.0, pod.clear(*p) - PC.WALL - h / 2)
                off = g.get('kayma', 0.0) * half
                pts.append((p[0] - T[1] * off, p[1] + T[0] * off))
            closed = False
            okp = [pod.clear(*p) >= PC.WALL + h / 2 - 0.0002 for p in pts]
        # keep away from parts already placed
        probe = lambda p: PC.Box(p[0], p[1], r=h / 2 + 0.0003)
        okp = [o and all(PC.box_dist(probe(p), b) >= PC.GAP for b in self.boxes) for o, p in zip(okp, pts)]
        # runs of good points
        runs, cur = [], []
        for p, o in zip(pts, okp):
            if o: cur.append(p)
            elif cur: runs.append(cur); cur = []
        if cur: runs.append(cur)
        if closed and all(okp):
            runs = [('closed', pts)]
        elif closed and len(runs) > 1 and okp[0] and okp[-1]:
            runs = [runs[-1] + runs[0]] + runs[1:-1]
        if g.get('stil', 0) == 1:     # dashed
            dashed = []
            for r in runs:
                rp = r[1] if isinstance(r, tuple) else r
                seg = 10; gap = 4
                for k in range(0, len(rp), seg + gap):
                    if len(rp[k:k + seg]) >= 4: dashed.append(rp[k:k + seg])
            runs = dashed
        made = 0
        for r in runs:
            is_closed = isinstance(r, tuple)
            rp = r[1] if is_closed else r
            if not is_closed:
                # leave the cut ends a little short so the tube caps stay clear
                rp = rp[1:-1]
            if len(rp) < 4 or SK.polyline_length(rp) < 0.012:
                continue
            path3 = [Vector((self.face_x(y, z) - 0.012, y, z)) for y, z in rp]
            v, f = PC.strip_mesh(self, path3, h, is_closed)
            mat = PC.FUNC_MAT.get(g['islev']) or 'Lamp_Shroud'
            self.pieces.append((mat + '_L' if PC.FUNC_MAT.get(g['islev']) else 'Headlamp_Guides_L', mat, v, f))
            for a, b in zip(rp[:-1], rp[1:]):
                self.boxes.append(PC.Box((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, hx=math.hypot(b[0] - a[0], b[1] - a[1]) / 2, hy=0.0,
                                         r=h / 2 + 0.0003, ang=math.atan2(b[1] - a[1], b[0] - a[0])))
            made += 1
            self.placed.append({'tip': 'serit', 'islev': g['islev'], 'nokta': [[round(y, 5), round(z, 5)] for y, z in rp[::4]], 'boy': h, 'kapali': is_closed})
        return made

    def place_groups(self):
        self.pieces = []
        groups = self.spec.get('gruplar', [])
        for gi, g in enumerate(groups):
            if g['tip'] == 'serit':
                self.place_strip(g); continue
            builder = PC.BUILDERS[g['tip']]
            for idx, (y, z, ang) in enumerate(self.group_positions(g)):
                fn = g['islev']
                if fn == 'kisa_uzun':
                    fn = 'kisa' if idx % 2 == 0 else 'uzun'
                part = None
                for sc in (1.0, 0.85, 0.7, 0.55):
                    size = g['boy'] * sc
                    if g['tip'] == 'kanat':
                        pi, cl = self.pod_at(y, z)
                        Lf = 2 * (cl - PC.WALL - 0.003)
                        if Lf < 0.012: break
                        part = PC.kanat(self, y, z, size, fn, int(g.get('stil', 0)), ang, length=Lf * sc)
                    else:
                        part = builder(self, y, z, size, fn, int(g.get('stil', 0)), ang)
                    if part and self.fits(part.boxes):
                        break
                    part = None
                if not part:
                    self.skipped += 1; continue
                self.boxes += part.boxes
                self.pieces += part.build()
                self.placed.append({'tip': g['tip'], 'islev': fn, 'y': round(y, 5), 'z': round(z, 5), 'aci': round(math.degrees(ang), 2),
                                    'boy': round(size, 5), 'stil': int(g.get('stil', 0)), 'grup': gi})

    def has_main(self):
        return any(p['islev'] in ('kisa', 'kisa_uzun') for p in self.placed)

    def build_parts(self, col, M):
        self.place_groups()
        if not self.has_main():
            # nothing gave a low beam: start again with a row of small cells placed first
            pod_i = max(range(len(self.pods)), key=lambda i: max(self.pods[i].clear(y, z) for y, z in self.pods[i].spine))
            saved = list(self.spec.get('gruplar', []))
            for tip, boy, n in (('hucre', 0.010, 3), ('hucre', 0.0075, 3), ('matris', 0.006, 3), ('led_nokta', 0.003, 4)):
                self.boxes, self.placed, self.skipped = [], [], 0
                fb = group(tip, 'kisa', 'sira', adet=n, bas=0.25, son=0.75, boy=boy, pod=pod_i)
                self.spec['gruplar'] = [fb] + saved
                self.place_groups()
                if self.has_main():
                    break
            self.spec['yedek_ana'] = True
        objs = {}
        for name, mat, v, f in self.pieces:
            if name not in objs: objs[name] = (mat, [])
            objs[name][1].append((v, f))
        out = []
        for name, (mat, parts) in sorted(objs.items()):
            v, f = merge(parts)
            ob = make_obj(name, v, f, [M[mat]], col=col, sharp_deg=20 if 'Crystal' in name else 45)
            fix_normals(ob); ob['closed'] = True
            out.append(ob)
        return out


# ------------------------------------------------------------------ specs
def random_groups(r, lamp_pods, fam):
    G = []
    two = len(lamp_pods) > 1
    main_pod = 1 if two and fam == 'iki_kat' else 0
    sig_pod = 0
    tall = fam in ('dikey',)
    # 1. signature (daytime light)
    sig = r.choice(['kenar', 'kenar', 'omurga', 'bicak', 'kristal', 'nokta', 'halo'])
    halfw = max(lamp_pods[0].clear(y, z) for y, z in lamp_pods[0].spine)
    if sig in ('kenar', 'kristal', 'nokta') and halfw < 0.034:
        sig = r.choice(['omurga', 'bicak'])
    if fam in ('yuvarlak', 'ikiz_yuvarlak') and sig in ('omurga',):
        sig = 'kenar'
    a0 = r.uniform(0.0, 0.3)
    if sig == 'kenar':
        span = r.choice([1.0, r.uniform(0.35, 0.7)])
        G.append(group('serit', 'drl', 'kenar', bas=a0, son=(a0 + span) % 1.0 if span < 1 else a0, boy=round(r.uniform(0.0038, 0.0068), 4),
                       ic=round(r.uniform(0.0125, 0.017), 4), pod=sig_pod, stil=r.choice([0, 0, 0, 1])))
    elif sig == 'omurga':
        G.append(group('serit', 'drl', 'sira', bas=0.04, son=0.96, kayma=(r.choice([-0.75, 0.75, 0.0]) if halfw >= 0.034 else r.choice([-0.85, 0.85])) if not two else 0.0,
                       boy=round(r.uniform(0.004, 0.007), 4), pod=sig_pod, stil=r.choice([0, 0, 1])))
    elif sig == 'bicak':
        G.append(group('bicak', 'drl', 'sira', adet=r.randint(2, 5), bas=0.55, son=0.95, boy=round(r.uniform(0.025, 0.05), 3),
                       aci=r.choice([90, 60, 120, 45, 0]), pod=sig_pod, stil=r.randint(0, 2)))
    elif sig == 'kristal':
        G.append(group('kristal', 'drl', 'kenar', adet=r.randint(5, 12), bas=a0, son=a0 + r.uniform(0.3, 0.6), boy=round(r.uniform(0.004, 0.007), 4),
                       ic=0.016, pod=sig_pod, stil=r.randint(0, 1)))
    elif sig == 'nokta':
        G.append(group('led_nokta', 'drl', 'kenar', adet=r.randint(12, 30), bas=a0, son=a0 + r.uniform(0.4, 0.95), boy=round(r.uniform(0.002, 0.0035), 4),
                       ic=0.0135, pod=sig_pod, stil=r.randint(0, 1)))
    # 2. low beam
    mt = r.choice(['projektor', 'projektor', 'canak', 'hucre', 'hucre'])
    z0, z1 = (0.06, 0.55) if not two else (0.08, 0.92)
    if mt == 'projektor':
        n = r.randint(1, 3)
        G.append(group('projektor', 'kisa_uzun' if n > 1 and r.random() < 0.6 else 'kisa', 'sira', adet=n, bas=z0, son=z1,
                       boy=round(r.uniform(0.018, 0.034), 4), pod=main_pod, stil=3 if sig == 'halo' else r.randint(0, 2)))
    elif mt == 'canak':
        n = r.randint(1, 3)
        G.append(group('canak', 'kisa', 'sira', adet=n, bas=z0, son=z1, boy=round(r.uniform(0.020, 0.036), 4), pod=main_pod, stil=r.randint(0, 2)))
    else:
        n = r.randint(3, 8)
        G.append(group('hucre', 'kisa', 'sira', adet=n, satir=r.choice([1, 1, 2]) if not tall else 1, bas=z0, son=z1,
                       boy=round(r.uniform(0.007, 0.014), 4), pod=main_pod, stil=r.choice([0, 0, 1])))
    # 3. high beam (optional)
    hb = r.choice(['matris', 'matris', 'led', 'yok', 'halka'])
    h0, h1 = (0.60, 0.80) if not two else (0.1, 0.9)
    hp = main_pod if not (two and fam == 'ikiz_yuvarlak') else 1
    if fam == 'ikiz_yuvarlak':
        G[-1]['pod'] = 0; G[-1]['adet'] = 1; G[-1]['bas'], G[-1]['son'] = 0.5, 0.5
        G.append(group('projektor', 'uzun', 'sira', adet=1, bas=0.5, son=0.5, boy=round(r.uniform(0.020, 0.030), 4), pod=1, stil=G[-1]['stil']))
    elif hb == 'matris':
        G.append(group('matris', 'uzun', 'sira', adet=r.randint(3, 6), bas=h0, son=h1, boy=round(r.uniform(0.005, 0.0085), 4), pod=hp, stil=r.randint(0, 1)))
    elif hb == 'led':
        G.append(group('led_nokta', 'uzun', 'sira', adet=r.randint(4, 10), satir=r.randint(1, 3), bas=h0, son=h1, boy=round(r.uniform(0.0025, 0.004), 4), pod=hp))
    elif hb == 'halka':
        G.append(group('halka', 'drl', 'sira', adet=1, bas=(h0 + h1) / 2, son=(h0 + h1) / 2, boy=round(r.uniform(0.012, 0.022), 4), pod=hp, stil=r.randint(0, 1)))
    # 4. turn signal
    ts = r.choice(['cip', 'cip', 'nokta', 'bicak', 'serit'])
    t0, t1 = (0.84, 0.98) if not two else (0.55, 0.97)
    tp = 0 if two else main_pod
    if ts == 'cip':
        G.append(group('cip', 'sinyal', 'sira', adet=r.randint(4, 10), bas=t0, son=t1, boy=round(r.uniform(0.007, 0.011), 4),
                       kayma=round(r.uniform(-0.5, 0.5), 2), pod=tp, stil=r.randint(0, 1)))
    elif ts == 'nokta':
        G.append(group('led_nokta', 'sinyal', 'sira', adet=r.randint(5, 12), bas=t0, son=t1, boy=round(r.uniform(0.0022, 0.0035), 4), pod=tp))
    elif ts == 'bicak':
        G.append(group('bicak', 'sinyal', 'sira', adet=r.randint(1, 3), bas=t0, son=t1, boy=round(r.uniform(0.02, 0.04), 3), aci=r.choice([0, 90, 60]), pod=tp))
    else:
        G.append(group('serit', 'sinyal', 'sira', bas=t0 - 0.06, son=t1, boy=round(r.uniform(0.004, 0.006), 4), kayma=round(r.uniform(-0.6, 0.6), 2), pod=tp))
    # 5. decoration
    if r.random() < 0.35:
        G.append(group('kanat', 'yok', 'sira', adet=r.randint(3, 6), bas=0.6, son=0.82, boy=round(r.uniform(0.007, 0.012), 4), aci=90, pod=main_pod, stil=r.randint(0, 2)))
    # low beam first (it needs the most room), then the edge strip, then the rest
    main = [g for g in G if g['islev'] in ('kisa', 'kisa_uzun')]
    edge = [g for g in G if g['tip'] == 'serit' and g['duzen'] == 'kenar']
    return main + edge + [g for g in G if g not in main and g not in edge]


def random_spec(seed, fam=None):
    r = random.Random(seed)
    for _ in range(60):
        shape = SK.random_shape(r, fam)
        pods = SK.make_pods(shape)
        if pods: break
    spec = {'tohum': seed, 'sekil': shape,
            'kacis': round(r.uniform(0.03, 0.13), 4), 'kavis': round(r.uniform(0.5, 1.8), 3), 'derinlik': round(r.uniform(0.125, 0.17), 4),
            'kaplama': r.choice(FINISHES), 'baski': round(r.uniform(0.003, 0.0065), 4), 'led_renk': r.choice(list(LED_COLORS))}
    spec['gruplar'] = random_groups(r, pods, shape['aile'])
    return spec


def mix_specs(a, b, t, seed=0):
    r = random.Random(hash((json.dumps(a, sort_keys=True), json.dumps(b, sort_keys=True), t, seed)) & 0xffffffff)
    pick = lambda x, y: y if r.random() < t else x
    lerp = lambda x, y: x + (y - x) * t
    out = {'tohum': f"{a.get('tohum')}x{b.get('tohum')}@{t}"}
    sa, sb = a['sekil'], b['sekil']
    base, other = (sb, sa) if t >= 0.5 else (sa, sb)
    # blend the outline; if the blend breaks it, pull it back towards the nearer parent
    for shrink in (1.0, 0.6, 0.3, 0.0):
        if sa['aile'] == sb['aile']:
            tt = t if t < 0.5 else 1 - (1 - t) * shrink
            tt = tt * shrink if t < 0.5 else tt
            sh = {'aile': sa['aile']}
            for k in SK.FAMILY_PARAMS[sa['aile']]:
                sh[k] = pick(sa[k], sb[k]) if k == 'kenar_sayisi' else round(sa[k] + (sb[k] - sa[k]) * tt, 4)
        else:
            sh = dict(base)
            w = min(t, 1 - t) * shrink
            for k in SK.FAMILY_PARAMS[base['aile']]:
                if k in other and k != 'kenar_sayisi':
                    sh[k] = round(base[k] + (other[k] - base[k]) * w, 4)
        if SK.make_pods(sh):
            break
    out['sekil'] = sh
    for k in ('kacis', 'kavis', 'derinlik', 'baski'):
        out[k] = round(lerp(a[k], b[k]), 4)
    for k in ('kaplama', 'led_renk'):
        out[k] = pick(a[k], b[k])
    ga, gb = a['gruplar'], b['gruplar']
    G = []
    for i in range(max(len(ga), len(gb))):
        x = ga[i] if i < len(ga) else None; y = gb[i] if i < len(gb) else None
        if x and y and x['tip'] == y['tip'] and x['duzen'] == y['duzen']:
            g = dict(x)
            for k in ('bas', 'son', 'kayma', 'boy', 'aci', 'ic'):
                g[k] = round(lerp(x[k], y[k]), 4)
            for k in ('adet', 'satir'):
                g[k] = int(round(lerp(x[k], y[k])))
            for k in ('islev', 'stil'):
                g[k] = pick(x[k], y[k])
            G.append(g)
        else:
            c = pick(x, y) if x and y else (x if r.random() > t else None) if x else (y if r.random() < t else None)
            if c: G.append(dict(c))
    out['gruplar'] = G
    return out


# ------------------------------------------------------------------ checks and build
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
        d = min(min(T[b][0].find_nearest(v)[3] for v in T[a][1][::5]), min(T[a][0].find_nearest(v)[3] for v in T[b][1][::5]))
        if d * 1000 < res['min_gap_mm']:
            res['min_gap_mm'] = d * 1000; res['min_pair'] = f'{a} / {b}'
    if bay is not None:
        tb = tree_of(bay, dg)
        bc = {n: len(tb[0].overlap(T[n][0])) for n in T}
        res['bay_cross'] = sum(bc.values()); res['pairs'] += [f'Bay x {n}: {c}' for n, c in bc.items() if c]
        res['bay_gap_mm'] = round(min(min(T[n][0].find_nearest(v)[3] for v in tb[1][::4]) for n in T) * 1000, 2)
        res['cross'] += res['bay_cross']
    for o in objs:
        if T[o.name][2] or T[o.name][3]:
            res['pairs'].append(f'{o.name}: acik {T[o.name][2]} manifold disi {T[o.name][3]}')
    res['min_gap_mm'] = round(res['min_gap_mm'], 2)
    return res


def clear_scene():
    for c in list(bpy.data.collections):
        for o in list(c.objects): bpy.data.objects.remove(o, do_unlink=True)
        bpy.data.collections.remove(c)
    for me in list(bpy.data.meshes):
        if me.users == 0: bpy.data.meshes.remove(me)


def new_col(name):
    col = bpy.data.collections.new(name); bpy.context.scene.collection.children.link(col)
    return col


def build_lamp(spec, M=None, name='Far', shell_only=False, with_check=True):
    M = M or materials(spec.get('led_renk', 'notr'))
    lamp = Lamp(spec)
    col = new_col(name); bcol = new_col(name + '_Yuva')
    objs = lamp.build_shell(col, M)
    if not shell_only:
        objs += lamp.build_parts(col, M)
    bay = lamp.build_bay(bcol, M)
    res = check(objs, bay) if with_check else {}
    res['parca'] = len(lamp.placed); res['sigmayan'] = lamp.skipped
    return lamp, col, bcol, objs, bay, res


def export(lamp, col, bcol, out, stem, res, shell_only=False):
    root = bpy.data.objects.new('MOD_Headlamp_L', None); col.objects.link(root)
    for o in col.objects:
        if o is not root: o.parent = root
    root['module'] = 'headlamp'; root['bay'] = 'BAY_HEADLAMP'; root['mirror_for_right'] = True
    root['spec'] = json.dumps(lamp.spec)
    for c, fn in ((col, stem + '.glb'), (bcol, stem + '_yuva.glb')):
        bpy.ops.object.select_all(action='DESELECT')
        for o in c.objects: o.select_set(True)
        bpy.ops.export_scene.gltf(filepath=os.path.join(out, fn), use_selection=True, export_apply=True,
                                  export_yup=True, export_extras=True, export_format='GLB')
    info = {'spec': lamp.spec, 'kontrol': res, 'parcalar': lamp.placed,
            'kesim_cizgisi_blender': [[[round(c, 6) for c in p] for p in cl] for cl in lamp.cut_lines],
            'kesim_cizgisi_gltf': [[[round(p.x, 6), round(p.z, 6), round(-p.y, 6)] for p in cl] for cl in lamp.cut_lines],
            'boyut_m': [round(lamp.Y1 - lamp.Y0, 3), round(2 * lamp.Zmax, 3), round(lamp.depth + 0.5 * lamp.sweep + 0.01, 3)]}
    json.dump(info, open(os.path.join(out, stem + '.json'), 'w'), indent=1, ensure_ascii=False)


# ------------------------------------------------------------------ parts library
class FlatCtx:
    """a flat lens at x = 0 for building single parts"""
    def face_x(self, y, z): return 0.0
    def back_x(self, y, z): return -1.0
    def depth_x(self, y, z, r, front): return -front
    def back_limit(self, y, z, r): return -1.0
    def normal(self, y, z): return Vector((1, 0, 0))


def export_parts(out, M):
    ctx = FlatCtx()
    os.makedirs(out, exist_ok=True)
    for tip in PC.TYPES:
        clear_scene(); col = new_col(tip)
        a, b = PC.SIZE_RANGE[tip]
        pieces = []
        styles = PC.STYLES[tip]
        for si in range(len(styles)):
            for k, sz in enumerate((a, (a + b) / 2, b)):
                y = (k - 1) * max(2.6 * b, 0.03) if tip not in ('bicak', 'serit') else 0.0
                z = -si * max(2.6 * b, 0.03) if tip not in ('bicak', 'serit') else (-si * 0.03 - k * 0.012)
                if tip == 'serit':
                    path = [Vector((0, -0.06 + 0.12 * j / 40, z + 0.01 * math.sin(j / 40 * math.pi))) for j in range(41)]
                    v, f = PC.strip_mesh(ctx, path, sz, False)
                    pieces.append(('Lamp_DRL_L', 'Lamp_DRL', v, f))
                    continue
                fn = {'cip': 'sinyal', 'kanat': 'yok', 'projektor': 'kisa', 'canak': 'kisa', 'hucre': 'kisa', 'matris': 'uzun'}.get(tip, 'drl')
                if tip == 'kanat':
                    part = PC.kanat(ctx, y, z, sz, fn, si, math.pi / 2, length=0.04)
                elif tip == 'bicak':
                    part = PC.bicak(ctx, y, z, sz, fn, si, 0.0)
                else:
                    part = PC.BUILDERS[tip](ctx, y, z, sz, fn, si, 0.0)
                pieces += part.build()
        objs = {}
        for name, mat, v, f in pieces:
            objs.setdefault(name, (mat, []))[1].append((v, f))
        root = bpy.data.objects.new(f'PART_{tip}', None); col.objects.link(root)
        root['tip'] = tip; root['stiller'] = json.dumps(styles); root['boy_araligi'] = [a, b]; root['boy_anlami'] = PC.SIZE_MEANING[tip]
        for name, (mat, parts) in objs.items():
            v, f = merge(parts)
            ob = make_obj(name, v, f, [M[mat]], col=col, sharp_deg=20 if 'Crystal' in name else 45)
            fix_normals(ob); ob.parent = root
        bpy.ops.object.select_all(action='DESELECT')
        for o in col.objects: o.select_set(True)
        bpy.ops.export_scene.gltf(filepath=os.path.join(out, f'parca_{tip}.glb'), use_selection=True, export_apply=True,
                                  export_yup=True, export_extras=True, export_format='GLB')


# ------------------------------------------------------------------ renders
def studio():
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 12; sc.cycles.transmission_bounces = 12
    sc.cycles.caustics_reflective = False; sc.cycles.caustics_refractive = False
    sc.view_settings.view_transform = 'AgX'; sc.view_settings.look = 'AgX - Medium High Contrast'
    w = bpy.data.worlds.new('studio'); sc.world = w; w.use_nodes = True
    w.node_tree.nodes['Background'].inputs['Color'].default_value = (0.012, 0.012, 0.014, 1)
    for nm, loc, size, pw, colr in (('Key', (1.6, 2.4, 1.6), (1.6, 0.8), 700, (1, 1, 1)), ('Top', (0.3, 0, 2.6), (3.0, 1.0), 420, (1, 1, 1)),
                                    ('Rim', (-1.0, -2.2, 0.8), (1.5, 1.5), 260, (0.85, 0.9, 1.0)),
                                    ('Strip', (1.4, -1.2, 1.1), (2.0, 0.08), 260, (1, 1, 1))):
        l = bpy.data.lights.new(nm, 'AREA'); l.shape = 'RECTANGLE'; l.size, l.size_y = size; l.energy = pw; l.color = colr
        o = bpy.data.objects.new(nm, l); sc.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, 0, 0)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    cam_d = bpy.data.cameras.new('cam'); cam = bpy.data.objects.new('cam', cam_d); sc.collection.objects.link(cam); sc.camera = cam
    return cam


def lamps_on(on):
    for nm in ('Lamp_DRL', 'Lamp_Low', 'Lamp_High', 'Lamp_Turn_Front'):
        m = bpy.data.materials.get(nm)
        if m: m.node_tree.nodes['Principled BSDF'].inputs['Emission Strength'].default_value = m['lamp_on'] if nm in on else 0.0


def render_lamp(cam, lamp, path, lit, samples=64, res=(900, 540), front=False, all_on=False):
    sc = bpy.context.scene
    sc.cycles.samples = samples; sc.render.resolution_x, sc.render.resolution_y = res
    cy = (lamp.Y0 + lamp.Y1) / 2
    target = Vector((lamp.face_x(cy, 0) - 0.03, cy, 0.0))
    span = max(lamp.Y1 - lamp.Y0, 2.0 * lamp.Zmax * 1.6, 0.25)
    dist = span * 1.9
    dirv = Vector((1.0, 0.18, 0.08)).normalized() if front else Vector((0.69, 0.71, 0.12)).normalized()
    loc = target + dirv * dist
    cam.location = loc; cam.rotation_euler = (target - loc).to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = 50
    lamps_on(['Lamp_DRL', 'Lamp_Turn_Front', 'Lamp_Low', 'Lamp_High'] if all_on else ['Lamp_DRL', 'Lamp_Turn_Front'] if lit else [])
    if all_on:
        for nm in ('Lamp_Low', 'Lamp_High'):
            m = bpy.data.materials.get(nm)
            if m: m.node_tree.nodes['Principled BSDF'].inputs['Emission Strength'].default_value = 8.0
    k = 0.45 if all_on else 0.2 if lit else 1.0
    for l in [o for o in bpy.data.objects if o.type == 'LIGHT']:
        l.data.energy *= k
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    for l in [o for o in bpy.data.objects if o.type == 'LIGHT']:
        l.data.energy /= k


# ------------------------------------------------------------------ CLI
def parse_seeds(spec):
    out = []
    for part in spec.split(','):
        if '@' in part: out.append(part)
        elif '-' in part:
            a, b = part.split('-'); out += list(range(int(a), int(b) + 1))
        elif part.isdigit(): out.append(int(part))
        else: out.append(part)
    return out


def spec_for(token):
    if isinstance(token, int):
        return random_spec(token), f'{token:04d}'
    if '@' in token:
        ab, t = token.split('@'); a, b = ab.split('x')
        return mix_specs(random_spec(int(a)), random_spec(int(b)), float(t)), f'karisim_{a}_{b}_{t}'
    if ':' in token:      # family:seed
        fam, sd = token.split(':')
        return random_spec(int(sd), fam), f'{fam}_{int(sd):04d}'
    return json.load(open(token)), os.path.splitext(os.path.basename(token))[0]


def render_parts(out):
    """one picture per part type: every style, small to large"""
    M = materials(); ctx = FlatCtx()
    for tip in PC.TYPES:
        clear_scene()
        for o in [o for o in bpy.data.objects if o.type in ('LIGHT', 'CAMERA')]: bpy.data.objects.remove(o)
        cam = studio(); col = new_col(tip)
        a, b = PC.SIZE_RANGE[tip]; styles = PC.STYLES[tip]
        pitch = max(2.9 * b, 0.032) if tip not in ('bicak',) else b + 0.02
        pieces = []
        for si in range(len(styles)):
            for k, sz in enumerate((a, (a + b) / 2, b)):
                y, z = (k - 1) * pitch, -si * (max(2.9 * b, 0.032) if tip != 'bicak' else 0.03)
                fn = {'cip': 'sinyal', 'kanat': 'yok', 'projektor': 'kisa', 'canak': 'kisa', 'hucre': 'kisa', 'matris': 'uzun'}.get(tip, 'drl')
                if tip == 'serit':
                    path = [Vector((0, -0.07 + 0.14 * j / 50, z - k * 0.016 + 0.008 * math.sin(j / 50 * math.pi * (1 + si)))) for j in range(51)]
                    if si == 1:
                        for q in range(0, 50, 12):
                            pieces.append(('Lamp_DRL_L', 'Lamp_DRL', *PC.strip_mesh(ctx, path[q:q + 8], sz, False)))
                    else:
                        pieces.append(('Lamp_DRL_L', 'Lamp_DRL', *PC.strip_mesh(ctx, path, sz, False)))
                    continue
                if tip == 'kanat': part = PC.kanat(ctx, y, z, sz, fn, si, math.pi / 2, length=0.035)
                elif tip == 'bicak': part = PC.bicak(ctx, y, z, sz, fn, si, math.radians(60))
                else: part = PC.BUILDERS[tip](ctx, y, z, sz, fn, si, 0.0)
                pieces += part.build()
        objs = {}
        for name, mat, v, f in pieces:
            objs.setdefault(name, (mat, []))[1].append((v, f))
        for name, (mat, parts) in objs.items():
            v, f = merge(parts)
            ob = make_obj(name, v, f, [M[mat]], col=col, sharp_deg=20 if 'Crystal' in name else 45); fix_normals(ob)
        # dark backdrop plane
        bg = make_obj('bg', [Vector((-0.06, -1, -1)), Vector((-0.06, 1, -1)), Vector((-0.06, 1, 1)), Vector((-0.06, -1, 1))], [(0, 1, 2, 3)], [M['Bezel_black']], col=col)
        ys = [v.co.y for o in col.objects if o.name != 'bg' for v in o.data.vertices]; zs = [v.co.z for o in col.objects if o.name != 'bg' for v in o.data.vertices]
        c = Vector((0, (min(ys) + max(ys)) / 2, (min(zs) + max(zs)) / 2)); span = max(max(ys) - min(ys), (max(zs) - min(zs)) * 1.6)
        loc = c + Vector((0.85, 0.32, 0.30)).normalized() * span * 1.9
        cam.location = loc; cam.rotation_euler = (c - loc).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 50
        sc = bpy.context.scene; sc.cycles.samples = 48; sc.render.resolution_x, sc.render.resolution_y = 800, 520
        lamps_on(['Lamp_DRL', 'Lamp_Turn_Front', 'Lamp_Low', 'Lamp_High'])
        for nm in ('Lamp_Low', 'Lamp_High'):
            m = bpy.data.materials[nm]; m.node_tree.nodes['Principled BSDF'].inputs['Emission Strength'].default_value = 6.0
        sc.render.filepath = os.path.join(out, f'parca_{tip}.png')
        bpy.ops.render.render(write_still=True)
        lamps_on([])


def main():
    args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else sys.argv[1:]
    def opt(name, n=1):
        if name in args:
            i = args.index(name); return args[i + 1:i + 1 + n]
        return None
    out = (opt('--out') or ['far_cikti'])[0]
    os.makedirs(out, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if '--parca_resim' in args:
        render_parts(out); return
    if opt('--parcalar') is not None or '--parcalar' in args:
        export_parts(out, materials()); print('parcalar ok'); return
    if opt('--test'):
        n = int(opt('--test')[0]); start = int((opt('--from') or ['1'])[0]); mixes = int((opt('--mixes') or ['0'])[0])
        fam = (opt('--aile') or [None])[0]
        rr = random.Random(77); rows = []; t0 = time.time()
        jobs = [(sd, random_spec(sd, fam)) for sd in range(start, start + n)]
        for _ in range(mixes):
            a, b, t = rr.randint(1, 9999), rr.randint(1, 9999), round(rr.random(), 2)
            jobs.append((f'{a}x{b}@{t}', mix_specs(random_spec(a), random_spec(b), t)))
        for sd, spec in jobs:
            try:
                lamp, col, bcol, objs, bay, res = build_lamp(spec)
                row = {'seed': sd, 'aile': spec['sekil']['aile'], **{k: res[k] for k in ('tris', 'open', 'nonmanifold', 'cross', 'min_gap_mm', 'bay_gap_mm', 'parca', 'sigmayan')},
                       'ana': lamp.has_main(), 'pairs': res['pairs'], 'min_pair': res.get('min_pair')}
            except Exception as ex:
                import traceback; traceback.print_exc()
                row = {'seed': sd, 'aile': spec['sekil']['aile'], 'error': repr(ex)}
            rows.append(row); print(json.dumps(row, ensure_ascii=False), flush=True)
            clear_scene()
        json.dump(rows, open(os.path.join(out, 'test.json'), 'w'), indent=0, ensure_ascii=False)
        bad = [r for r in rows if r.get('error') or r['cross'] or r['open'] or r['nonmanifold'] or not r['ana']]
        print(f'{len(rows)} far ({mixes} karisim), {len(bad)} hatali, {time.time() - t0:.0f} s')
        return
    if opt('--sheet'):
        lit = '--lit' in args; front = '--on' in args
        cam = studio()
        for tok in parse_seeds(opt('--sheet')[0]):
            spec, stem = spec_for(tok)
            shell = '--kabuk' in args
            lamp, col, bcol, objs, bay, res = build_lamp(spec, shell_only=shell, with_check=False)
            lamp.mock_panel(bcol, materials())
            bay.hide_render = True
            allon = '--hepsi' in args
            render_lamp(cam, lamp, os.path.join(out, f'far_{stem}{"_kabuk" if shell else ""}{"_hepsi" if allon else "_yanik" if lit else ""}.png'), lit, front=front, all_on=allon)
            print('rendered', stem, flush=True)
            clear_scene()
        return
    if opt('--kabuk'):
        fam = opt('--kabuk')[0]; sd = int((opt('--seed') or ['1'])[0])
        spec = random_spec(sd, fam); spec['gruplar'] = []
        lamp, col, bcol, objs, bay, res = build_lamp(spec, shell_only=True)
        export(lamp, col, bcol, out, f'kabuk_{fam}_{sd:04d}', res, shell_only=True)
        print(json.dumps(res)); return
    if opt('--mix', 3):
        a, b, t = opt('--mix', 3)
        spec, stem = spec_for(f'{a}x{b}@{t}')
    elif opt('--spec'):
        spec, stem = spec_for(opt('--spec')[0])
    else:
        sd = int((opt('--seed') or ['1'])[0]); fam = (opt('--aile') or [None])[0]
        spec = random_spec(sd, fam); stem = f'far_{fam + "_" if fam else ""}{sd:04d}'
    lamp, col, bcol, objs, bay, res = build_lamp(spec)
    export(lamp, col, bcol, out, stem, res)
    if '--blend' in args:
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, stem + '.blend'))
    print(json.dumps(res, ensure_ascii=False))


if __name__ == '__main__':
    main()
