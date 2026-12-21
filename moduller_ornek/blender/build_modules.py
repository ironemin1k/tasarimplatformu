# Valtorre example modules: one headlamp (left, mirrored for the right) and one grille.
# Built in Blender from code so every surface is a structured quad grid: no booleans, no
# triangle-fill fans, no stretched faces. Run:  blender -b -P build_modules.py -- <outdir>
#   (or with the bpy Python module: python build_modules.py <outdir>)
# Output: valtorre_moduller.blend, headlamp_L.glb, grille.glb
#
# Frame (same as the Valtorre Blender fleet): 1 unit = 1 m, +X forward, +Z up, +Y = car's left.
# Each module's origin is the centre of its bay opening on the body surface; the module lies
# behind it (-X). The headlamp is the LEFT one; the right one is the same mesh mirrored in Y.
import bpy, bmesh, math, os, sys
from mathutils import Vector, Matrix

OUT = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv else (sys.argv[1] if len(sys.argv) > 1 else '.')
os.makedirs(OUT, exist_ok=True)

# ------------------------------------------------------------------ scene
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def coll(name):
    c = bpy.data.collections.new(name)
    scene.collection.children.link(c)
    return c


# ------------------------------------------------------------------ materials
def principled(name, color, metallic=0.0, rough=0.5, transmission=0.0, ior=1.5, emission=None,
               coat=0.0, alpha=1.0, spec=0.5):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*color, 1)
    b.inputs['Metallic'].default_value = metallic
    b.inputs['Roughness'].default_value = rough
    b.inputs['IOR'].default_value = ior
    b.inputs['Transmission Weight'].default_value = transmission
    b.inputs['Coat Weight'].default_value = coat
    b.inputs['Specular IOR Level'].default_value = spec
    if emission:
        b.inputs['Emission Color'].default_value = (*emission, 1)
        b.inputs['Emission Strength'].default_value = 0.0   # lamps start off, like the fleet
    if transmission > 0:
        m.surface_render_method = 'DITHERED'
    return m


M = {
    # headlamp
    'Lamp_Housing':   principled('Lamp_Housing', (0.012, 0.012, 0.013), rough=0.55),
    'Lamp_Bezel':     principled('Lamp_Bezel', (0.07, 0.072, 0.078), metallic=1.0, rough=0.32),
    'Lamp_Reflector': principled('Lamp_Reflector', (0.92, 0.92, 0.93), metallic=1.0, rough=0.04),
    'Lamp_Shroud':    principled('Lamp_Shroud', (0.55, 0.56, 0.58), metallic=1.0, rough=0.22),
    'Lamp_Black':     principled('Lamp_Black', (0.006, 0.006, 0.007), rough=0.25, coat=0.6),
    'Glass_Lamp_Outer': principled('Glass_Lamp_Outer', (1, 1, 1), rough=0.0, transmission=1.0, ior=1.58),
    'Lamp_Frit':      principled('Lamp_Frit', (0.004, 0.004, 0.005), rough=0.08, coat=1.0),
    'Glass_Projector':  principled('Glass_Projector', (1, 1, 1), rough=0.0, transmission=1.0, ior=1.52),
    # lamp functions (names and "on" strengths as in the fleet's lights.py)
    'Lamp_DRL':        principled('Lamp_DRL', (0.85, 0.86, 0.88), rough=0.35, emission=(1.00, 0.97, 0.92)),
    'Lamp_Low':        principled('Lamp_Low', (0.70, 0.72, 0.74), rough=0.15, emission=(1.00, 0.96, 0.90)),
    'Lamp_High':       principled('Lamp_High', (0.70, 0.72, 0.74), rough=0.15, emission=(0.92, 0.95, 1.00)),
    'Lamp_Turn_Front': principled('Lamp_Turn_Front', (0.55, 0.42, 0.25), rough=0.15, emission=(1.00, 0.42, 0.02)),
    # grille
    'Grille_Frame':  principled('Grille_Frame', (0.16, 0.165, 0.17), metallic=1.0, rough=0.18),
    'Grille_Blade':  principled('Grille_Blade', (0.006, 0.006, 0.007), rough=0.32, coat=0.3),
    'Grille_Backer': principled('Grille_Backer', (0.0015, 0.0015, 0.0015), rough=0.9, spec=0.15),
    'Emblem':        principled('Emblem', (0.9, 0.9, 0.92), metallic=1.0, rough=0.08),
    'Emblem_Enamel': principled('Emblem_Enamel', (0.005, 0.030, 0.026), rough=0.1, coat=1.0),   # brand #10302d
}
for nm, on in {'Lamp_DRL': 25.0, 'Lamp_Low': 40.0, 'Lamp_High': 55.0, 'Lamp_Turn_Front': 28.0}.items():
    M[nm]['lamp_on'] = on


# ------------------------------------------------------------------ mesh helpers
def make_obj(name, verts, faces, mats, mat_idx=None, col=None, sharp_deg=35.0):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    me.validate(clean_customdata=False)
    for m in mats:
        me.materials.append(m)
    if mat_idx is not None:
        for p, i in zip(me.polygons, mat_idx):
            p.material_index = i
    ob = bpy.data.objects.new(name, me)
    (col or scene.collection).objects.link(ob)
    # outward normals, smooth shading with hard edges above the crease angle
    bm = bmesh.new(); bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me); bm.free()
    me.shade_smooth()
    me.set_sharp_from_angle(angle=math.radians(sharp_deg))
    return ob


def solidify_away(ob, thickness, away):
    """solidify an open surface so the new wall lies on the side `away` (a direction)"""
    me = ob.data
    n = sum((p.normal * p.area for p in me.polygons), Vector())
    sm = ob.modifiers.new('wall', 'SOLIDIFY'); sm.thickness = thickness
    sm.offset = 1.0 if n.dot(away) > 0 else -1.0
    sm.use_even_offset = True; sm.use_rim = True
    return sm


def grid_faces(nu, nv, base=0, wrap_u=False):
    """quads of a (nu+1) x (nv+1) grid (or nu x (nv+1) when wrapped in u)"""
    f = []
    cols = nu if wrap_u else nu + 1
    for i in range(nu):
        i1 = (i + 1) % cols
        for j in range(nv):
            f.append((base + i * (nv + 1) + j, base + i1 * (nv + 1) + j, base + i1 * (nv + 1) + j + 1, base + i * (nv + 1) + j + 1))
    return f


def sweep(path, section, closed=False, up=Vector((1, 0, 0)), caps=True):
    """tube along path; section: 2D points (a, b) in the frame (N, B) around the path,
    counter-clockwise. B starts as `up` and is parallel-transported along the path."""
    n = len(path)
    T = []
    for i in range(n):
        a = path[(i - 1) % n] if (closed or i > 0) else path[i]
        b = path[(i + 1) % n] if (closed or i < n - 1) else path[i]
        T.append((b - a).normalized())
    B = (up - up.dot(T[0]) * T[0]).normalized()
    verts = []
    ns = len(section)
    for i in range(n):
        if i > 0:
            B = (B - B.dot(T[i]) * T[i]).normalized()
        N = T[i].cross(B).normalized()
        for (a, b) in section:
            verts.append(path[i] + N * a + B * b)
    faces = []
    rows = n if closed else n - 1
    for i in range(rows):
        i1 = (i + 1) % n
        for k in range(ns):
            k1 = (k + 1) % ns
            faces.append((i * ns + k, i * ns + k1, i1 * ns + k1, i1 * ns + k))
    if not closed and caps:
        # caps as quad strips folded to the section centre line (no n-gons, no fans)
        for end, flip in ((0, True), (n - 1, False)):
            c = len(verts)
            ring = [end * ns + k for k in range(ns)]
            centre = sum((verts[r] for r in ring), Vector()) / ns
            verts.append(centre)
            for k in range(ns):
                tri = (ring[k], ring[(k + 1) % ns], c)
                faces.append(tri[::-1] if flip else tri)
    return verts, faces


def rounded_rect(w, h, r, seg=4, tilt=0.0):
    """2D rounded rectangle centred on 0, counter-clockwise, optionally rotated by tilt (rad)"""
    pts = []
    for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        for s in range(seg + 1):
            a = math.radians(a0 + 90 * s / seg)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    c, s_ = math.cos(tilt), math.sin(tilt)
    return [(x * c - y * s_, x * s_ + y * c) for x, y in pts]


def lathe(profile, centre, axis_seg=56):
    """surface of revolution around +X through centre; profile: (x, r) from back to front.
    r == 0 at an end closes it with a pole."""
    verts, faces = [], []
    rings = []
    for (x, r) in profile:
        if r <= 1e-7:
            rings.append([len(verts)]); verts.append(centre + Vector((x, 0, 0)))
        else:
            ring = []
            for k in range(axis_seg):
                a = 2 * math.pi * k / axis_seg
                ring.append(len(verts)); verts.append(centre + Vector((x, r * math.cos(a), r * math.sin(a))))
            rings.append(ring)
    for ra, rb in zip(rings[:-1], rings[1:]):
        if len(ra) == 1:
            for k in range(axis_seg): faces.append((ra[0], rb[(k + 1) % axis_seg], rb[k]))
        elif len(rb) == 1:
            for k in range(axis_seg): faces.append((ra[k], ra[(k + 1) % axis_seg], rb[0]))
        else:
            for k in range(axis_seg):
                k1 = (k + 1) % axis_seg
                faces.append((ra[k], ra[k1], rb[k1], rb[k]))
    return verts, faces


# ================================================================== HEADLAMP (left)
H = coll('Headlamp_L')
Y0, Y1 = -0.28, 0.28                     # inner (towards the car's centre) and outer end


def v_bot(s): return -0.050 + 0.026 * s ** 1.5
def v_top(s): return 0.055 - 0.014 * s


def outline(s, t, grow=0.0, shrink=1.0, cz=0.0):
    """point of the lamp's face in (y, z). s: 0 inner end .. 1 outer end, t: 0 bottom .. 1 top.
    Ends are superellipse-rounded; the outer end leans back at the top."""
    p = 4.0
    e = abs(2 * t - 1)
    ret = 1 - (1 - e ** p) ** (1 / p)
    y_in = Y0 + 0.020 * ret
    y_out = Y1 - 0.040 * t - 0.028 * ret
    y = y_in + s * (y_out - y_in)
    z = v_bot(s) + t * (v_top(s) - v_bot(s))
    # grow outwards (normal of the outline) / shrink towards the centre line
    if grow:
        # ends and edges move out by `grow`
        if s < 0.02: y -= grow * (1 - s / 0.02)
        if s > 0.98: y += grow * ((s - 0.98) / 0.02)
        z += grow * (2 * t - 1)
    if shrink != 1.0:
        yc, zc = 0.0, (v_bot(s) + v_top(s)) / 2 + cz
        y = yc + (y - yc) * shrink
        z = zc + (z - zc) * shrink
    return y, z


def face_x(y, z):
    """the body surface at the lamp: sweeps back towards the outer end and curves vertically"""
    u = (y - Y0) / (Y1 - Y0)
    return -0.105 * max(u, 0) ** 2.0 - 1.4 * z * z


NU, NV = 72, 18
def border_params():
    """(s, t) around the outline, counter-clockwise seen from the front"""
    ps = [(i / NU, 0.0) for i in range(NU)]
    ps += [(1.0, j / NV) for j in range(NV)]
    ps += [(1 - i / NU, 1.0) for i in range(NU)]
    ps += [(0.0, 1 - j / NV) for j in range(NV)]
    return ps


# ---- outer lens: 3 mm polycarbonate shell, edges rounded with one extra ring
def lens():
    verts, faces = [], []
    front = lambda s, t: (lambda y, z: Vector((face_x(y, z), y, z)))(*outline(s, t))
    for i in range(NU + 1):
        for j in range(NV + 1):
            verts.append(front(i / NU, j / NV))
    faces += grid_faces(NU, NV)
    nb = len(verts)
    for i in range(NU + 1):
        for j in range(NV + 1):
            verts.append(verts[i * (NV + 1) + j] + Vector((-0.003, 0, 0)))
    faces += [f[::-1] for f in grid_faces(NU, NV, base=nb)]
    # rim: front border -> mid ring (0.6 mm out, 1.5 mm back) -> back border
    bp = border_params()
    idx = lambda s, t: round(s * NU) * (NV + 1) + round(t * NV)
    mid0 = len(verts)
    for (s, t) in bp:
        y, z = outline(s, t, grow=0.0006)
        verts.append(Vector((face_x(y, z) - 0.0015, y, z)))
    L = len(bp)
    for k in range(L):
        k1 = (k + 1) % L
        a, b = idx(*bp[k]), idx(*bp[k1])
        faces.append((a, mid0 + k, mid0 + k1, b)[::-1])
        faces.append((mid0 + k, nb + a, nb + b, mid0 + k1)[::-1])
    # black ceramic print on the inside of the lens edge (hides the housing flange), as on real lamps
    midx = [0] * (NU * NV)
    for i in range(NU):
        for j in range(NV):
            midx.append(1 if (i < 2 or i >= NU - 2 or j < 1 or j >= NV - 1) else 0)
    midx += [1] * (2 * L)
    return make_obj('Headlamp_Lens_L', verts, faces, [M['Glass_Lamp_Outer'], M['Lamp_Frit']], midx, col=H, sharp_deg=60)


# ---- housing: a cup from a flange 1.5 mm behind the lens to the back plate, 2 mm wall
HK = 10


def housing_ring(s, t, k, K=HK):
    """inner surface of the housing: ring k of K from the flange (0) to the back plate (K)"""
    return _ring_point(s, t, k, K)


def housing():
    K = HK                         # rings from the flange to the back
    bp = border_params(); L = len(bp)
    verts, faces, midx = [], [], []
    ring_point = lambda s, t, k: _ring_point(s, t, k, K)
    return _housing(K, bp, L, verts, faces, midx, ring_point)


def _ring_point(s, t, k, K):
    f = k / K
    # flange 1.5 mm inside the lens outline: the lens covers it (black print on its edge) and
    # the body's cut edge can come up to the lens with a small even gap
    y0, z0 = outline(s, t, grow=-0.0015)
    x0 = face_x(y0, z0) - 0.0045
    y1, z1 = outline(s, t, shrink=0.86, cz=0.004)
    u = (y1 - Y0) / (Y1 - Y0)
    x1 = -0.150 - 0.055 * max(u, 0) ** 2
    # wall bulges a little so the cup is not a straight frustum
    w = f ** 1.4
    return Vector((x0 + (x1 - x0) * f, y0 + (y1 - y0) * w, z0 + (z1 - z0) * w))


def _housing(K, bp, L, verts, faces, midx, ring_point):
    for k in range(K + 1):
        for (s, t) in bp:
            verts.append(ring_point(s, t, k))
    for k in range(K):
        for q in range(L):
            q1 = (q + 1) % L
            faces.append((k * L + q, k * L + q1, (k + 1) * L + q1, (k + 1) * L + q)); midx.append(0)
    # back plate as a grid over the same (s, t) parameters: its border is the last ring
    gb = len(verts)
    gi = {}
    for i in range(NU + 1):
        for j in range(NV + 1):
            s, t = i / NU, j / NV
            on_border = i in (0, NU) or j in (0, NV)
            if on_border:
                q = bp.index((s if s < 1 else 1.0, t if t < 1 else 1.0)) if (s, t) in bp else None
                if q is None:
                    # corners and the closing points of the loop
                    for qq, (ss, tt) in enumerate(bp):
                        if abs(ss - s) < 1e-9 and abs(tt - t) < 1e-9: q = qq
                gi[(i, j)] = K * L + q
            else:
                y, z = outline(s, t, shrink=0.86, cz=0.004)
                u = (y - Y0) / (Y1 - Y0)
                gi[(i, j)] = len(verts)
                verts.append(Vector((-0.150 - 0.055 * max(u, 0) ** 2, y, z)))
    for i in range(NU):
        for j in range(NV):
            faces.append((gi[(i, j)], gi[(i + 1, j)], gi[(i + 1, j + 1)], gi[(i, j + 1)])); midx.append(1)
    ob = make_obj('Headlamp_Housing_L', verts, faces, [M['Lamp_Housing'], M['Lamp_Bezel']], midx, col=H)
    # 2 mm wall outwards (away from the cavity: backwards overall)
    solidify_away(ob, 0.002, Vector((-1, 0, 0)))
    return ob


# ---- projector modules: chrome reflector bowl, satin shroud, glass lens, emitter
def projector(name, y, z, kind):
    c = Vector((face_x(y, z) - 0.030, y, z))
    r_lens, r_bowl = 0.026, 0.034
    objs = []
    # reflector: paraboloid bowl from the back pole to the rim, closed with a thin lip (solid)
    prof = []
    for k in range(13):
        f = k / 12
        prof.append((-0.055 + 0.050 * f ** 0.55, r_bowl * f ** 0.5 if k else 0.0))
    prof_out = [(x - 0.0015, r + 0.0015) for (x, r) in reversed(prof[1:])] + [(-0.0582, 0.0)]
    v, f = lathe(prof + prof_out, c)
    objs.append(make_obj(name + '_Reflector', v, f, [M['Lamp_Reflector']], col=H, sharp_deg=50))
    # shroud: ring from the bowl rim to the lens, stepped
    sh = [(-0.004, r_bowl + 0.0015), (0.000, r_bowl + 0.0015), (0.004, r_lens + 0.0045), (0.012, r_lens + 0.0040),
          (0.014, r_lens + 0.0022), (0.0138, r_lens + 0.0010), (0.008, r_lens + 0.0010), (0.001, r_bowl - 0.0005),
          (-0.004, r_bowl - 0.0005)]
    # closed loop: lathe the loop as rings and connect the last ring back to the first
    v, f = lathe(sh, c)
    n = 56
    last, first = (len(sh) - 1) * n, 0
    for k in range(n):
        k1 = (k + 1) % n
        f.append((last + k, last + k1, first + k1, first + k))
    objs.append(make_obj(name + '_Shroud', v, f, [M['Lamp_Shroud']], col=H, sharp_deg=40))
    # glass lens: plano-convex, front aspheric dome, flat back, inside the shroud's inner ring
    gl = [(0.0105, 0.0)]
    for k in range(1, 13):
        a = k / 12
        rr = (r_lens - 0.0004) * math.sin(a * math.pi / 2)
        gl.append((0.0105 + 0.0105 * (1 - (rr / r_lens) ** 2) ** 0.9 - 0.0105 * 1.0 + 0.0105 * 0 , rr))
    # recompute: dome height 10.5 mm at the centre, 0 at the rim
    gl = [(0.0105 + 0.0105 * (1 - (r / r_lens) ** 2) ** 0.9, r) for (_, r) in gl]
    gl += [(0.0095, r_lens - 0.0004), (0.0095, 0.0)]
    v, f = lathe(gl, c)
    objs.append(make_obj(name + '_Glass', v, f, [M['Glass_Projector']], col=H, sharp_deg=45))
    # emitter disc deep in the bowl (the lamp function the game switches)
    em = [(-0.040, 0.0), (-0.040, 0.007), (-0.043, 0.007), (-0.043, 0.0)]
    v, f = lathe(em, c, axis_seg=32)
    objs.append(make_obj(name + '_Emitter', v, f, [M['Lamp_High' if kind == 'high' else 'Lamp_Low']], col=H, sharp_deg=40))
    return objs


# ---- DRL light guide: one continuous blade along the inside of the lamp's edge, from the
# middle of the bottom, round the outer end and back along the top: a bracket open inwards
def drl():
    bp = border_params()
    # border from (s=0.44, bottom) going outwards, up the outer end, back along the top to s=0.12
    start = min(range(len(bp)), key=lambda q: abs(bp[q][0] - 0.44) + abs(bp[q][1]))
    end = min(range(len(bp)), key=lambda q: abs(bp[q][0] - 0.12) + abs(bp[q][1] - 1.0))
    route = []
    q = start
    while True:
        route.append(outline(*bp[q]))
        if q == end: break
        q = (q + 1) % len(bp)
    # resample evenly (the outer end has few border points)
    P = [Vector((0, y, z)) for (y, z) in route]
    L = [0.0]
    for p0, p1 in zip(P[:-1], P[1:]): L.append(L[-1] + (p1 - p0).length)
    n = 180
    R = []
    i = 0
    for k in range(n + 1):
        d = L[-1] * k / n
        while i < len(L) - 2 and L[i + 1] < d: i += 1
        f = (d - L[i]) / max(L[i + 1] - L[i], 1e-12)
        R.append(P[i].lerp(P[i + 1], min(1.0, f)))
    # light smoothing of the corners (the guide is bent from one piece)
    for _ in range(6):
        R = [R[0]] + [(R[i - 1] + 2 * R[i] + R[i + 1]) / 4 for i in range(1, len(R) - 1)] + [R[-1]]
    # inset 11 mm inwards: the border runs counter-clockwise seen from the front, so inwards is
    # the tangent turned +90 degrees in the (y, z) plane
    pts = []
    for i in range(len(R)):
        t = (R[min(i + 1, len(R) - 1)] - R[max(i - 1, 0)]).normalized()
        nrm = Vector((0, -t.z, t.y))
        p = R[i] + nrm * 0.011
        pts.append(Vector((face_x(p.y, p.z) - 0.012, p.y, p.z)))
    sec = rounded_rect(0.0055, 0.0040, 0.0016, seg=3)
    v, f = sweep(pts, sec, up=Vector((1, 0, 0)))
    return make_obj('Lamp_DRL_L', v, f, [M['Lamp_DRL']], col=H, sharp_deg=50), pts


# ---- sequential turn signal: 11 LED chips on a black carrier, between the DRL legs
def turn():
    objs = []
    chips_v, chips_f = [], []
    car_v, car_f = [], []
    zc = -0.004
    for k in range(11):
        s = 0.66 + 0.022 * k
        y, _ = outline(s, 0.5)
        x = face_x(y, zc) - 0.016
        c = Vector((x, y, zc))
        # chips sit square to the lamp's face (which sweeps back here), not to the car's axis
        e = 1e-4
        nrm = Vector((1, -(face_x(y + e, zc) - face_x(y - e, zc)) / (2 * e), -(face_x(y, zc + e) - face_x(y, zc - e)) / (2 * e))).normalized()
        sec = rounded_rect(0.0045, 0.010, 0.0012, seg=2)
        v, f = sweep([c - nrm * 0.0015, c], [(b, a) for a, b in sec], up=Vector((0, 0, 1)))
        base = len(chips_v)
        chips_v += v; chips_f += [tuple(i + base for i in ff) for ff in f]
    objs.append(make_obj('Lamp_Turn_Front_L', chips_v, chips_f, [M['Lamp_Turn_Front']], col=H, sharp_deg=40))
    # carrier strip behind the chips
    y0, _ = outline(0.645, 0.5); y1, _ = outline(0.88, 0.5)
    pts = [Vector((face_x(y0 + (y1 - y0) * k / 20, zc) - 0.0195, y0 + (y1 - y0) * k / 20, zc)) for k in range(21)]
    v, f = sweep(pts, rounded_rect(0.018, 0.002, 0.0008, seg=2), up=Vector((1, 0, 0)))
    objs.append(make_obj('Headlamp_TurnCarrier_L', v, f, [M['Lamp_Black']], col=H, sharp_deg=40))
    return objs


# ---- matrix high-beam bank: four small chrome cups with an emitter each
def matrix():
    vr, fr, ve, fe = [], [], [], []
    for k in range(4):
        y, z = -0.020 + 0.0215 * k, 0.008
        c = Vector((face_x(y, z) - 0.024, y, z))
        prof = [(-0.009, 0.0)] + [(-0.009 + 0.0085 * (f / 8) ** 0.6, 0.0075 * (f / 8) ** 0.5) for f in range(1, 9)]
        prof += [(x - 0.0008, r + 0.0008) for (x, r) in reversed(prof[1:])] + [(-0.0099, 0.0)]
        v, f = lathe(prof, c, axis_seg=40)
        b = len(vr); vr += v; fr += [tuple(i + b for i in ff) for ff in f]
        v, f = lathe([(-0.0060, 0.0), (-0.0060, 0.0018), (-0.0066, 0.0018), (-0.0066, 0.0)], c, axis_seg=24)
        b = len(ve); ve += v; fe += [tuple(i + b for i in ff) for ff in f]
    return [make_obj('Headlamp_Matrix_L', vr, fr, [M['Lamp_Reflector']], col=H, sharp_deg=50),
            make_obj('Lamp_High_Matrix_L', ve, fe, [M['Lamp_High']], col=H, sharp_deg=40)]


lens_ob = lens()
matrix_obs = matrix()
housing_ob = housing()
proj = projector('Headlamp_Proj1_L', -0.180, -0.006, 'low') + projector('Headlamp_Proj2_L', -0.075, -0.004, 'high')
drl_ob, drl_path = drl()
turn_obs = turn()

# ================================================================== GRILLE
G = coll('Grille')
GW_T, GW_B, GZ_T, GZ_B, GR = 0.40, 0.46, 0.105, -0.105, 0.036   # half widths top/bottom, z, corner r


def gx(y):
    return -0.080 * (y / 0.46) ** 2          # plan curvature of the nose


def fillet_polygon(corners, r, n_arc=10, step=0.01):
    """closed loop through a convex polygon (counter-clockwise) with every corner rounded by r;
    straight parts sampled about every `step` metres"""
    n = len(corners)
    C = [Vector((0, y, z)) for (y, z) in corners]
    arcs = []
    for i in range(n):
        p, a, b = C[i], C[i - 1], C[(i + 1) % n]
        u, w = (a - p).normalized(), (b - p).normalized()
        ang = math.acos(max(-1, min(1, u.dot(w))))
        d = r / math.tan(ang / 2)
        t0, t1 = p + u * d, p + w * d
        bis = (u + w).normalized()
        c = p + bis * (r / math.sin(ang / 2))
        a0 = math.atan2(t0.z - c.z, t0.y - c.y); a1 = math.atan2(t1.z - c.z, t1.y - c.y)
        while a1 < a0: a1 += 2 * math.pi
        if a1 - a0 > math.pi: a1 -= 2 * math.pi
        arcs.append([(c.y + r * math.cos(a0 + (a1 - a0) * k / n_arc), c.z + r * math.sin(a0 + (a1 - a0) * k / n_arc)) for k in range(n_arc + 1)])
    pts = []
    for i in range(n):
        pts += arcs[i][:-1]
        e0, e1 = Vector((0, *arcs[i][-1])), Vector((0, *arcs[(i + 1) % n][0]))
        m = max(1, round((e1 - e0).length / step))
        pts += [(e0.y + (e1.y - e0.y) * k / m, e0.z + (e1.z - e0.z) * k / m) for k in range(m)]
    return pts


def grille_outline(inset=0.0):
    """closed loop (y, z) of the frame centre line, counter-clockwise seen from the front"""
    yt, yb, zt, zb = GW_T - inset, GW_B - inset, GZ_T - inset, GZ_B + inset
    return fillet_polygon([(-yb, zb), (yb, zb), (yt, zt), (-yt, zt)], GR - inset)


def inner_half_width(z, inset):
    """half width of the frame's inner edge at height z (straight part of the sides)"""
    f = (z - GZ_B) / (GZ_T - GZ_B)
    return (GW_B + (GW_T - GW_B) * f) - inset


# ---- frame: a closed tube, rounded section 13 mm (face) x 24 mm (depth)
fr_pts = [Vector((gx(y), y, z)) for (y, z) in grille_outline()]
v, f = sweep(fr_pts, rounded_rect(0.013, 0.024, 0.0045, seg=4), closed=True, up=Vector((1, 0, 0)))
frame_ob = make_obj('Grille_Frame', v, f, [M['Grille_Frame']], col=G, sharp_deg=45)

# ---- blades: 7 horizontal blades with a forward chevron at the centre, 20 degrees nose-up
blades_v, blades_f = [], []
FRAME_IN = 0.0065 + 0.0025          # frame half face width + clearance
levels = [-0.0615, -0.041, -0.0205, 0.0, 0.0205, 0.041, 0.0615]
for zl in levels:
    w = inner_half_width(zl, FRAME_IN) - 0.002
    pts = []
    for k in range(81):
        y = -w + 2 * w * k / 80
        chev = 0.007 * max(0.0, 1 - abs(y) / w) ** 1.3
        pts.append(Vector((gx(y) + chev, y, zl)))
    v, f = sweep(pts, rounded_rect(0.005, 0.024, 0.002, seg=3, tilt=math.radians(20)), up=Vector((1, 0, 0)))
    base = len(blades_v)
    blades_v += v; blades_f += [tuple(i + base for i in ff) for ff in f]
blades_ob = make_obj('Grille_Blades', blades_v, blades_f, [M['Grille_Blade']], col=G, sharp_deg=45)

# ---- backer: dark plate 45 mm behind the frame's plane, follows the plan curvature
bk = grille_outline(inset=0.004)
nb = len(bk)
v = []
RINGS = 8
cy = sum(p[0] for p in bk) / nb; cz = sum(p[1] for p in bk) / nb
for r in range(RINGS + 1):
    f_ = 1 - r / RINGS
    for (y, z) in bk:
        yy, zz = cy + (y - cy) * f_, cz + (z - cz) * f_
        v.append(Vector((gx(yy) - 0.045, yy, zz)))
faces = []
for r in range(RINGS):
    for q in range(nb):
        q1 = (q + 1) % nb
        faces.append((r * nb + q, r * nb + q1, (r + 1) * nb + q1, (r + 1) * nb + q))
# the innermost ring collapses to a line segment; weld it by merging at distance below
backer_ob = make_obj('Grille_Backer', v, faces, [M['Grille_Backer']], col=G, sharp_deg=60)
bm = bmesh.new(); bm.from_mesh(backer_ob.data)
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
bm.to_mesh(backer_ob.data); bm.free()
solidify_away(backer_ob, 0.003, Vector((-1, 0, 0)))

# ---- emblem: the Valtorre mark (three bars of its V, from the brand's SVG), chrome edge on enamel
SVG = [[(100, 120), (176, 120), (300, 384), (300, 500)], [(300, 500), (372, 363.2), (362, 252), (300, 384)],
       [(400, 310), (500, 120), (424, 120), (379.4, 215)]]
em_v, em_f = [], []
SCALE = 0.052 / 400                    # 400 svg units -> 52 mm wide
EX = gx(0) + 0.029                     # plate back 3 mm in front of the blade chevron
for poly in SVG:
    pts2 = [((x - 300) * SCALE, (310 - y) * SCALE) for (x, y) in poly]   # seen from the front the car's left (+Y) is on the right
    # extrude each bar as a bevelled prism: back ring, front ring (inset 0.6 mm), front cap
    cy2 = sum(p[1] for p in pts2) / 4; cz2 = sum(p[0] for p in pts2) / 4
    base = len(em_v)
    for (dx, ins) in ((-0.003, 0.0004), (0.0, 0.0004), (0.0008, 0.0010)):   # 0.8 mm groove between bars
        for (a, b) in pts2:
            # inset towards the bar's centre
            ya, zb_ = a, b
            dy, dz = cz2 - ya, cy2 - zb_
            l = math.hypot(dy, dz) or 1
            em_v.append(Vector((EX + dx, ya + dy / l * ins, zb_ + dz / l * ins)))
    for ring in range(2):
        for k in range(4):
            k1 = (k + 1) % 4
            em_f.append((base + ring * 4 + k, base + ring * 4 + k1, base + (ring + 1) * 4 + k1, base + (ring + 1) * 4 + k))
    em_f.append(tuple(base + 8 + k for k in range(4)))
    em_f.append(tuple(base + k for k in reversed(range(4))))
emblem_ob = make_obj('Grille_Emblem', em_v, em_f, [M['Emblem']], col=G, sharp_deg=30)
# enamel shield behind the mark
sh_pts = []
for k in range(48):
    a = 2 * math.pi * k / 48
    sh_pts.append((0.050 * math.cos(a), 0.040 * math.sin(a)))
ring = [Vector((EX - 0.0032, y, z)) for (y, z) in sh_pts]
v, f = sweep(ring, rounded_rect(0.003, 0.0025, 0.0009, seg=2), closed=True, up=Vector((1, 0, 0)))
emb_ring = make_obj('Grille_EmblemRing', v, f, [M['Emblem']], col=G, sharp_deg=40)
plate_v = [Vector((EX - 0.0055, 0, 0))]
plate_f = []
for r in range(1, 7):
    for (y, z) in sh_pts:
        plate_v.append(Vector((EX - 0.0055, y * r / 6 * 0.97, z * r / 6 * 0.97)))
for k in range(48):
    plate_f.append((0, 1 + k, 1 + (k + 1) % 48))
for r in range(5):
    for k in range(48):
        k1 = (k + 1) % 48
        plate_f.append((1 + r * 48 + k, 1 + (r + 1) * 48 + k, 1 + (r + 1) * 48 + k1, 1 + r * 48 + k1))
emb_plate = make_obj('Grille_EmblemPlate', plate_v, plate_f, [M['Emblem_Enamel']], col=G, sharp_deg=60)
solidify_away(emb_plate, 0.0015, Vector((-1, 0, 0)))


# ================================================================== BAYS (the body side)
# What the body needs so the modules sit IN it, not on it: the body surface is cut along a cut line
# a few millimetres outside the module's visible edge, the cut edge turns inwards (lip), and a pocket
# (lamp tub / grille duct) wraps the module's back with a few millimetres of air. These are body
# parts: bay_headlamp_L.glb and bay_grille.glb, plus every cut line in bays.json.
# Mock body panels around each bay are built for the renders only.
import json
BAYS = coll('Bays')
MOCK = coll('Mock_Body')
M['Body_Paint'] = principled('Body_Paint', (0.010, 0.032, 0.029), metallic=0.55, rough=0.30, coat=1.0)   # Valtorre green
M['Bay_Liner'] = principled('Bay_Liner', (0.018, 0.018, 0.020), rough=0.75)

GAP_LAMP = 0.0034      # visible gap from the lens rim to the body's cut edge
GAP_GRILLE = 0.0035    # from the grille frame's side to the cut edge


def offset_loop(pts, d):
    """offset a closed counter-clockwise (y, z) loop outwards by d"""
    n = len(pts); out = []
    for i in range(n):
        a, b = pts[i - 1], pts[(i + 1) % n]
        ty, tz = b[0] - a[0], b[1] - a[1]
        l = math.hypot(ty, tz) or 1.0
        out.append((pts[i][0] + tz / l * d, pts[i][1] - ty / l * d))
    return out


def ring_mesh(rings, cap_from=None, mats_per_band=None):
    """quad bands between equal-length closed rings (lists of Vector); returns verts, faces, mat ids"""
    L = len(rings[0]); verts = [v for r in rings for v in r]; faces = []; mid = []
    for k in range(len(rings) - 1):
        for q in range(L):
            q1 = (q + 1) % L
            faces.append((k * L + q, k * L + q1, (k + 1) * L + q1, (k + 1) * L + q))
            mid.append(mats_per_band[k] if mats_per_band else 0)
    return verts, faces, mid


def orient_into(ob, inside_dir):
    """make the faces of an open pocket face its cavity (single-sided rendering in the game)"""
    me = ob.data
    n = sum((p.normal * p.area for p in me.polygons if p.material_index == 1), Vector())
    if n.dot(inside_dir) < 0:
        bm = bmesh.new(); bm.from_mesh(me)
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
        bm.to_mesh(me); bm.free()
        me.set_sharp_from_angle(angle=math.radians(40))


def cap_rings(last, xfun, n=8):
    """rings shrinking from `last` to its centre, x from xfun(y, z)"""
    cy = sum(v.y for v in last) / len(last); cz = sum(v.z for v in last) / len(last)
    rings = []
    for r in range(1, n + 1):
        f = 1 - r / n
        f = max(f, 0.02)    # innermost ring stays a tiny loop (no degenerate faces)
        rings.append([Vector((xfun(cy + (v.y - cy) * f, cz + (v.z - cz) * f), cy + (v.y - cy) * f, cz + (v.z - cz) * f)) for v in last])
    return rings


# ---- headlamp bay
bp = border_params()
lens_edge = [outline(s, t) for (s, t) in bp]
cut = offset_loop(lens_edge, GAP_LAMP + 0.0006)
cut_lamp = [Vector((face_x(y, z), y, z)) for (y, z) in cut]
rings = [cut_lamp]
for k in range(HK + 1):
    f = k / HK
    inner = [housing_ring(s, t, k) for (s, t) in bp]
    off = offset_loop([(v.y, v.z) for v in inner], 0.002 + 0.0045 + 0.002 * f)   # housing wall + air
    rings.append([Vector((v.x, y, z)) for v, (y, z) in zip(inner, off)])
back_x = lambda y, z: -0.150 - 0.055 * max((y - Y0) / (Y1 - Y0), 0) ** 2 - 0.008
rings.append([Vector((back_x(v.y, v.z), v.y, v.z)) for v in rings[-1]])
rings += cap_rings(rings[-1], back_x)
v, f, mid = ring_mesh(rings, mats_per_band=[0] + [1] * (len(rings) - 2))
# close the tiny innermost loop with a fan to its centre
c0 = len(v); last = rings[-1]; v.append(sum(last, Vector()) / len(last)); n0 = (len(rings) - 1) * len(last)
for q in range(len(last)):
    f.append((n0 + q, n0 + (q + 1) % len(last), c0)); mid.append(1)
bay_lamp = make_obj('Bay_Headlamp_L', v, f, [M['Body_Paint'], M['Bay_Liner']], mid, col=BAYS, sharp_deg=40)
orient_into(bay_lamp, Vector((1, 0, 0)))
bay_lamp['for_module'] = 'Headlamp_L'

# mock body around the lamp: rings from the cut line outwards, on the same surface
mock = [cut_lamp]
for d in (0.006, 0.015, 0.03, 0.05, 0.075, 0.10):
    o = offset_loop(cut, d)
    mock.append([Vector((face_x(y, z), y, z)) for (y, z) in o])
v, f, mid = ring_mesh(mock)
make_obj('Mock_Body_Headlamp', v, f, [M['Body_Paint']], col=MOCK, sharp_deg=60)

# ---- grille bay
gcl = grille_outline()
gcut = offset_loop(gcl, 0.0065 + GAP_GRILLE)
cut_grille = [Vector((gx(y), y, z)) for (y, z) in gcut]
rings = [cut_grille] + [[Vector((gx(y) - d, y, z)) for (y, z) in gcut] for d in (0.006, 0.014, 0.024, 0.036, 0.048, 0.056)]
gback = lambda y, z: gx(y) - 0.056
rings += cap_rings(rings[-1], gback)
v, f, mid = ring_mesh(rings, mats_per_band=[0] + [1] * (len(rings) - 2))
c0 = len(v); last = rings[-1]; v.append(sum(last, Vector()) / len(last)); n0 = (len(rings) - 1) * len(last)
for q in range(len(last)):
    f.append((n0 + q, n0 + (q + 1) % len(last), c0)); mid.append(1)
bay_grille = make_obj('Bay_Grille', v, f, [M['Body_Paint'], M['Bay_Liner']], mid, col=BAYS, sharp_deg=40)
orient_into(bay_grille, Vector((1, 0, 0)))
bay_grille['for_module'] = 'Grille'
mock = [cut_grille]
for d in (0.006, 0.015, 0.03, 0.05, 0.075, 0.10):
    o = offset_loop(gcut, d)
    mock.append([Vector((gx(y), y, z)) for (y, z) in o])
v, f, mid = ring_mesh(mock)
make_obj('Mock_Body_Grille', v, f, [M['Body_Paint']], col=MOCK, sharp_deg=60)


def cut_info(pts, gap, depth, note):
    return {'points_blender': [[round(c, 6) for c in p] for p in pts],
            'points_gltf': [[round(p.x, 6), round(p.z, 6), round(-p.y, 6)] for p in pts],
            'count': len(pts), 'gap_to_module_m': gap, 'pocket_depth_m': depth,
            'lip_m': 'first band of the pocket mesh (body colour), the rest is the dark liner', 'note': note}


BAYS_JSON = {
    'frame': 'module frame: origin = centre of the bay opening on the body surface; Blender +X forward, +Z up, +Y car left. '
             'glTF: +Y up, +Z car left, -X forward. Loops run counter-clockwise seen from the front.',
    'BAY_HEADLAMP': cut_info(cut_lamp, GAP_LAMP, round(-min(v.co.x for v in bay_lamp.data.vertices), 4),
                             'Left lamp. Right lamp: mirror Y (and reverse the loop). Cut the body along points; the edge '
                             'turns in along bay_headlamp_L.glb (first band body colour, rest dark liner).'),
    'BAY_GRILLE': cut_info(cut_grille, GAP_GRILLE, round(-min(v.co.x for v in bay_grille.data.vertices), 4),
                           'Symmetric. The grille frame stands 12 mm proud of the body surface, half its depth inside.'),
}

# ------------------------------------------------------------------ module roots, export
for c, root_name in ((H, 'MOD_Headlamp_L'), (G, 'MOD_Grille')):
    root = bpy.data.objects.new(root_name, None)
    root.empty_display_type = 'ARROWS'; root.empty_display_size = 0.05
    c.objects.link(root)
    for o in c.objects:
        if o is not root:
            o.parent = root
    root['module'] = 'headlamp' if 'Head' in root_name else 'grille'
    root['bay'] = 'BAY_HEADLAMP' if 'Head' in root_name else 'BAY_GRILLE'
    root['mirror_for_right'] = 'Head' in root_name

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'valtorre_moduller.blend'))


def export(colname, fn):
    bpy.ops.object.select_all(action='DESELECT')
    for o in bpy.data.collections[colname].objects:
        o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, fn), use_selection=True, export_apply=True,
                              export_yup=True, export_extras=True, export_format='GLB')


export('Headlamp_L', 'headlamp_L.glb')
export('Grille', 'grille.glb')
for nm, fn in (('Bay_Headlamp_L', 'bay_headlamp_L.glb'), ('Bay_Grille', 'bay_grille.glb')):
    bpy.ops.object.select_all(action='DESELECT'); bpy.data.objects[nm].select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, fn), use_selection=True, export_apply=True,
                              export_yup=True, export_extras=True, export_format='GLB')
json.dump(BAYS_JSON, open(os.path.join(OUT, 'bays.json'), 'w'), indent=1)
print('built', OUT)
