# Headlamp outline families. Every family gives one or more "pods" (separate lamp openings);
# a pod is a closed counter-clockwise loop in the (y, z) plane of the car's front
# (y: + towards the car's outer side for the LEFT lamp, z: up) and a spine: a line through the
# middle of the pod that the parts are placed along.
#
# Stroke families are drawn like a thick pen line: a centre line (straight, bent, V shaped)
# with a width that changes along it and shaped end cuts (angle and rounding). Round and
# angular families are closed polygons with rounded corners.
import math
import numpy as np

FAMILIES = ['bant', 'capraz', 'bumerang', 'kanca', 'ic_L', 'dikey', 'ok', 'damla', 'iki_kat',
            'yuvarlak', 'ikiz_yuvarlak', 'koseli']

FAMILY_NAMES = {
    'bant': 'Bant (yatay, incelen)', 'capraz': 'Çapraz (eğik iner ya da çıkar)',
    'bumerang': 'Bumerang (dış uç aşağı döner)', 'kanca': 'Kanca (dış uç yukarı döner)',
    'ic_L': 'İç L (iç uç aşağı iner)', 'dikey': 'Dikey (köşede dik far)', 'ok': 'Ok (V, içe bakan)',
    'damla': 'Damla (badem)', 'iki_kat': 'İki kat (ince üst + ana alt)', 'yuvarlak': 'Yuvarlak / oval',
    'ikiz_yuvarlak': 'İkiz yuvarlak', 'koseli': 'Köşeli (yamuk, altıgen)',
}

# shape parameters: name -> (min, max, Turkish label). A family reads only the ones it needs.
PARAMS = {
    'uzunluk': (0.30, 0.68, 'Boy (m)'),
    'gen_ic': (0.030, 0.130, 'İç uç yüksekliği (m)'),
    'gen_dis': (0.026, 0.100, 'Dış uç yüksekliği (m)'),
    'gen_bacak': (0.024, 0.070, 'Bacak kalınlığı (m)'),
    'incelme': (0.5, 2.2, 'İncelme eğrisi'),
    'egim': (-0.03, 0.04, 'Dış ucun yükselmesi (m)'),
    'aci': (-35.0, 35.0, 'Çapraz açı (derece)'),
    'bacak': (0.06, 0.20, 'Bacak boyu (m)'),
    'bacak_aci': (-25.0, 35.0, 'Bacak eğimi (derece)'),
    'bukum': (0.015, 0.080, 'Büküm yarıçapı (m)'),
    'uc_ic_egim': (-0.8, 0.8, 'İç uç kesim açısı'),
    'uc_dis_egim': (-0.8, 0.8, 'Dış uç kesim açısı'),
    'uc_yuvarlak': (0.2, 1.0, 'Uç yuvarlaklığı'),
    'yukseklik': (0.05, 0.32, 'Yükseklik (m)'),
    'aralik': (0.035, 0.070, 'İki parça arası (m)'),
    'ikinci_gen': (0.020, 0.040, 'Üst parça kalınlığı (m)'),
    'kose': (0.008, 0.030, 'Köşe yarıçapı (m)'),
    'kenar_sayisi': (4, 6, 'Kenar sayısı (4 ya da 6)'),
    'yatik': (-0.25, 0.25, 'Yatıklık'),
}

FAMILY_PARAMS = {
    'bant': ['uzunluk', 'gen_ic', 'gen_dis', 'incelme', 'egim', 'uc_ic_egim', 'uc_dis_egim', 'uc_yuvarlak'],
    'capraz': ['uzunluk', 'gen_ic', 'gen_dis', 'incelme', 'aci', 'uc_ic_egim', 'uc_dis_egim', 'uc_yuvarlak'],
    'bumerang': ['uzunluk', 'gen_ic', 'gen_dis', 'gen_bacak', 'egim', 'bacak', 'bacak_aci', 'bukum', 'uc_ic_egim', 'uc_dis_egim', 'uc_yuvarlak'],
    'kanca': ['uzunluk', 'gen_ic', 'gen_dis', 'gen_bacak', 'egim', 'bacak', 'bacak_aci', 'bukum', 'uc_ic_egim', 'uc_dis_egim', 'uc_yuvarlak'],
    'ic_L': ['uzunluk', 'gen_ic', 'gen_dis', 'gen_bacak', 'egim', 'bacak', 'bacak_aci', 'bukum', 'uc_ic_egim', 'uc_dis_egim', 'uc_yuvarlak'],
    'dikey': ['yukseklik', 'gen_ic', 'gen_dis', 'yatik', 'uc_ic_egim', 'uc_dis_egim', 'uc_yuvarlak'],
    'ok': ['uzunluk', 'yukseklik', 'gen_ic', 'gen_dis', 'bukum', 'uc_dis_egim', 'uc_yuvarlak'],
    'damla': ['uzunluk', 'gen_ic', 'gen_dis', 'incelme', 'egim', 'uc_yuvarlak'],
    'iki_kat': ['uzunluk', 'gen_ic', 'gen_dis', 'ikinci_gen', 'aralik', 'egim', 'uc_ic_egim', 'uc_dis_egim', 'uc_yuvarlak'],
    'yuvarlak': ['uzunluk', 'yukseklik', 'yatik'],
    'ikiz_yuvarlak': ['uzunluk', 'yukseklik', 'aralik'],
    'koseli': ['uzunluk', 'yukseklik', 'gen_dis', 'kose', 'kenar_sayisi', 'yatik', 'egim'],
}

# per-family ranges that differ from PARAMS (so random shapes look right)
FAMILY_RANGES = {
    'dikey': {'yukseklik': (0.16, 0.32), 'gen_ic': (0.060, 0.110), 'gen_dis': (0.045, 0.100)},
    'ok': {'uzunluk': (0.30, 0.48), 'yukseklik': (0.08, 0.16), 'gen_ic': (0.030, 0.045), 'gen_dis': (0.030, 0.050), 'bukum': (0.03, 0.06)},
    'damla': {'uzunluk': (0.26, 0.42), 'gen_ic': (0.085, 0.130), 'gen_dis': (0.030, 0.055), 'uc_yuvarlak': (0.7, 1.0)},
    'iki_kat': {'gen_ic': (0.055, 0.095), 'gen_dis': (0.045, 0.080)},
    'yuvarlak': {'uzunluk': (0.16, 0.30), 'yukseklik': (0.12, 0.22)},
    'ikiz_yuvarlak': {'uzunluk': (0.12, 0.19), 'yukseklik': (0.11, 0.17)},
    'koseli': {'uzunluk': (0.36, 0.60), 'yukseklik': (0.08, 0.16), 'gen_dis': (0.04, 0.09)},
    'bumerang': {'gen_ic': (0.040, 0.100), 'gen_dis': (0.030, 0.060)},
    'kanca': {'gen_ic': (0.040, 0.100), 'gen_dis': (0.030, 0.060)},
    'ic_L': {'gen_ic': (0.030, 0.060), 'gen_dis': (0.035, 0.080)},
    'capraz': {'aci': (-30.0, 30.0)},
}


def prange(fam, name):
    return FAMILY_RANGES.get(fam, {}).get(name, PARAMS[name][:2])


def random_shape(r, fam=None):
    fam = fam or r.choice(FAMILIES)
    s = {'aile': fam}
    for k in FAMILY_PARAMS[fam]:
        a, b = prange(fam, k)
        s[k] = r.choice([4, 6]) if k == 'kenar_sayisi' else round(r.uniform(a, b), 4)
    return s


def default_shape(fam):
    s = {'aile': fam}
    for k in FAMILY_PARAMS[fam]:
        a, b = prange(fam, k)
        s[k] = 6 if k == 'kenar_sayisi' else round((a + b) / 2, 4)
    return s


# ------------------------------------------------------------------ 2D helpers
def _sub(a, b): return (a[0] - b[0], a[1] - b[1])
def _add(a, b): return (a[0] + b[0], a[1] + b[1])
def _mul(a, s): return (a[0] * s, a[1] * s)
def _len(a): return math.hypot(a[0], a[1])
def _nrm(a):
    l = _len(a) or 1e-12
    return (a[0] / l, a[1] / l)
def _cross(a, b): return a[0] * b[1] - a[1] * b[0]
def _left(a): return (-a[1], a[0])


def area(loop):
    return 0.5 * sum(loop[i - 1][0] * loop[i][1] - loop[i][0] * loop[i - 1][1] for i in range(len(loop)))


def resample(pts, step, closed=True):
    P = list(pts) + ([pts[0]] if closed else [])
    L = [0.0]
    for a, b in zip(P[:-1], P[1:]):
        L.append(L[-1] + _len(_sub(b, a)))
    n = max(8, int(round(L[-1] / step)))
    out, i = [], 0
    for k in range(n + (0 if closed else 1)):
        d = L[-1] * k / n
        while i < len(L) - 2 and L[i + 1] < d:
            i += 1
        f = (d - L[i]) / max(L[i + 1] - L[i], 1e-12)
        out.append(_add(P[i], _mul(_sub(P[i + 1], P[i]), min(1.0, max(0.0, f)))))
    return out


def polyline_length(P):
    return sum(_len(_sub(b, a)) for a, b in zip(P[:-1], P[1:]))


def at_length(P, d):
    """point and tangent at arc length d along an open polyline (clamped)"""
    acc = 0.0
    for a, b in zip(P[:-1], P[1:]):
        l = _len(_sub(b, a))
        if acc + l >= d or b is P[-1]:
            f = 0.0 if l == 0 else min(1.0, max(0.0, (d - acc) / l))
            return _add(a, _mul(_sub(b, a), f)), _nrm(_sub(b, a))
        acc += l
    return P[-1], _nrm(_sub(P[-1], P[-2]))


def fillet_corner(P, a, b, r, n=10):
    """arc replacing corner P (incoming direction a, outgoing b, unit vectors) by radius r;
    returns (points, tangent length)"""
    c = max(-1.0, min(1.0, a[0] * b[0] + a[1] * b[1]))
    defl = math.acos(c)
    if defl < 1e-4:
        return [P], 0.0
    t = r * math.tan(defl / 2)
    S = _sub(P, _mul(a, t)); E = _add(P, _mul(b, t))
    sgn = 1.0 if _cross(a, b) > 0 else -1.0
    C = _add(S, _mul(_left(a), r * sgn))
    a0 = math.atan2(S[1] - C[1], S[0] - C[0]); a1 = a0 + sgn * defl
    return [(C[0] + r * math.cos(a0 + (a1 - a0) * k / n), C[1] + r * math.sin(a0 + (a1 - a0) * k / n)) for k in range(n + 1)], t


def fillet_polyline(ctrl, radii, step=0.002):
    """open polyline through ctrl points, interior corners rounded with radii[i]"""
    pts = [ctrl[0]]
    for i in range(1, len(ctrl) - 1):
        a = _nrm(_sub(ctrl[i], ctrl[i - 1])); b = _nrm(_sub(ctrl[i + 1], ctrl[i]))
        arc, t = fillet_corner(ctrl[i], a, b, radii[i], n=24)
        pts += arc
    pts.append(ctrl[-1])
    return resample(pts, step, closed=False)


def fillet_polygon(corners, r, n=12):
    pts = []
    m = len(corners)
    for i in range(m):
        a = _nrm(_sub(corners[i], corners[i - 1])); b = _nrm(_sub(corners[(i + 1) % m], corners[i]))
        arc, t = fillet_corner(corners[i], a, b, r, n)
        pts += arc
    return pts


def simple(loop):
    """True if the closed loop does not cross itself"""
    n = len(loop)
    P = np.array(loop)
    A = P; B = np.roll(P, -1, axis=0)
    for i in range(n):
        a, b = A[i], B[i]
        # segments j not adjacent to i
        idx = np.array([j for j in range(n) if j != i and j != (i + 1) % n and j != (i - 1) % n])
        if len(idx) == 0:
            continue
        c, d = A[idx], B[idx]
        def orient(p, q, r):
            return (q[..., 0] - p[..., 0]) * (r[..., 1] - p[..., 1]) - (q[..., 1] - p[..., 1]) * (r[..., 0] - p[..., 0])
        o1 = orient(a, b, c); o2 = orient(a, b, d)
        o3 = orient(c, d, a[None, :]); o4 = orient(c, d, b[None, :])
        if np.any((o1 * o2 < 0) & (o3 * o4 < 0)):
            return False
    return True


class Pod:
    """one lamp opening: border loop (CCW), spine (open polyline), signed distance"""
    def __init__(self, loop, spine):
        if area(loop) < 0:
            loop = loop[::-1]
        self.loop = loop
        self.spine = spine
        P = np.array(loop); self.A = P; self.B = np.roll(P, -1, axis=0)
        self.D = self.B - self.A
        self.L2 = np.maximum((self.D ** 2).sum(1), 1e-14)

    def clear(self, y, z):
        """signed distance from (y, z) to the border, positive inside"""
        p = np.array([y, z])
        t = np.clip(((p - self.A) * self.D).sum(1) / self.L2, 0, 1)
        q = self.A + self.D * t[:, None]
        d = np.sqrt(((q - p) ** 2).sum(1)).min()
        ya, za, yb, zb = self.A[:, 0], self.A[:, 1], self.B[:, 0], self.B[:, 1]
        cond = (za > z) != (zb > z)
        with np.errstate(divide='ignore', invalid='ignore'):
            xc = ya + (z - za) * (yb - ya) / (zb - za)
        inside = np.count_nonzero(cond & (y < xc)) % 2 == 1
        return float(d if inside else -d)

    def clear_many(self, pts):
        return np.array([self.clear(y, z) for (y, z) in pts])


# ------------------------------------------------------------------ strokes
def stroke(ctrl, widths, bends, cap_in, cap_out, round_, step=0.003):
    """thick pen line. ctrl: centre line control points; widths: width at each control point;
    bends: corner radii at interior control points; cap_*: end cut slant (-0.8..0.8);
    round_: 0..1 rounding of the end corners. Returns (loop, spine) or None."""
    # extend both ends straight so the end cuts have a straight run to work on
    wmax = max(widths)
    t0 = _nrm(_sub(ctrl[1], ctrl[0])); t1 = _nrm(_sub(ctrl[-1], ctrl[-2]))
    ext = wmax * 1.2
    C = fillet_polyline([_sub(ctrl[0], _mul(t0, ext))] + list(ctrl) + [_add(ctrl[-1], _mul(t1, ext))],
                        [0] + [0] + list(bends) + [0] + [0], step=0.001)
    # arc length of each control point along C (by nearest sample)
    Ls = [0.0]
    for a, b in zip(C[:-1], C[1:]):
        Ls.append(Ls[-1] + _len(_sub(b, a)))
    Ltot = Ls[-1]
    s_start, s_end = ext, Ltot - ext
    # width function by arc length: linear between control points (their positions measured on C)
    knots = [s_start]
    for i in range(1, len(ctrl) - 1):
        j = int(np.argmin([_len(_sub(p, ctrl[i])) for p in C]))
        knots.append(Ls[j])
    knots.append(s_end)

    def width(s):
        if s <= knots[0]: return widths[0]
        if s >= knots[-1]: return widths[-1]
        for k in range(len(knots) - 1):
            if s <= knots[k + 1]:
                f = (s - knots[k]) / max(knots[k + 1] - knots[k], 1e-9)
                return widths[k] + (widths[k + 1] - widths[k]) * f
        return widths[-1]

    def side(s, sgn):
        p, t = at_length(C, s)
        return _add(p, _mul(_left(t), sgn * width(s) / 2))

    def cap(s_c, T, w, slant, outward):
        """corners of an end cut at arc length s_c; T points out of the shape"""
        N = _left(T)
        PL = _add(_add(at_length(C, s_c)[0], _mul(N, w / 2)), _mul(T, slant * w / 2))
        PR = _add(_sub(at_length(C, s_c)[0], _mul(N, w / 2)), _mul(T, -slant * w / 2))
        D = _nrm(_sub(PR, PL))
        dl = math.acos(max(-1, min(1, T[0] * D[0] + T[1] * D[1])))
        dr = math.acos(max(-1, min(1, D[0] * -T[0] + D[1] * -T[1])))
        cut = _len(_sub(PR, PL))
        rmax = 0.98 * cut / (math.tan(dl / 2) + math.tan(dr / 2))
        rc = max(0.0095, min(rmax, w * 0.5) * round_)
        if rc > rmax:
            return None
        arcL, tl = fillet_corner(PL, T, D, rc, 12)
        arcR, tr = fillet_corner(PR, D, _mul(T, -1), rc, 12)
        return PL, PR, arcL, arcR, tl, tr

    # end cap (s_end, outward +T)
    Te = at_length(C, s_end)[1]; we = width(s_end)
    ce = cap(s_end, Te, we, cap_out, True)
    if ce is None: return None
    PLe, PRe, aLe, aRe, tle, tre = ce
    # start cap: outward is -T; walking it with T' = -T swaps left and right
    Ts = at_length(C, s_start)[1]; Ts_out = _mul(Ts, -1); ws = width(s_start)
    cs_ = cap(s_start, Ts_out, ws, cap_in, True)
    if cs_ is None: return None
    PLs, PRs, aLs, aRs, tls, trs = cs_
    # with outward -T the "left" (N of -T) is the right side of the line
    left_end = s_end + cap_out * we / 2 - tle      # along +N side
    right_end = s_end - cap_out * we / 2 - tre     # along -N side
    right_start = s_start - cap_in * ws / 2 + tls  # -N side begins after start cap (PLs is on -N side)
    left_start = s_start + cap_in * ws / 2 + trs
    if left_end <= left_start + 0.01 or right_end <= right_start + 0.01:
        return None
    nL = max(4, int((left_end - left_start) / step)); nR = max(4, int((right_end - right_start) / step))
    left = [side(left_start + (left_end - left_start) * k / nL, +1) for k in range(nL + 1)]
    right = [side(right_start + (right_end - right_start) * k / nR, -1) for k in range(nR + 1)]
    loop = left + aLe[1:-1] + aRe[1:-1] + right[::-1] + aLs[1:-1] + aRs[1:-1]
    loop = resample(loop, step)
    if not simple(loop):
        return None
    # spine: the centre line trimmed a little inside the ends
    m0 = s_start + 0.35 * ws; m1 = s_end - 0.35 * we
    n = max(8, int((m1 - m0) / 0.004))
    spine = [at_length(C, m0 + (m1 - m0) * k / n)[0] for k in range(n + 1)]
    return loop, spine


def ellipse(cy, cz, a, b, rot=0.0, n=160):
    c, s = math.cos(rot), math.sin(rot)
    pts = [(a * math.cos(2 * math.pi * k / n), b * math.sin(2 * math.pi * k / n)) for k in range(n)]
    return [(cy + x * c - y * s, cz + x * s + y * c) for x, y in pts]


def axis_spine(loop, margin=0.0):
    """principal axis of a loop, clipped to the inside"""
    P = np.array(loop); c = P.mean(0)
    w, V = np.linalg.eigh(np.cov((P - c).T))
    ax = V[:, np.argmax(w)]
    if ax[0] < 0: ax = -ax
    pod = Pod(loop, [])
    ts = np.linspace(-1.0, 1.0, 401)
    inside = [t for t in ts if pod.clear(*(c + ax * t)) > margin]
    t0, t1 = min(inside), max(inside)
    return [tuple(c + ax * (t0 + (t1 - t0) * k / 40)) for k in range(41)]


# ------------------------------------------------------------------ families
def make_pods(s):
    """shape spec -> list of Pod, or None if the parameters give a broken outline"""
    fam = s['aile']
    g = lambda k: s.get(k, default_shape(fam).get(k))
    L = g('uzunluk')
    pods = []
    if fam in ('bant', 'capraz', 'damla'):
        if fam == 'capraz':
            dz = -L * math.tan(math.radians(g('aci'))) / 2
            ctrl = [(-L / 2, -dz), (L / 2, dz)]
        else:
            ctrl = [(-L / 2, 0.0), (L / 2, g('egim'))]
        # taper: insert a middle knot so the width follows the curve exponent
        wi, wo, p = g('gen_ic'), g('gen_dis'), g('incelme')
        mid = (0.5 * (ctrl[0][0] + ctrl[1][0]), 0.5 * (ctrl[0][1] + ctrl[1][1]))
        res = stroke([ctrl[0], mid, ctrl[1]], [wi, wi + (wo - wi) * 0.5 ** p, wo], [0.0],
                     g('uc_ic_egim') if fam != 'damla' else 0.0, g('uc_dis_egim') if fam != 'damla' else 0.0, g('uc_yuvarlak'))
        if res: pods.append(Pod(*res))
    elif fam in ('bumerang', 'kanca', 'ic_L'):
        leg, lean = g('bacak'), math.radians(g('bacak_aci'))
        wi, wo, wl = g('gen_ic'), g('gen_dis'), g('gen_bacak')
        rb = max(g('bukum'), 0.55 * max(wo, wl) + 0.018)
        if fam == 'ic_L':
            top = [(-L / 2, 0.0), (L / 2, g('egim'))]
            foot = (top[0][0] - leg * math.sin(lean), top[0][1] - leg * math.cos(lean))
            ctrl = [foot, top[0], top[1]]
            widths = [wl, wi, wo]
        else:
            sgn = -1 if fam == 'bumerang' else 1
            corner = (L / 2, g('egim'))
            tip = (corner[0] + leg * math.sin(lean), corner[1] + sgn * leg * math.cos(lean))
            ctrl = [(-L / 2, 0.0), corner, tip]
            widths = [wi, wo, wl]
        res = stroke(ctrl, widths, [rb], g('uc_ic_egim'), g('uc_dis_egim'), g('uc_yuvarlak'))
        if res: pods.append(Pod(*res))
    elif fam == 'dikey':
        H, lean = g('yukseklik'), g('yatik')
        ctrl = [(-lean * H / 2, -H / 2), (0.0, 0.0), (lean * H / 2, H / 2)]
        wb, wt = g('gen_ic'), g('gen_dis')
        res = stroke(ctrl, [wb, (wb + wt) / 2, wt], [0.0], g('uc_ic_egim'), g('uc_dis_egim'), g('uc_yuvarlak'))
        if res: pods.append(Pod(*res))
    elif fam == 'ok':
        H = g('yukseklik'); w = g('gen_ic')
        rb = max(g('bukum'), 0.55 * w + 0.018)
        ctrl = [(L / 2, H / 2), (-L / 2, 0.0), (L / 2, -H / 2)]
        res = stroke(ctrl, [g('gen_dis'), w, g('gen_dis')], [rb], g('uc_dis_egim'), -g('uc_dis_egim'), g('uc_yuvarlak'))
        if res: pods.append(Pod(*res))
    elif fam == 'iki_kat':
        gap, wt, wm = g('aralik'), g('ikinci_gen'), (g('gen_ic') + g('gen_dis')) / 2
        z_top = wm / 2 + gap + wt / 2
        res1 = stroke([(-L / 2, z_top), (0, z_top + g('egim') / 2), (L / 2, z_top + g('egim'))], [wt, wt, wt * 0.9], [0.0],
                      g('uc_ic_egim'), g('uc_dis_egim'), g('uc_yuvarlak'))
        L2 = L * 0.86
        res2 = stroke([(-L / 2, 0.0), (-L / 2 + L2 / 2, g('egim') / 2), (-L / 2 + L2, g('egim') * L2 / L)],
                      [g('gen_ic'), wm, g('gen_dis')], [0.0], g('uc_ic_egim'), g('uc_dis_egim'), g('uc_yuvarlak'))
        if res1 and res2:
            pods += [Pod(*res1), Pod(*res2)]
    elif fam == 'yuvarlak':
        loop = resample(ellipse(0, 0, L / 2, g('yukseklik') / 2, g('yatik') * 0.6), 0.003)
        pods.append(Pod(loop, axis_spine(loop)))
    elif fam == 'ikiz_yuvarlak':
        gap = g('aralik'); a, b = L / 2, g('yukseklik') / 2
        for k, cy in enumerate((-(a + gap / 2), a + gap / 2)):
            sc = 1.0 if k == 0 else 0.86
            loop = resample(ellipse(cy, 0, a * sc, b * sc), 0.003)
            pods.append(Pod(loop, axis_spine(loop)))
    elif fam == 'koseli':
        H, n, lean, r = g('yukseklik'), int(g('kenar_sayisi')), g('yatik'), g('kose')
        ho = g('gen_dis'); dz = g('egim')
        if n == 4:
            corners = [(-L / 2 - lean * H, -H / 2), (L / 2, dz - ho / 2), (L / 2 + lean * ho, dz + ho / 2), (-L / 2 + lean * H, H / 2)]
        else:
            corners = [(-L / 2, -H * 0.25), (-L / 2 + H * 0.35, -H / 2), (L / 2 - ho * 0.4, dz - ho / 2),
                       (L / 2, dz), (L / 2 - ho * 0.4 + lean * ho, dz + ho / 2), (-L / 2 + H * 0.35 + lean * H, H / 2), (-L / 2, H * 0.25)]
        if area(corners) < 0: corners = corners[::-1]
        # convex check (fillets need convex corners)
        m = len(corners)
        if any(_cross(_sub(corners[i], corners[i - 1]), _sub(corners[(i + 1) % m], corners[i])) <= 0 for i in range(m)):
            return None
        loop = resample(fillet_polygon(corners, r), 0.003)
        if not simple(loop): return None
        pods.append(Pod(loop, axis_spine(loop)))
    if not pods:
        return None
    # centre the whole module on the origin
    ys = [p[0] for pod in pods for p in pod.loop]; zs = [p[1] for pod in pods for p in pod.loop]
    cy, cz = (min(ys) + max(ys)) / 2, (min(zs) + max(zs)) / 2
    out = []
    for pod in pods:
        out.append(Pod([(y - cy, z - cz) for y, z in pod.loop], [(y - cy, z - cz) for y, z in pod.spine]))
    # pods must keep apart (their bays need room)
    for i in range(len(out)):
        for j in range(i + 1, len(out)):
            if min(-out[j].clear(y, z) for y, z in out[i].loop[::3]) < 0.034:
                return None
    # every pod must be at least 22 mm wide somewhere along its spine, and its housing (inset)
    # and bay (outset) loops must stay clean
    for pod in out:
        if max(pod.clear(y, z) for y, z in pod.spine) < 0.016:
            return None
        for d in (-0.0066, 0.0125):
            if not simple(_offset(pod.loop, d)):
                return None
    return out


def _offset(pts, d):
    n = len(pts); out = []
    for i in range(n):
        a, b = pts[i - 1], pts[(i + 1) % n]
        ty, tz = b[0] - a[0], b[1] - a[1]
        l = math.hypot(ty, tz) or 1.0
        out.append((pts[i][0] + tz / l * d, pts[i][1] - ty / l * d))
    return out
