# Inner parts of a headlamp. Every part is built around a point (y, z) of the lamp's face,
# looks forward (+X) and sits behind the lens. A builder first returns the part's footprint
# (boxes on the face plane, used to keep parts apart and away from the lamp's edge) and how deep
# it goes; the mesh is made only once the part has a place.
import math
from mathutils import Vector
try:
    from .lib_mesh import sweep, rounded_rect, lathe, lathe_loop, merge, ring_mesh
except ImportError:
    from lib_mesh import sweep, rounded_rect, lathe, lathe_loop, merge, ring_mesh

WALL = 0.0095    # every part keeps this far from the lens outline (housing wall + draft + room)
GAP = 0.0020     # and this far from every other part

TYPES = ['projektor', 'canak', 'hucre', 'matris', 'led_nokta', 'kristal', 'cip', 'bicak', 'serit', 'kanat', 'halka']
TYPE_NAMES = {
    'projektor': 'Projektör', 'canak': 'Çanak (reflektör + ampul)', 'hucre': 'Kare / altıgen hücre',
    'matris': 'Matris kabı', 'led_nokta': 'LED nokta', 'kristal': 'Kristal', 'cip': 'LED çip',
    'bicak': 'Işık bıçağı', 'serit': 'Işık şeridi (kenar ya da orta)', 'kanat': 'Süs kanadı',
    'halka': 'Işık halkası',
}
STYLES = {   # what 'stil' means for each type
    'projektor': ['basamaklı çerçeve', 'ince halka', 'krom çerçeve', 'ışık halkalı'],
    'canak': ['küçük kapak', 'orta kapak', 'büyük kapak'],
    'hucre': ['kare', 'altıgen'],
    'matris': ['krom', 'saten'],
    'led_nokta': ['siyah taban', 'krom taban'],
    'kristal': ['krom yuva', 'siyah yuva'],
    'cip': ['tek tek', 'bitişik'],
    'bicak': ['orta', 'ince', 'kalın'],
    'serit': ['sürekli', 'kesik kesik'],
    'kanat': ['saten', 'krom', 'siyah'],
    'halka': ['tek halka', 'çift halka'],
}
FUNCS = ['drl', 'kisa', 'uzun', 'kisa_uzun', 'sinyal', 'yok']
FUNC_NAMES = {'drl': 'Gündüz ışığı', 'kisa': 'Kısa far', 'uzun': 'Uzun far', 'kisa_uzun': 'Kısa + uzun (sırayla)',
              'sinyal': 'Sinyal', 'yok': 'Işıksız (süs)'}
FUNC_MAT = {'drl': 'Lamp_DRL', 'kisa': 'Lamp_Low', 'uzun': 'Lamp_High', 'sinyal': 'Lamp_Turn_Front', 'yok': None}
SIZE_RANGE = {   # 'boy' meaning and sensible range per type (metres)
    'projektor': (0.014, 0.036), 'canak': (0.016, 0.040), 'hucre': (0.006, 0.016), 'matris': (0.0045, 0.010),
    'led_nokta': (0.0018, 0.0045), 'kristal': (0.004, 0.010), 'cip': (0.006, 0.014), 'bicak': (0.020, 0.140),
    'serit': (0.0035, 0.0080), 'kanat': (0.006, 0.014), 'halka': (0.010, 0.030),
}
SIZE_MEANING = {'projektor': 'yarıçap', 'canak': 'yarıçap', 'hucre': 'yarım genişlik', 'matris': 'yarıçap',
                'led_nokta': 'yarıçap', 'kristal': 'yarıçap', 'cip': 'çip boyu', 'bicak': 'bıçak boyu',
                'serit': 'şerit kalınlığı', 'kanat': 'kanat derinliği', 'halka': 'halka yarıçapı'}


class Box:
    """footprint on the face plane: a rectangle (half sizes hx, hy, turned by ang) grown by r.
    hx = hy = 0 is a circle, hy = 0 a capsule."""
    __slots__ = ('y', 'z', 'ang', 'hx', 'hy', 'r')

    def __init__(self, y, z, hx=0.0, hy=0.0, r=0.0, ang=0.0):
        self.y, self.z, self.hx, self.hy, self.r, self.ang = y, z, hx, hy, r, ang

    def corners(self):
        c, s = math.cos(self.ang), math.sin(self.ang)
        return [(self.y + a * c - b * s, self.z + a * s + b * c) for a, b in
                ((-self.hx, -self.hy), (self.hx, -self.hy), (self.hx, self.hy), (-self.hx, self.hy))]

    def samples(self):
        C = self.corners()
        return C + [((C[i][0] + C[(i + 1) % 4][0]) / 2, (C[i][1] + C[(i + 1) % 4][1]) / 2) for i in range(4)] + [(self.y, self.z)]


def _seg_dist(p1, p2, q1, q2):
    def pt_seg(p, a, b):
        dx, dy = b[0] - a[0], b[1] - a[1]
        l2 = dx * dx + dy * dy
        t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / l2))
        return math.hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dy)
    def orient(a, b, c):
        return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    o1, o2, o3, o4 = orient(p1, p2, q1), orient(p1, p2, q2), orient(q1, q2, p1), orient(q1, q2, p2)
    if o1 * o2 < 0 and o3 * o4 < 0:
        return 0.0
    return min(pt_seg(p1, q1, q2), pt_seg(p2, q1, q2), pt_seg(q1, p1, p2), pt_seg(q2, p1, p2))


def _inside(p, C):
    sgn = None
    for i in range(4):
        a, b = C[i], C[(i + 1) % 4]
        cr = (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
        if abs(cr) < 1e-15: continue
        if sgn is None: sgn = cr > 0
        elif (cr > 0) != sgn: return False
    return sgn is not None


def box_dist(a, b):
    if a.hx == a.hy == 0 and b.hx == b.hy == 0:
        return math.hypot(a.y - b.y, a.z - b.z) - a.r - b.r
    if math.hypot(a.y - b.y, a.z - b.z) > math.hypot(a.hx, a.hy) + math.hypot(b.hx, b.hy) + a.r + b.r + 0.01:
        return 1.0
    A, B = a.corners(), b.corners()
    if (a.hx > 0 and a.hy > 0 and any(_inside(p, A) for p in B)) or (b.hx > 0 and b.hy > 0 and any(_inside(p, B) for p in A)):
        return -1.0
    d = min(_seg_dist(A[i], A[(i + 1) % 4], B[j], B[(j + 1) % 4]) for i in range(4) for j in range(4))
    return d - a.r - b.r


class Part:
    def __init__(self, boxes, build):
        self.boxes, self.build = boxes, build


# ------------------------------------------------------------------ helpers
def _emit(pieces, fn, v, f):
    m = FUNC_MAT.get(fn)
    if m:
        pieces.append((m + '_L', m, v, f))


def _depth_ok(ctx, y, z, rad, front_x, length):
    return front_x - length > ctx.back_limit(y, z, rad)


def _shell_profile(front, thick=0.0015):
    """cup profile (x, r) from the axis outwards, closed with a parallel back shell"""
    prof = list(front)
    prof += [(x - thick, r + thick * (1 if r > 0 else 0)) for (x, r) in reversed(front[1:])]
    prof += [(front[0][0] - thick * 2.2, 0.0)]
    return prof


# ------------------------------------------------------------------ builders
def projektor(ctx, y, z, R, fn, stil, ang):
    k = R / 0.034
    halo = stil == 3
    rr = R + (0.0085 if halo else 0.0015)
    cx = ctx.depth_x(y, z, rr, 0.021 * k)
    if not _depth_ok(ctx, y, z, rr, cx, 0.060 * k):
        return None

    def build():
        c = Vector((cx, y, z)); P = []
        r_lens, r_bowl = 0.026 * k, R
        prof = [(-0.055 * k + 0.050 * k * (j / 12) ** 0.55, r_bowl * (j / 12) ** 0.5 if j else 0.0) for j in range(13)]
        P.append(('Headlamp_Reflectors_L', 'Lamp_Reflector', *lathe(_shell_profile(prof), c)))
        if stil == 1:
            sh = [(-0.004 * k, r_bowl + 0.0012), (0.0138 * k, r_lens + 0.0022 * k), (0.0136 * k, r_lens + 0.0010),
                  (-0.004 * k, r_bowl - 0.0005)]
        else:
            sh = [(-0.004 * k, r_bowl + 0.0015), (0.000, r_bowl + 0.0015), (0.004 * k, r_lens + 0.0045 * k), (0.012 * k, r_lens + 0.0040 * k),
                  (0.014 * k, r_lens + 0.0022 * k), (0.0138 * k, r_lens + 0.0010), (0.008 * k, r_lens + 0.0010), (0.001 * k, r_bowl - 0.0005),
                  (-0.004 * k, r_bowl - 0.0005)]
        P.append(('Headlamp_Shrouds_L', 'Lamp_Chrome' if stil in (2, 3) else 'Lamp_Shroud', *lathe_loop(sh, c)))
        gl = [(0.0105 * k + 0.0105 * k * (1 - (r / r_lens) ** 2) ** 0.9, r) for r in
              [0.0] + [(r_lens - 0.0004) * math.sin(j / 12 * math.pi / 2) for j in range(1, 13)]]
        gl += [(0.0095 * k, r_lens - 0.0004), (0.0095 * k, 0.0)]
        P.append(('Headlamp_ProjGlass_L', 'Glass_Projector', *lathe(gl, c)))
        _emit(P, fn, *lathe([(-0.040 * k, 0.0), (-0.040 * k, 0.007 * k), (-0.043 * k, 0.007 * k), (-0.043 * k, 0.0)], c, axis_seg=32))
        if halo:
            rh = R + 0.006
            ring = [Vector((cx + 0.010 * k, y + rh * math.cos(2 * math.pi * j / 72), z + rh * math.sin(2 * math.pi * j / 72))) for j in range(72)]
            _emit(P, 'drl', *sweep(ring, rounded_rect(0.0044, 0.0044, 0.0022, seg=3), closed=True, up=Vector((1, 0, 0))))
        return P
    return Part([Box(y, z, r=rr)], build)


def canak(ctx, y, z, R, fn, stil, ang):
    D = 0.55 * R; F = R * R / (4 * D)
    cx = ctx.depth_x(y, z, R + 0.0015, 0.13 * R)
    if not _depth_ok(ctx, y, z, R + 0.0015, cx, D + 0.004):
        return None

    def build():
        c = Vector((cx, y, z)); P = []
        prof = [(-D + D * (j / 16) ** 2, R * j / 16) for j in range(17)]
        P.append(('Headlamp_Bowls_L', 'Lamp_Reflector', *lathe(_shell_profile(prof), c)))
        fx, br = -D + F, 0.14 * R
        bulb = [(fx - br * math.cos(math.pi * j / 12), br * math.sin(math.pi * j / 12)) for j in range(13)]
        bulb[0] = (bulb[0][0], 0.0); bulb[-1] = (bulb[-1][0], 0.0)
        _emit(P, fn, *lathe(bulb[::-1], c, axis_seg=32))
        cr = (0.28 + 0.05 * stil) * R
        cap = [(fx + 0.22 * R, 0.0), (fx + 0.22 * R, cr - 0.002), (fx + 0.20 * R, cr), (fx + 0.16 * R, cr), (fx + 0.16 * R, 0.0)]
        P.append(('Headlamp_BulbCaps_L', 'Lamp_Chrome', *lathe(cap, c, axis_seg=40)))
        return P
    return Part([Box(y, z, r=R + 0.0015)], build)


def _poly_ring(y, z, x, w, n, ang, inset=0.0, rnd=0.18):
    """rounded regular polygon (square or hexagon) of width w in the face plane"""
    if n == 4:
        pts = rounded_rect(w - 2 * inset, w - 2 * inset, (w - 2 * inset) * rnd, seg=3, tilt=ang)
    else:
        R = (w / 2 - inset) / math.cos(math.pi / 6)
        pts = []
        for i in range(6):
            a0 = ang + math.pi / 6 + i * math.pi / 3
            for s in (-1, 0, 1):
                a = a0 + s * 0.12
                f = 0.93 if s else 1.0
                pts.append((R * f * math.cos(a), R * f * math.sin(a)))
    return [Vector((x, y + a, z + b)) for (a, b) in pts]


def hucre(ctx, y, z, R, fn, stil, ang):
    w = 2 * R; n = 6 if stil == 1 else 4
    box = Box(y, z, hx=w / 2, hy=w / 2, ang=ang) if n == 4 else Box(y, z, r=w / 2 / math.cos(math.pi / 6) + 0.0005)
    x0 = ctx.depth_x(y, z, R * 1.3, 0.0035)
    if not _depth_ok(ctx, y, z, R * 1.3, x0, 0.021):
        return None

    def build():
        P = []
        outer = [_poly_ring(y, z, x0 - 0.019, w * 0.45, n, ang), _poly_ring(y, z, x0 - 0.013, w * 0.75, n, ang),
                 _poly_ring(y, z, x0 - 0.0075, w, n, ang), _poly_ring(y, z, x0 - 0.001, w, n, ang)]
        inner = [_poly_ring(y, z, x0 - 0.001, w, n, ang, 0.0008), _poly_ring(y, z, x0 - 0.0075, w, n, ang, 0.0008),
                 _poly_ring(y, z, x0 - 0.013, w * 0.75, n, ang, 0.0008), _poly_ring(y, z, x0 - 0.0182, w * 0.45, n, ang, 0.0008)]
        rings = outer + inner
        v, f, _ = ring_mesh(rings)
        nn = len(rings[0])
        for ri, flip in ((0, True), (len(rings) - 1, False)):
            c0 = len(v); v.append(sum(rings[ri], Vector()) / nn)
            for q in range(nn):
                tri = (ri * nn + q, ri * nn + (q + 1) % nn, c0)
                f.append(tri[::-1] if flip else tri)
        P.append(('Headlamp_Cells_L', 'Lamp_Chrome', v, f))
        g0 = _poly_ring(y, z, x0 - 0.0060, w, n, ang, 0.0015); g1 = _poly_ring(y, z, x0 + 0.0015, w, n, ang, 0.0015)
        v, f, _ = ring_mesh([g0, g1])
        for ri, flip in ((0, True), (1, False)):
            c0 = len(v); v.append(sum((g0, g1)[ri], Vector()) / nn)
            for q in range(nn):
                tri = (ri * nn + q, ri * nn + (q + 1) % nn, c0)
                f.append(tri[::-1] if flip else tri)
        P.append(('Headlamp_CellGlass_L', 'Glass_Projector', v, f))
        _emit(P, fn, *lathe([(-0.0150, 0.0), (-0.0150, 0.36 * R), (-0.0158, 0.36 * R), (-0.0158, 0.0)], Vector((x0, y, z)), axis_seg=24))
        return P
    return Part([box], build)


def matris(ctx, y, z, r, fn, stil, ang):
    q = r / 0.0075
    cx = ctx.depth_x(y, z, r + 0.0008, 0.0005)
    if not _depth_ok(ctx, y, z, r + 0.0008, cx, 0.0105 * q):
        return None

    def build():
        c = Vector((cx, y, z)); P = []
        prof = [(-0.009 * q, 0.0)] + [(-0.009 * q + 0.0085 * q * (f / 8) ** 0.6, r * (f / 8) ** 0.5) for f in range(1, 9)]
        P.append(('Headlamp_Matrix_L', 'Lamp_Reflector' if stil == 0 else 'Lamp_Shroud', *lathe(_shell_profile(prof, 0.0008), c, axis_seg=40)))
        _emit(P, fn, *lathe([(-0.0060 * q, 0.0), (-0.0060 * q, 0.0018 * q), (-0.0066 * q, 0.0018 * q), (-0.0066 * q, 0.0)], c, axis_seg=24))
        return P
    return Part([Box(y, z, r=r + 0.0008)], build)


def led_nokta(ctx, y, z, r, fn, stil, ang):
    rp = 1.8 * r
    cx = ctx.depth_x(y, z, rp, 0.0)
    if not _depth_ok(ctx, y, z, rp, cx, 0.006):
        return None

    def build():
        c = Vector((cx, y, z)); P = []
        pad = [(-0.0030, 0.0), (-0.0030, rp - 0.0004), (-0.0026, rp), (-0.0018, rp), (-0.0018, 0.0)]
        P.append(('Headlamp_LedPads_L', 'Lamp_Black' if stil == 0 else 'Lamp_Chrome', *lathe(pad, c, axis_seg=24)))
        dome = [(-0.0016 + r * 0.7 * math.sin(math.pi / 2 * j / 6), r * math.cos(math.pi / 2 * j / 6)) for j in range(7)]
        dome = [(-0.0016, 0.0)] + dome
        dome[-1] = (dome[-1][0], 0.0)
        _emit(P, fn, *lathe(dome, c, axis_seg=24))
        return P
    return Part([Box(y, z, r=rp)], build)


def kristal(ctx, y, z, r, fn, stil, ang):
    rc = 1.3 * r
    cx = ctx.depth_x(y, z, rc + 0.0006, 0.35 * r)
    if not _depth_ok(ctx, y, z, rc, cx, 1.05 * r + 0.002):
        return None

    def build():
        c = Vector((cx, y, z)); P = []
        cup = [(-0.95 * r, 0.0), (-0.95 * r + 0.75 * r * 0.5, 0.65 * r), (-0.2 * r, rc)]
        cupp = cup + [(-0.2 * r - 0.0006, rc + 0.0006), (-0.95 * r + 0.75 * r * 0.5 - 0.0006, 0.65 * r + 0.0004), (-0.95 * r - 0.0008, 0.0)]
        P.append(('Headlamp_CrystalCups_L', 'Lamp_Chrome' if stil == 0 else 'Lamp_Black', *lathe(cupp, c, axis_seg=32)))
        gem = [(-0.70 * r, 0.0), (-0.10 * r, r), (0.0, r), (0.35 * r, 0.55 * r), (0.35 * r, 0.0)]
        v, f = lathe(gem, c, axis_seg=8)
        P.append(('Headlamp_Crystals_L', 'Glass_Crystal', v, f))
        _emit(P, fn, *lathe([(-0.80 * r, 0.0), (-0.80 * r, 0.12 * r), (-0.76 * r, 0.12 * r), (-0.76 * r, 0.0)], c, axis_seg=12))
        return P
    return Part([Box(y, z, r=rc + 0.0006)], build)


def cip(ctx, y, z, w, fn, stil, ang):
    h = max(0.0035, min(0.006, 0.45 * w))
    pw, ph = w + (0.0012 if stil == 1 else 0.003), h + 0.005
    x = ctx.depth_x(y, z, max(pw, ph) / 2 + 0.001, 0.0) - 0.002
    if not _depth_ok(ctx, y, z, max(pw, ph) / 2, x, 0.006):
        return None
    nrm = ctx.normal(y, z)

    def build():
        P = []
        c = Vector((x, y, z))
        # section in the face plane: the sweep frame along +X has N = -Y and B = +Z
        sec = [(-a, b) for a, b in rounded_rect(w, h, 0.0012, seg=2, tilt=ang)]
        _emit(P, fn, *sweep([c - nrm * 0.0015, c], sec, up=Vector((0, 0, 1))))
        plate = [(-a, b) for a, b in rounded_rect(pw, ph, 0.001, seg=2, tilt=ang)]
        P.append(('Headlamp_ChipPlates_L', 'Lamp_Black', *sweep([c - nrm * 0.0045, c - nrm * 0.0030], plate, up=Vector((0, 0, 1)))))
        return P
    return Part([Box(y, z, hx=pw / 2, hy=ph / 2, ang=ang)], build)


def bicak(ctx, y, z, Lb, fn, stil, ang):
    wb = (0.0045, 0.0030, 0.0070)[stil % 3]
    cs, sn = math.cos(ang), math.sin(ang)
    ends = [(y - cs * Lb / 2, z - sn * Lb / 2), (y + cs * Lb / 2, z + sn * Lb / 2)]
    rad = (wb + 0.004) / 2
    xs = [ctx.depth_x(py, pz, rad, 0.0) for py, pz in ends + [(y, z)]]
    if not all(_depth_ok(ctx, py, pz, rad, x, 0.010) for (py, pz), x in zip(ends + [(y, z)], xs)):
        return None

    def build():
        P = []
        pts = [(y + cs * Lb * (t - 0.5), z + sn * Lb * (t - 0.5)) for t in [j / 16 for j in range(17)]]
        path = [Vector((ctx.face_x(py, pz) - 0.012, py, pz)) for py, pz in pts]
        _emit(P, fn, *sweep(path, rounded_rect(wb, 0.003, wb * 0.45, seg=3), up=Vector((1, 0, 0))))
        back = [p + Vector((-0.004, 0, 0)) for p in path]
        P.append(('Headlamp_BladePlates_L', 'Lamp_Black', *sweep(back, rounded_rect(wb + 0.004, 0.0015, 0.0012, seg=2), up=Vector((1, 0, 0)))))
        return P
    return Part([Box(y, z, hx=Lb / 2, hy=0.0, r=rad, ang=ang)], build)


def kanat(ctx, y, z, d, fn, stil, ang, length=None):
    Lf = length or 0.04
    cs, sn = math.cos(ang), math.sin(ang)
    rad = 0.0015

    def build():
        P = []
        pts = [(y + cs * Lf * (t - 0.5), z + sn * Lf * (t - 0.5)) for t in [j / 12 for j in range(13)]]
        path = [Vector((ctx.depth_x(py, pz, 0.004, 0.0) - 0.004, py, pz)) for py, pz in pts]
        mat = ('Lamp_Shroud', 'Lamp_Chrome', 'Lamp_Black')[stil % 3]
        P.append(('Headlamp_Fins_L', mat, *sweep(path, rounded_rect(0.0015, d, 0.0006, seg=2), up=Vector((1, 0, 0)))))
        return P
    return Part([Box(y, z, hx=Lf / 2, hy=0.0, r=rad + 0.0005, ang=ang)], build)


def halka(ctx, y, z, R, fn, stil, ang):
    tube = 0.0022
    rr = R + tube + 0.0005
    cx = ctx.depth_x(y, z, rr, 0.0)
    if not _depth_ok(ctx, y, z, rr, cx, 0.014):
        return None

    def build():
        P = []
        for k, rh in enumerate([R] + ([R * 0.72] if stil == 1 and R > 0.016 else [])):
            ring = [Vector((cx - 0.004 - 0.002 * k, y + rh * math.cos(2 * math.pi * j / 72), z + rh * math.sin(2 * math.pi * j / 72))) for j in range(72)]
            _emit(P, fn, *sweep(ring, rounded_rect(2 * tube, 2 * tube, tube * 0.99, seg=3), closed=True, up=Vector((1, 0, 0))))
        r_in = min(0.009, 0.35 * R)
        cup = r_in > 0.004 and (stil == 0 or R <= 0.016)
        if cup:
            q = r_in / 0.0075
            back = [(-0.012, r_in + 0.0012), (-0.012, R + 0.0015), (-0.0105, R + 0.0015), (-0.0105, r_in + 0.0012)]
            P.append(('Headlamp_RingPlates_L', 'Lamp_Black', *lathe_loop(back, Vector((cx, y, z)), axis_seg=48)))
            prof = [(-0.009 * q, 0.0)] + [(-0.009 * q + 0.0085 * q * (f / 8) ** 0.6, r_in * (f / 8) ** 0.5) for f in range(1, 9)]
            P.append(('Headlamp_Matrix_L', 'Lamp_Reflector', *lathe(_shell_profile(prof, 0.0008), Vector((cx, y, z)), axis_seg=40)))
            _emit(P, 'uzun', *lathe([(-0.0060 * q, 0.0), (-0.0060 * q, 0.0018 * q), (-0.0066 * q, 0.0018 * q), (-0.0066 * q, 0.0)], Vector((cx, y, z)), axis_seg=24))
        else:
            back = [(-0.012, 0.0), (-0.012, R + 0.0015), (-0.0105, R + 0.0015), (-0.0105, 0.0)]
            P.append(('Headlamp_RingPlates_L', 'Lamp_Black', *lathe(back, Vector((cx, y, z)), axis_seg=48)))
        return P
    return Part([Box(y, z, r=rr)], build)


BUILDERS = {'projektor': projektor, 'canak': canak, 'hucre': hucre, 'matris': matris, 'led_nokta': led_nokta,
            'kristal': kristal, 'cip': cip, 'bicak': bicak, 'kanat': kanat, 'halka': halka}


def strip_mesh(ctx, path3, h, closed):
    return sweep(path3, rounded_rect(h, 0.004, 0.0015, seg=3), closed=closed, up=Vector((1, 0, 0)))
