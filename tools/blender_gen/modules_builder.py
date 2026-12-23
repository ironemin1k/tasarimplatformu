# tools/blender_gen/modules_builder.py
# Builds 12 distinct 3D Rim designs and 44 conformal 3D modular parts across all 8 ModSlots:
#   MS_HEADLAMP (7), MS_GRILLE (7), MS_BUMPER_F (5), MS_BUMPER_R (5),
#   MS_TAILLAMP (6), MS_HOOD (5), MS_SPOILER (5), MS_MIRROR (4).
#
# All conformal modules are authored in normalized bay coordinates (u, v, w):
#   x_out = u in [-1, 1]
#   y_out = v in [-1, 1]
#   z_out = w >= +0.0024 m (metres along outward normal N(u, v) above the BayPatch surface!)
# Because w >= 2.4 mm everywhere, modules NEVER clip into or z-fight with the host body!

import bpy
import bmesh
import math
import os
import json
from mathutils import Vector
from materials import create_library_materials


def clamp(v, a, b):
    return a if v < a else (b if v > b else v)


def v_bl(x_u, y_v, z_w):
    """Maps (u, v, w) -> Blender (X=z_w, Y=x_u, Z=y_v) so kitbuild.cpp toOut() yields (u, v, w)."""
    return Vector((float(z_w), float(x_u), float(y_v)))


def ensure_mat(obj, mat):
    for i, s in enumerate(obj.material_slots):
        if s.material == mat:
            return i
    obj.data.materials.append(mat)
    return len(obj.material_slots) - 1


def add_loft(bm, sections, mat_idx, closed_ring=True, cap_start=False, cap_end=False, flip=False):
    """Lofts a list of cross-section rings [[(x,y,z), ...], ...] into clean quad strips."""
    ns = len(sections)
    np = len(sections[0])
    vrings = [[bm.verts.new(v_bl(*p)) for p in sec] for sec in sections]
    for i in range(ns - 1):
        lim = np if closed_ring else np - 1
        for j in range(lim):
            jn = (j + 1) % np
            quad = (vrings[i][j], vrings[i][jn], vrings[i + 1][jn], vrings[i + 1][j]) if flip else (
                    vrings[i][j], vrings[i + 1][j], vrings[i + 1][jn], vrings[i][jn])
            try:
                f = bm.faces.new(quad)
                f.material_index = mat_idx
                f.smooth = True
            except ValueError:
                pass
    if cap_start and len(vrings[0]) >= 3:
        try:
            f = bm.faces.new(vrings[0] if flip else list(reversed(vrings[0])))
            f.material_index = mat_idx
        except ValueError:
            pass
    if cap_end and len(vrings[-1]) >= 3:
        try:
            f = bm.faces.new(list(reversed(vrings[-1])) if flip else vrings[-1])
            f.material_index = mat_idx
        except ValueError:
            pass
    return vrings


def rounded_rect_ring(cu, cv, hu, hv, w, corner=0.22, n_side=5, slant=0.0, pinch_top=0.0):
    """Generates a CCW closed ring of (u, v, w) points around a rounded/chamfered super-ellipse frame."""
    pts = []
    N = n_side * 4
    p_exp = max(2.0, 2.0 / max(0.08, corner))
    for i in range(N):
        ang = 2.0 * math.pi * i / N
        ca, sa = math.cos(ang), math.sin(ang)
        denom = (abs(ca) ** p_exp + abs(sa) ** p_exp) ** (1.0 / p_exp)
        ru = ca / max(1e-6, denom)
        rv = sa / max(1e-6, denom)
        hu_eff = hu * (1.0 - pinch_top * max(0.0, rv))
        u = cu + hu_eff * ru + slant * rv
        v = cv + hv * rv
        pts.append((u, v, w))
    return pts


def circle_ring(cu, cv, ru, rv, w, n=24):
    return [(cu + ru * math.cos(2.0 * math.pi * i / n),
             cv + rv * math.sin(2.0 * math.pi * i / n), w) for i in range(n)]


def add_bar_3d(bm, u0, v0, u1, v1, thick_v, w_back, w_front, mat_idx, n_seg=0, arch_w=0.0):
    """Bar / lightguide / slat from (u0,v0) to (u1,v1): rounded front, and both ends run out in a round tip that
    settles onto the skin. Enough sections to follow the curve of the nose without a kink in the reflection."""
    dx, dy = u1 - u0, v1 - v0
    L = math.hypot(dx, dy) + 1e-8
    nx, ny = -dy / L, dx / L
    ht = 0.5 * thick_v
    tip = min(0.12, 0.22 * L) / L                          # length of the round end, as a share of the bar
    n = max(6, n_seg, int(math.ceil(L / 0.075)))
    ts = [tip * (1.0 - math.cos(0.5 * math.pi * k / 4)) for k in range(4)]
    ts = ts + [tip + (1.0 - 2.0 * tip) * k / n for k in range(n + 1)] + [1.0 - t for t in reversed(ts)]
    prof = [(-1.0, 0.0), (1.0, 0.0), (0.985, 0.42), (0.88, 0.74), (0.66, 0.93), (0.34, 0.99), (0.0, 1.0),
            (-0.34, 0.99), (-0.66, 0.93), (-0.88, 0.74), (-0.985, 0.42)]
    secs = []
    for t in ts:
        e = min(1.0, min(t, 1.0 - t) / tip)
        k = max(0.30, math.sqrt(max(0.0, 1.0 - (1.0 - e) ** 2)))
        cu, cv = u0 + dx * t, v0 + dy * t
        wf = w_back + (w_front + arch_w * math.sin(math.pi * t) - w_back) * k
        secs.append([(cu + nx * ht * k * a, cv + ny * ht * k * a, w_back + (wf - w_back) * b) for a, b in prof])
    add_loft(bm, secs, mat_idx, closed_ring=True, cap_start=True, cap_end=True)


def add_projector_pod(bm, cu, cv, ru, rv, w_base, depth, m_bezel, m_lens):
    """Adds a 3D chrome/dark projector bezel + glowing convex projector lens."""
    r1 = circle_ring(cu, cv, ru * 1.18, rv * 1.18, w_base, n=20)
    r2 = circle_ring(cu, cv, ru * 1.06, rv * 1.06, w_base + depth * 0.85, n=20)
    r3 = circle_ring(cu, cv, ru * 0.88, rv * 0.88, w_base + depth * 0.55, n=20)
    add_loft(bm, [r1, r2, r3], m_bezel, closed_ring=True)
    # Convex glowing projector optical lens
    l1 = circle_ring(cu, cv, ru * 0.88, rv * 0.88, w_base + depth * 0.55, n=20)
    l2 = circle_ring(cu, cv, ru * 0.52, rv * 0.52, w_base + depth * 0.96, n=20)
    l3 = circle_ring(cu, cv, ru * 0.12, rv * 0.12, w_base + depth * 1.08, n=20)
    add_loft(bm, [l1, l2, l3], m_lens, closed_ring=True, cap_end=True)


def add_curved_cover_lens(bm, cu, cv, hu, hv, w_rim, w_peak, mat_idx, corner=0.25, slant=0.0, pinch_top=0.0):
    """Adds a curved, glossy transparent outer lamp glass cover sealing the housing."""
    r0 = rounded_rect_ring(cu, cv, hu, hv, w_rim, corner=corner, n_side=6, slant=slant, pinch_top=pinch_top)
    r1 = rounded_rect_ring(cu, cv, hu * 0.82, hv * 0.80, w_rim + (w_peak - w_rim) * 0.68, corner=corner, n_side=6, slant=slant*0.8, pinch_top=pinch_top)
    r2 = rounded_rect_ring(cu, cv, hu * 0.35, hv * 0.32, w_peak, corner=0.45, n_side=6, slant=slant*0.35, pinch_top=pinch_top)
    add_loft(bm, [r0, r1, r2], mat_idx, closed_ring=True, cap_end=True)


# =============================================================================
# 12 DISTINCT 3D ALLOY / FORGED / MUSCLE / OFF-ROAD RIM DESIGNS
# =============================================================================
RIM_DESIGNS = [
    ("Sferza GT5",      5, "split",   0.018),
    ("Gemma Sport",     5, "star",    0.010),
    ("Ondina Aero",     6, "turbine", 0.008),
    ("Lucerna Multi",  10, "thin",    0.012),
    ("Solenne Luxury", 15, "luxury",  0.008),
    ("Sovrana Dish",   12, "dish",    0.020),
    ("Rocca Twin6",     6, "split",   0.016),
    ("Corteo Beadlock", 6, "offroad", 0.028),
    ("Ruvera Torq",     5, "muscle",  0.032),
    ("Forged Y-Spoke",  5, "yspoke",  0.020),
    ("Motorsport Mesh", 8, "yspoke",  0.022),
    ("Rally Monoblock",12, "rally",   0.006),
]


def _lathe(bm, prof, n, close_end=False):
    """Turns prof = [(x, radius, material), ...] around the hub axis; the material of a band is the one of its end point."""
    rings = []
    for ia in range(n):
        a = 2.0 * math.pi * ia / n
        ca, sa = math.cos(a), math.sin(a)
        rings.append([bm.verts.new(Vector((r * ca, x, r * sa))) for (x, r, _) in prof])
    out = []
    for ia in range(n):
        ib = (ia + 1) % n
        for j in range(len(prof) - 1):
            f = bm.faces.new((rings[ia][j], rings[ib][j], rings[ib][j + 1], rings[ia][j + 1]))
            f.material_index = prof[j + 1][2]
            f.smooth = True
            out.append(f)
    if close_end:
        c = bm.verts.new(Vector((0.0, prof[-1][0], 0.0)))
        for ia in range(n):
            f = bm.faces.new((rings[ia][-1], rings[(ia + 1) % n][-1], c))
            f.material_index = prof[-1][2]
            f.smooth = True
            out.append(f)
    return out


def _face_towards(faces, want):
    """Flips faces whose normal disagrees with want(centre)."""
    for f in faces:
        f.normal_update()
        if f.normal.dot(want(f.calc_center_median())) < 0:
            f.normal_flip()


def populate_rim_bmesh(bm, radius, width, x_outer_min, design_idx, m_rim, m_barrel, m_chrome=None, m_cap=None):
    """Populates bm with a detailed 3D wheel rim in left-wheel hub space (+X outward, radius in YZ)."""
    _, n_spokes, style, dish = RIM_DESIGNS[design_idx % len(RIM_DESIGNS)]
    m_chrome = m_rim if m_chrome is None else m_chrome
    m_cap = m_barrel if m_cap is None else m_cap
    hw = 0.5 * width
    x_out = max(hw, x_outer_min + 0.010)
    x_in = -hw
    R = radius
    away = Vector((0, 1, 0))
    axis_in = lambda c: Vector((-c.x, 0, -c.z)).normalized() + 0.35 * away

    # 1. Barrel with drop centre, stepped lip and rounded outer edge
    barrel = _lathe(bm, [
        (x_in,           R * 0.965, m_barrel), (x_in + 0.002,   R * 0.925, m_barrel), (x_in + 0.010,   R * 0.905, m_barrel),
        (x_in + 0.060,   R * 0.880, m_barrel), (x_out - 0.052,  R * 0.880, m_barrel), (x_out - 0.034,  R * 0.900, m_barrel),
        (x_out - 0.030,  R * 0.908, m_rim),    (x_out - 0.0285, R * 0.918, m_rim),    (x_out - 0.0265, R * 0.930, m_rim),
        (x_out - 0.012,  R * 0.942, m_rim),    (x_out - 0.002,  R * 0.952, m_rim),    (x_out + 0.0025, R * 0.960, m_rim),
        (x_out + 0.004,  R * 0.970, m_rim),    (x_out + 0.0032, R * 0.984, m_rim),    (x_out,          R * 0.996, m_rim),
        (x_out - 0.004,  R * 1.000, m_rim)], 80)
    _face_towards(barrel, axis_in)

    # 2. Hub: rounded shoulder, bolt trough, centre cap
    r_hub = R * 0.285
    xh = x_out - dish
    hub = _lathe(bm, [
        (xh - 0.046, r_hub * 0.90, m_barrel), (xh - 0.008, r_hub * 0.98, m_rim), (xh - 0.003, r_hub * 0.965, m_rim),
        (xh - 0.0006, r_hub * 0.94, m_rim), (xh, r_hub * 0.90, m_rim), (xh - 0.0008, r_hub * 0.875, m_rim),
        (xh - 0.0105, r_hub * 0.845, m_rim), (xh - 0.0125, r_hub * 0.82, m_rim), (xh - 0.0125, r_hub * 0.50, m_rim),
        (xh - 0.011, r_hub * 0.475, m_rim), (xh - 0.002, r_hub * 0.455, m_rim), (xh - 0.0004, r_hub * 0.435, m_rim),
        (xh - 0.0004, r_hub * 0.405, m_rim), (xh - 0.0016, r_hub * 0.395, m_barrel), (xh - 0.0016, r_hub * 0.385, m_barrel),
        (xh + 0.0002, r_hub * 0.375, m_cap), (xh + 0.0014, r_hub * 0.30, m_cap), (xh + 0.0024, r_hub * 0.15, m_cap),
        (xh + 0.0027, r_hub * 0.05, m_cap)], 48, close_end=True)
    _face_towards(hub, lambda c: away + 0.6 * Vector((c.x, 0, c.z)).normalized() if math.hypot(c.x, c.z) > r_hub * 0.93 else away)

    # Five wheel bolts in the trough, clear of the walls
    n_bolt = 6 if style == "offroad" else 5
    for b in range(n_bolt):
        ab = 2.0 * math.pi * (b + 0.5) / n_bolt
        cx, cz, x0, rb = 0.66 * r_hub * math.cos(ab), 0.66 * r_hub * math.sin(ab), xh - 0.0130, 0.0088
        rows = [(x0, rb * 1.22, 24), (x0 + 0.0022, rb * 1.22, 24), (x0 + 0.0030, rb * 1.12, 24), (x0 + 0.0032, rb, 6),
                (x0 + 0.0098, rb, 6), (x0 + 0.0112, rb * 0.86, 24), (x0 + 0.0116, rb * 0.5, 24)]
        rings = []
        for xr, rr, k in rows:
            ring = []
            for i in range(12):
                t = 2.0 * math.pi * i / 12
                h = rr * (math.cos(math.pi / 6) / math.cos((t % (math.pi / 3)) - math.pi / 6) if k == 6 else 1.0)
                ring.append(bm.verts.new(Vector((cx + h * math.cos(t), xr, cz + h * math.sin(t)))))
            rings.append(ring)
        fs = []
        for i in range(len(rings) - 1):
            for j in range(12):
                fs.append(bm.faces.new((rings[i][j], rings[i][(j + 1) % 12], rings[i + 1][(j + 1) % 12], rings[i + 1][j])))
        fs.append(bm.faces.new(rings[-1]))
        for f in fs:
            f.material_index = m_chrome
            f.smooth = True
        _face_towards(fs, lambda c, cx=cx, cz=cz: Vector((c.x - cx, 0, c.z - cz)) * 60.0 + away * 0.5)

    # 3. Spokes: rounded section, soft roots at hub and rim, optional groove along the face
    r_s0, r_s1 = r_hub * 0.90, R * 0.950

    def add_spoke(ang_of, w_base, w_tip, thick, groove=0.0, bow=0.009, root=0.010, tip=0.012, lean=0.0, sink=0.0):
        NS = 15
        secs = []
        for k in range(NS):
            t = 0.5 - 0.5 * math.cos(math.pi * k / (NS - 1))
            rr = r_s0 + (r_s1 - r_s0) * t
            hwid = w_base + (w_tip - w_base) * t + root * math.exp(-t / 0.085) + tip * math.exp(-(1 - t) / 0.075)
            xf = (xh - 0.0010 - sink * (1 - t)) + (x_out - 0.0150 - xh) * t ** 1.25 + bow * math.sin(math.pi * t)
            th = thick * (1.0 - 0.18 * math.sin(math.pi * t))
            g = groove * math.sin(math.pi * min(1.0, max(0.0, (t - 0.06) / 0.86))) ** 2
            ang = ang_of(t)
            # half section (width fraction, depth): flat face, small round, slanted flank, round back
            dip = [(u, g * math.cos(0.5 * math.pi * u / 0.80) ** 2) for u in ((0.0, 0.16, 0.32, 0.48, 0.64) if groove > 0 else (0.0, 0.45))]
            half = dip + [(0.80, 0.0), (0.92, 0.0004), (0.97, 0.0013), (1.0, 0.0034), (0.97, 0.55 * th), (0.80, 0.90 * th), (0.62, th)]
            pts = [(-u, d) for (u, d) in reversed(half[1:])] + half
            ring = []
            for u, d in pts:
                aa = ang + (u * hwid + lean * d) / rr
                ring.append(bm.verts.new(Vector((rr * math.cos(aa), xf - d, rr * math.sin(aa)))))
            secs.append(ring)
        n = len(secs[0])
        fs = []
        for k in range(NS - 1):
            for j in range(n):
                f = bm.faces.new((secs[k][j], secs[k + 1][j], secs[k + 1][(j + 1) % n], secs[k][(j + 1) % n]))
                f.material_index = m_barrel if j == n - 1 else m_rim
                f.smooth = True
                fs.append(f)
        mid = [sum((v.co for v in q), Vector()) / n for q in secs]
        _face_towards(fs, lambda c: c - min(mid, key=lambda m: (m - c).length_squared))

    for sp in range(n_spokes):
        base = 2.0 * math.pi * (sp + (0.5 if style in ("split", "yspoke") else 0.0)) / n_spokes
        if style == "split":
            for sg in (-1, 1):
                add_spoke(lambda t, sg=sg: base + sg * (0.150 - 0.012 * t), 0.0095, 0.0085, 0.026, bow=0.008, root=0.005)
        elif style == "yspoke":
            for sg in (-1, 1):
                add_spoke(lambda t, sg=sg: base + sg * (0.030 + 0.175 * t ** 1.35), 0.0100, 0.0080, 0.025, root=0.006, sink=0.0012 if sg > 0 else 0.0)
        elif style == "turbine":
            add_spoke(lambda t: base + 0.30 * t ** 1.2, 0.0200, 0.0160, 0.024, groove=0.0045, lean=0.35)
        elif style == "muscle":
            add_spoke(lambda t: base, 0.0270, 0.0210, 0.030, groove=0.0060, bow=0.004)
        elif style == "offroad":
            add_spoke(lambda t: base, 0.0300, 0.0270, 0.030, groove=0.0080, bow=0.002)
        elif style == "star":
            add_spoke(lambda t: base, 0.0190, 0.0260, 0.027, groove=0.0050)
        elif style == "dish":
            add_spoke(lambda t: base, 0.0115, 0.0125, 0.024, bow=0.002, root=0.005, tip=0.010)
        elif style == "rally":
            add_spoke(lambda t: base, 0.0110, 0.0190, 0.022, groove=0.0030, bow=0.004, root=0.004, tip=0.008)
        elif style == "luxury":
            add_spoke(lambda t: base, 0.0070, 0.0090, 0.023, root=0.004, tip=0.010)
        else:
            add_spoke(lambda t: base, 0.0100, 0.0095, 0.024, root=0.006)

    # Bead lock bolts of the off-road wheel
    if style == "offroad":
        for b in range(18):
            ab = 2.0 * math.pi * (b + 0.5) / 18
            rings = [[bm.verts.new(Vector((0.947 * R * math.cos(ab) + q * math.cos(2 * math.pi * i / 10), x_out - 0.012 + h, 0.947 * R * math.sin(ab) + q * math.sin(2 * math.pi * i / 10))))
                      for i in range(10)] for h, q in ((0.0, 0.0052), (0.0098, 0.0052), (0.0112, 0.0040))]
            fs = [bm.faces.new((rings[i][j], rings[i][(j + 1) % 10], rings[i + 1][(j + 1) % 10], rings[i + 1][j])) for i in range(2) for j in range(10)] + [bm.faces.new(rings[-1])]
            for f in fs:
                f.material_index = m_chrome
                f.smooth = True
            _face_towards(fs, lambda c, ab=ab: Vector((c.x - 0.947 * R * math.cos(ab), 0, c.z - 0.947 * R * math.sin(ab))) * 60.0 + away * 0.5)


# =============================================================================
# CONFORMAL MODULAR PART BUILDERS (8 SLOTS, 44 VARIATIONS)
# =============================================================================
def export_mod_glb(name, slot, flags, out_path, build_fn):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    col = bpy.context.scene.collection
    mats = create_library_materials()
    mesh = bpy.data.meshes.new(name + "_Mesh")
    obj = bpy.data.objects.new(name, mesh)
    col.objects.link(obj)
    bm = bmesh.new()
    subd = build_fn(obj, bm, mats)
    if len(bm.verts) > 0:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(mesh)
        for p in mesh.polygons:
            p.use_smooth = True
        if subd > 0:
            mod = obj.modifiers.new("Subd", 'SUBSURF')
            mod.levels = subd
            mod.render_levels = subd
        elif subd < 0:                       # exact mesh with its own bevel rows: flat faces stay flat
            mod = obj.modifiers.new("WN", 'WEIGHTED_NORMAL')
            mod.keep_sharp = False
            mod.weight = 60
    bm.free()
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    bpy.ops.export_scene.gltf(
        filepath=out_path,
        export_format='GLB',
        export_yup=True,
        export_apply=True,
        export_normals=True,
        export_materials='EXPORT',
    )
    return {"name": name, "slot": slot, "flags": flags, "file": os.path.basename(out_path)}


def build_housing_tray(bm, cu, cv, hu, hv, w0, w_rim, m_house, corner=0.22, slant=0.0, pinch_top=0.0):
    """Builds a sealed dark 3D lamp/grille recessed housing bucket sitting at w >= w0 (strictly >= 2.4mm)."""
    back_outer = rounded_rect_ring(cu, cv, hu, hv, w0, corner=corner, n_side=6, slant=slant, pinch_top=pinch_top)
    front_rim  = rounded_rect_ring(cu, cv, hu * 0.98, hv * 0.98, w_rim, corner=corner, n_side=6, slant=slant, pinch_top=pinch_top)
    inner_lip  = rounded_rect_ring(cu, cv, hu * 0.90, hv * 0.88, w_rim - 0.002, corner=corner, n_side=6, slant=slant*0.92, pinch_top=pinch_top)
    cavity_flr = rounded_rect_ring(cu, cv, hu * 0.86, hv * 0.84, w0 + 0.003, corner=corner, n_side=6, slant=slant*0.90, pinch_top=pinch_top)
    cavity_ctr = rounded_rect_ring(cu, cv, hu * 0.15, hv * 0.15, w0 + 0.003, corner=0.5, n_side=6)
    add_loft(bm, [back_outer, front_rim, inner_lip, cavity_flr, cavity_ctr], m_house, closed_ring=True, cap_end=True)


def generate_all_modules(out_dir):
    MODF_NONE, MODF_MIRRORED, MODF_FULL_WIDTH, MODF_ROOF_MOUNT, MODF_EMPTY = 0, 1, 2, 4, 8
    manifest = {"wheels": [], "mods": []}

    # --- 1. Export 12 Standalone Rims
    wheels_dir = os.path.join(out_dir, "wheels")
    os.makedirs(wheels_dir, exist_ok=True)
    for wi, (wname, _, _, _) in enumerate(RIM_DESIGNS):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        col = bpy.context.scene.collection
        mats = create_library_materials()
        mesh = bpy.data.meshes.new("Rim_Mesh")
        obj = bpy.data.objects.new("Mod_Rim", mesh)
        col.objects.link(obj)
        bm = bmesh.new()
        mr = ensure_mat(obj, mats["Rim_Main"])
        mb = ensure_mat(obj, mats["Rim_Barrel_Dark"])
        populate_rim_bmesh(bm, 0.260, 0.225, 0.085, wi, mr, mb, ensure_mat(obj, mats["Chrome"]), ensure_mat(obj, mats["Plastic_Black_Gloss"]))
        bm.to_mesh(mesh)
        bm.free()
        for p in mesh.polygons: p.use_smooth = True
        mod = obj.modifiers.new("WN", 'WEIGHTED_NORMAL')
        mod.keep_sharp = False; mod.weight = 60
        wfile = f"wheel_{wi:02d}.glb"
        bpy.ops.export_scene.gltf(filepath=os.path.join(wheels_dir, wfile), export_format='GLB',
                                  export_yup=True, export_apply=True, export_normals=True, export_materials='EXPORT')
        manifest["wheels"].append({"name": wname, "file": f"wheels/{wfile}"})

    mods_dir = os.path.join(out_dir, "mods")

    # Slots 0 (headlamps) and 1 (grilles) have no meshes here: core/vk_lamp.cpp and core/vk_grille.cpp build them
    # at run time and cut them into the nose.

    # =========================================================================
    # SLOT 2: MS_BUMPER_F (5 lower front bumper / splitter / blade modules)
    # =========================================================================
    bumpers_f = [
        ("Standart Hava Girişi", "bf_00_std.glb", "std"),
        ("GT Spor Karbon Splitter", "bf_01_gt.glb", "gt"),
        ("Lüks Krom Kanatlı", "bf_02_lux.glb", "lux"),
        ("Muscle Klasik Tampon Barı", "bf_03_muscle.glb", "muscle"),
        ("Off-Road Koruma & Vinç Barı", "bf_04_offroad.glb", "offroad"),
    ]
    for bname, bfile, style in bumpers_f:
        def make_bf(obj, bm, mats, st=style):
            mtrim = ensure_mat(obj, mats["BodyTrim_Cladding"])
            mback = ensure_mat(obj, mats["Grille_Backing"])
            mchr = ensure_mat(obj, mats["Chrome"])
            mcarb = ensure_mat(obj, mats["Carbon_Fibre"])
            mgloss = ensure_mat(obj, mats["Plastic_Black_Gloss"])
            w0 = 0.0028
            if st == "std":
                build_housing_tray(bm, 0.0, -0.05, 0.56, 0.55, w0, w0 + 0.016, mback, corner=0.22)
                for sgn in (-1.0, 1.0):
                    build_housing_tray(bm, sgn * 0.78, 0.05, 0.16, 0.58, w0, w0 + 0.016, mback, corner=0.20)
                add_bar_3d(bm, -0.92, -0.68, 0.92, -0.68, 0.16, w0, w0 + 0.022, mtrim, arch_w=0.006)
            elif st == "gt":
                build_housing_tray(bm, 0.0, 0.0, 0.54, 0.62, w0, w0 + 0.020, mback, corner=0.18)
                for sgn in (-1.0, 1.0):
                    build_housing_tray(bm, sgn * 0.76, 0.04, 0.18, 0.64, w0, w0 + 0.022, mback, corner=0.16)
                    add_bar_3d(bm, sgn * 0.58, -0.58, sgn * 0.56, 0.56, 0.06, w0 + 0.004, w0 + 0.028, mcarb)
                # Aggressive protruding carbon aero splitter blade!
                add_bar_3d(bm, -0.96, -0.74, 0.96, -0.74, 0.18, w0, w0 + 0.044, mcarb, arch_w=0.008)
            elif st == "lux":
                build_housing_tray(bm, 0.0, -0.05, 0.90, 0.56, w0, w0 + 0.016, mback, corner=0.24)
                add_bar_3d(bm, -0.88, 0.08, 0.88, 0.08, 0.10, w0 + 0.008, w0 + 0.026, mchr, arch_w=0.005)
                add_bar_3d(bm, -0.92, -0.56, 0.92, -0.56, 0.12, w0 + 0.004, w0 + 0.024, mchr, arch_w=0.005)
            elif st == "muscle":
                # Full-width classic horizontal chrome bumper blade + lower chin spoiler!
                add_bar_3d(bm, -0.96, 0.34, 0.96, 0.34, 0.34, w0, w0 + 0.042, mchr, arch_w=0.010)
                for sgn in (-1.0, 1.0):
                    add_bar_3d(bm, sgn * 0.42, 0.12, sgn * 0.42, 0.58, 0.11, w0 + 0.010, w0 + 0.052, mchr)
                add_bar_3d(bm, -0.86, -0.68, 0.86, -0.68, 0.22, w0, w0 + 0.030, mgloss)
            else:  # offroad
                add_bar_3d(bm, -0.96, -0.10, 0.96, -0.10, 0.56, w0, w0 + 0.046, mtrim, arch_w=0.008)
                # Skid plate + bullbar hoop + twin tow hooks
                add_bar_3d(bm, -0.52, -0.72, 0.52, -0.72, 0.36, w0 + 0.006, w0 + 0.040, mchr)
                add_bar_3d(bm, -0.48, 0.20, -0.38, 0.82, 0.10, w0 + 0.020, w0 + 0.052, mtrim)
                add_bar_3d(bm,  0.48, 0.20,  0.38, 0.82, 0.10, w0 + 0.020, w0 + 0.052, mtrim)
                add_bar_3d(bm, -0.38, 0.82,  0.38, 0.82, 0.10, w0 + 0.020, w0 + 0.052, mtrim)
            return 1

        meta = export_mod_glb(bname, 2, MODF_NONE, os.path.join(mods_dir, bfile), make_bf)
        manifest["mods"].append(meta)

    # =========================================================================
    # SLOT 3: MS_BUMPER_R (5 rear diffuser / exhaust / bumper blade modules)
    # =========================================================================
    bumpers_r = [
        ("Standart Çift Egzoz", "br_00_std.glb", "std"),
        ("Spor Kanatlı Difüzör (4 Egzoz)", "br_01_diffuser.glb", "diffuser"),
        ("Lüks Krom Egzoz Çerçevesi", "br_02_lux.glb", "lux"),
        ("Muscle Klasik Arka Tampon", "br_03_muscle.glb", "muscle"),
        ("Off-Road Arka Koruma Plakası", "br_04_offroad.glb", "offroad"),
    ]
    for bname, bfile, style in bumpers_r:
        def make_br(obj, bm, mats, st=style):
            mtrim = ensure_mat(obj, mats["BodyTrim_Cladding"])
            mchr = ensure_mat(obj, mats["Chrome"])
            malu = ensure_mat(obj, mats["Alu_Exhaust"])
            minn = ensure_mat(obj, mats["Exhaust_Inner"])
            mcarb = ensure_mat(obj, mats["Carbon_Fibre"])
            mrev = ensure_mat(obj, mats["Lamp_Tail"])
            w0 = 0.0028

            def add_exhaust_pipe(cu, cv, ru, rv):
                p0 = circle_ring(cu, cv, ru, rv, w0 + 0.002, n=20)
                p1 = circle_ring(cu, cv, ru, rv, w0 + 0.036, n=20)
                p2 = circle_ring(cu, cv, ru * 0.84, rv * 0.84, w0 + 0.034, n=20)
                p3 = circle_ring(cu, cv, ru * 0.82, rv * 0.82, w0 + 0.005, n=20)
                add_loft(bm, [p0, p1, p2], malu, closed_ring=True)
                add_loft(bm, [p2, p3], minn, closed_ring=True, cap_end=True)

            if st == "std":
                build_housing_tray(bm, 0.0, -0.10, 0.90, 0.56, w0, w0 + 0.016, mtrim, corner=0.22)
                for sgn in (-1.0, 1.0):
                    add_exhaust_pipe(sgn * 0.64, -0.22, 0.075, 0.24)
            elif st == "diffuser":
                build_housing_tray(bm, 0.0, -0.06, 0.92, 0.64, w0, w0 + 0.022, mcarb, corner=0.18)
                for u_fin in (-0.36, -0.12, 0.12, 0.36):
                    add_bar_3d(bm, u_fin, -0.64, u_fin, 0.36, 0.035, w0 + 0.006, w0 + 0.040, mcarb)
                for sgn in (-1.0, 1.0):
                    add_exhaust_pipe(sgn * 0.58, -0.20, 0.065, 0.22)
                    add_exhaust_pipe(sgn * 0.74, -0.18, 0.065, 0.22)
                # Motorsport central rain/fog light
                add_bar_3d(bm, -0.05, -0.36, 0.05, -0.36, 0.16, w0 + 0.008, w0 + 0.026, mrev)
            elif st == "lux":
                build_housing_tray(bm, 0.0, -0.08, 0.90, 0.56, w0, w0 + 0.016, mtrim, corner=0.24)
                add_bar_3d(bm, -0.88, 0.38, 0.88, 0.38, 0.09, w0 + 0.006, w0 + 0.024, mchr)
                for sgn in (-1.0, 1.0):
                    f0 = rounded_rect_ring(sgn * 0.66, -0.20, 0.16, 0.22, w0 + 0.006, corner=0.22)
                    f1 = rounded_rect_ring(sgn * 0.66, -0.20, 0.15, 0.20, w0 + 0.030, corner=0.22)
                    f2 = rounded_rect_ring(sgn * 0.66, -0.20, 0.12, 0.15, w0 + 0.010, corner=0.22)
                    add_loft(bm, [f0, f1, f2], mchr, closed_ring=True, cap_end=True)
            elif st == "muscle":
                add_bar_3d(bm, -0.96, 0.32, 0.96, 0.32, 0.36, w0, w0 + 0.042, mchr, arch_w=0.008)
                for sgn in (-1.0, 1.0):
                    add_exhaust_pipe(sgn * 0.56, -0.44, 0.070, 0.23)
            else:  # offroad
                add_bar_3d(bm, -0.96, 0.04, 0.96, 0.04, 0.54, w0, w0 + 0.042, mtrim)
                add_bar_3d(bm, -0.56, -0.56, 0.56, -0.56, 0.38, w0 + 0.006, w0 + 0.036, mchr)
            return 1

        meta = export_mod_glb(bname, 3, MODF_NONE, os.path.join(mods_dir, bfile), make_br)
        manifest["mods"].append(meta)

    # =========================================================================
    # SLOT 4: MS_TAILLAMP (6 multi-layer 3D taillamp modules)
    # =========================================================================
    taillamps = [
        ("Modern Yatay LED", "tl_00_horiz.glb", "horiz", MODF_MIRRORED),
        ("Tam Boy Işık Şeridi (Lightbar)", "tl_01_bar.glb", "lightbar", MODF_FULL_WIDTH),
        ("Muscle Kademeli Yatay Bar", "tl_02_muscle.glb", "muscle3", MODF_MIRRORED),
        ("GT Çift Yuvarlak Halka", "tl_03_rings.glb", "rings", MODF_MIRRORED),
        ("İnce Bıçak OLED Spor", "tl_04_blade.glb", "blade", MODF_MIRRORED),
        ("Off-Road Dikey Blok", "tl_05_offroad.glb", "offroad", MODF_MIRRORED),
    ]
    for tname, tfile, style, tflags in taillamps:
        def make_tl(obj, bm, mats, st=style):
            mh = ensure_mat(obj, mats["Lamp_Housing_Dark"])
            mtail = ensure_mat(obj, mats["Lamp_Tail"])
            mbrk = ensure_mat(obj, mats["Lamp_Brake"])
            mturn = ensure_mat(obj, mats["Lamp_Turn"])
            mrev = ensure_mat(obj, mats["Lamp_Reverse"])
            mred = ensure_mat(obj, mats["Lens_Red"])
            mclr = ensure_mat(obj, mats["Lens_Clear"])
            w0 = 0.0026

            if st == "lightbar":
                build_housing_tray(bm, 0.0, 0.0, 0.96, 0.56, w0, w0 + 0.015, mh, corner=0.16)
                add_bar_3d(bm, -0.92, 0.08, 0.92, 0.08, 0.18, w0 + 0.008, w0 + 0.023, mtail, n_seg=13, arch_w=0.004)
                for sgn in (-1.0, 1.0):
                    add_bar_3d(bm, sgn * 0.58, -0.22, sgn * 0.90, -0.20, 0.14, w0 + 0.008, w0 + 0.022, mbrk)
                    add_bar_3d(bm, sgn * 0.64,  0.32, sgn * 0.90,  0.32, 0.09, w0 + 0.008, w0 + 0.021, mturn)
                    add_bar_3d(bm, sgn * 0.38, -0.22, sgn * 0.54, -0.22, 0.10, w0 + 0.008, w0 + 0.021, mrev)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.95, 0.55, w0 + 0.015, w0 + 0.027, mred, corner=0.16)
            elif st == "muscle3":
                # muscle tail: three glowing red bars stacked across
                build_housing_tray(bm, 0.0, 0.0, 0.86, 0.78, w0, w0 + 0.016, mh, corner=0.14)
                for uy, hw in ((0.46, 0.70), (0.0, 0.62), (-0.46, 0.52)):     # stacked across, each shorter: not three upright bars
                    add_bar_3d(bm, -hw, uy, hw, uy, 0.20, w0 + 0.006, w0 + 0.026, mtail)
                    add_bar_3d(bm, -hw + 0.10, uy, hw - 0.10, uy, 0.11, w0 + 0.014, w0 + 0.028, mbrk)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.85, 0.77, w0 + 0.016, w0 + 0.030, mred, corner=0.14)
            elif st == "rings":
                build_housing_tray(bm, 0.0, 0.0, 0.88, 0.68, w0, w0 + 0.016, mh, corner=0.22)
                for cx in (-0.42, 0.42):
                    r0 = circle_ring(cx, 0.0, 0.32, 0.48, w0 + 0.008, n=24)
                    r1 = circle_ring(cx, 0.0, 0.28, 0.42, w0 + 0.026, n=24)
                    r2 = circle_ring(cx, 0.0, 0.20, 0.30, w0 + 0.024, n=24)
                    add_loft(bm, [r0, r1, r2], mtail, closed_ring=True)
                    c0 = circle_ring(cx, 0.0, 0.15, 0.22, w0 + 0.010, n=18)
                    c1 = circle_ring(cx, 0.0, 0.05, 0.08, w0 + 0.023, n=18)
                    add_loft(bm, [c0, c1], mbrk if cx > 0 else mturn, closed_ring=True, cap_end=True)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.87, 0.67, w0 + 0.016, w0 + 0.028, mclr, corner=0.22)
            elif st == "blade":
                build_housing_tray(bm, 0.0, 0.05, 0.92, 0.38, w0, w0 + 0.014, mh, corner=0.16, slant=0.14)
                add_bar_3d(bm, -0.82, 0.06, 0.82, 0.14, 0.14, w0 + 0.008, w0 + 0.026, mtail, arch_w=0.004)
                add_bar_3d(bm, -0.40, -0.14, 0.76, -0.08, 0.10, w0 + 0.008, w0 + 0.023, mbrk)
                add_curved_cover_lens(bm, 0.0, 0.05, 0.91, 0.37, w0 + 0.014, w0 + 0.027, mred, corner=0.16, slant=0.14)
            elif st == "offroad":
                build_housing_tray(bm, 0.52, 0.0, 0.38, 0.88, w0, w0 + 0.018, mh, corner=0.16)
                add_bar_3d(bm, 0.52, 0.24, 0.52, 0.72, 0.44, w0 + 0.008, w0 + 0.025, mbrk)
                add_bar_3d(bm, 0.52, -0.22, 0.52, 0.18, 0.44, w0 + 0.008, w0 + 0.025, mtail)
                add_bar_3d(bm, 0.52, -0.50, 0.52, -0.28, 0.42, w0 + 0.008, w0 + 0.024, mturn)
                add_bar_3d(bm, 0.52, -0.74, 0.52, -0.56, 0.42, w0 + 0.008, w0 + 0.024, mrev)
                add_curved_cover_lens(bm, 0.52, 0.0, 0.37, 0.87, w0 + 0.018, w0 + 0.029, mclr, corner=0.16)
            else:  # horiz
                build_housing_tray(bm, 0.0, 0.0, 0.90, 0.62, w0, w0 + 0.016, mh, corner=0.22, slant=0.08)
                add_bar_3d(bm, -0.78, 0.18, 0.78, 0.24, 0.16, w0 + 0.008, w0 + 0.024, mtail)
                add_bar_3d(bm, -0.20, -0.18, 0.76, -0.12, 0.18, w0 + 0.008, w0 + 0.024, mbrk)
                add_bar_3d(bm, -0.76, -0.22, -0.28, -0.20, 0.13, w0 + 0.008, w0 + 0.022, mrev)
                add_bar_3d(bm,  0.10, -0.40, 0.76, -0.36, 0.09, w0 + 0.008, w0 + 0.022, mturn)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.89, 0.61, w0 + 0.016, w0 + 0.028, mred, corner=0.22, slant=0.08)
            return 1

        meta = export_mod_glb(tname, 4, tflags, os.path.join(mods_dir, tfile), make_tl)
        manifest["mods"].append(meta)

    # =========================================================================
    # SLOT 5: MS_HOOD (5 hood scoop / vent modules, moves with PK_HOOD)
    # =========================================================================
    hood_mods = [
        ("Düz / Temiz Kaput", "hd_00_clean.glb", "none", MODF_EMPTY),
        ("Muscle Shaker Scoop", "hd_01_shaker.glb", "shaker", MODF_NONE),
        ("Çift Burun Scoop (Twin)", "hd_02_twin.glb", "twin", MODF_NONE),
        ("GT Isı Tahliye Panjuru", "hd_03_louvre.glb", "louvre", MODF_NONE),
        ("Cowl Güç Kubbesi", "hd_04_cowl.glb", "cowl", MODF_NONE),
    ]
    for mname, mfile, style, mflags in hood_mods:
        def make_hd(obj, bm, mats, st=style):
            if st == "none":
                return 0
            mpaint = ensure_mat(obj, mats["Paint_Body"])
            mback = ensure_mat(obj, mats["Grille_Backing"])
            mcarb = ensure_mat(obj, mats["Carbon_Fibre"])
            w0 = 0.0024
            if st == "shaker":
                r0 = rounded_rect_ring(0.0, 0.0, 0.44, 0.62, w0, corner=0.22)
                r1 = rounded_rect_ring(0.0, 0.04, 0.38, 0.56, w0 + 0.044, corner=0.22)
                r2 = rounded_rect_ring(0.0, -0.04, 0.14, 0.22, w0 + 0.048, corner=0.4)
                add_loft(bm, [r0, r1, r2], mpaint, closed_ring=True, cap_end=True)
                add_bar_3d(bm, -0.30, 0.56, 0.30, 0.56, 0.08, w0 + 0.006, w0 + 0.038, mback)
            elif st == "twin":
                for sgn in (-1.0, 1.0):
                    cx = sgn * 0.44
                    r0 = rounded_rect_ring(cx, 0.05, 0.24, 0.56, w0, corner=0.22)
                    r1 = rounded_rect_ring(cx, 0.08, 0.20, 0.50, w0 + 0.034, corner=0.22)
                    r2 = rounded_rect_ring(cx, 0.0, 0.08, 0.20, w0 + 0.036, corner=0.4)
                    add_loft(bm, [r0, r1, r2], mpaint, closed_ring=True, cap_end=True)
                    add_bar_3d(bm, cx - 0.15, 0.54, cx + 0.15, 0.54, 0.08, w0 + 0.005, w0 + 0.028, mback)
            elif st == "louvre":
                for sgn in (-1.0, 1.0):
                    cx = sgn * 0.48
                    build_housing_tray(bm, cx, 0.0, 0.24, 0.54, w0, w0 + 0.010, mback, corner=0.20)
                    for k in range(5):
                        vv = -0.36 + 0.18 * k
                        add_bar_3d(bm, cx - 0.19, vv, cx + 0.19, vv + 0.03 * sgn, 0.07, w0 + 0.004, w0 + 0.016, mcarb)
            else:  # cowl
                r0 = rounded_rect_ring(0.0, -0.06, 0.62, 0.76, w0, corner=0.28)
                r1 = rounded_rect_ring(0.0, -0.10, 0.52, 0.68, w0 + 0.038, corner=0.28)
                r2 = rounded_rect_ring(0.0, -0.16, 0.20, 0.30, w0 + 0.044, corner=0.45)
                add_loft(bm, [r0, r1, r2], mpaint, closed_ring=True, cap_end=True)
            return 1

        meta = export_mod_glb(mname, 5, mflags, os.path.join(mods_dir, mfile), make_hd)
        manifest["mods"].append(meta)

    # =========================================================================
    # SLOT 6: MS_SPOILER (5 rear spoiler / aero wing modules)
    # =========================================================================
    spoilers = [
        ("Spoylersiz (Temiz)", "sp_00_none.glb", "none", MODF_EMPTY),
        ("İnce Dudak (Ducktail Lip)", "sp_01_lip.glb", "lip", MODF_NONE),
        ("Spor Ayaklı GT Kanat", "sp_02_gtwing.glb", "gtwing", MODF_NONE),
        ("Yüksek Yarış Kanadı (Swan-Neck)", "sp_03_swan.glb", "swan", MODF_NONE),
        ("Tavan / Hatch Spoyleri", "sp_04_roof.glb", "roof", MODF_ROOF_MOUNT),
    ]
    for sname, sfile, style, sflags in spoilers:
        def make_sp(obj, bm, mats, st=style):
            if st == "none":
                return 0
            mpaint = ensure_mat(obj, mats["Paint_Body"])
            mcarb = ensure_mat(obj, mats["Carbon_Fibre"])
            mgloss = ensure_mat(obj, mats["Plastic_Black_Gloss"])
            w0 = 0.0024

            if st == "lip":
                add_bar_3d(bm, -0.94, -0.45, 0.94, -0.45, 0.56, w0, w0 + 0.042, mcarb, n_seg=13, arch_w=0.014)
            elif st == "roof":
                add_bar_3d(bm, -0.96, -0.30, 0.96, -0.30, 0.85, w0, w0 + 0.046, mpaint, n_seg=13, arch_w=0.010)
                add_bar_3d(bm, -0.92, -0.78, 0.92, -0.78, 0.24, w0 + 0.016, w0 + 0.052, mgloss, n_seg=11)
            else:
                h_wing = 0.145 if st == "gtwing" else 0.225
                mat_w = mpaint if st == "gtwing" else mcarb
                # Twin sculpted uprights/pylons
                px = 0.54 if st == "gtwing" else 0.42
                for sgn in (-1.0, 1.0):
                    p0 = rounded_rect_ring(sgn * px, -0.10, 0.045, 0.42, w0, corner=0.35)
                    p1 = rounded_rect_ring(sgn * px, -0.22, 0.032, 0.34, w0 + h_wing * 0.55, corner=0.35)
                    p2 = rounded_rect_ring(sgn * px, -0.32, 0.028, 0.28, w0 + h_wing + (0.028 if st == "swan" else 0.002), corner=0.35)
                    add_loft(bm, [p0, p1, p2], mgloss, closed_ring=True, cap_start=True, cap_end=True)
                # Aerofoil wing element across [-1.02, +1.02]
                secs = []
                for i in range(13):
                    t = i / 12.0
                    u = -1.02 + 2.04 * t
                    arch = 0.016 * (1.0 - (u * u))
                    wz = w0 + h_wing + arch
                    chord = 0.58 * (1.0 - 0.15 * (u * u))
                    ring = [
                        (u, -0.32 + chord * 0.5, wz - 0.004),
                        (u, -0.32 - chord * 0.5, wz + 0.016),
                        (u, -0.32 - chord * 0.45, wz + 0.028),
                        (u, -0.32 + chord * 0.35, wz + 0.014),
                    ]
                    secs.append(ring)
                add_loft(bm, secs, mat_w, closed_ring=True, cap_start=True, cap_end=True)
                # Endplates on swan-neck motorsport wing
                if st == "swan":
                    for sgn in (-1.0, 1.0):
                        e0 = rounded_rect_ring(sgn * 1.03, -0.32, 0.018, 0.56, w0 + h_wing - 0.05, corner=0.22)
                        e1 = rounded_rect_ring(sgn * 1.03, -0.32, 0.018, 0.56, w0 + h_wing + 0.05, corner=0.22)
                        add_loft(bm, [e0, e1], mcarb, closed_ring=True, cap_start=True, cap_end=True)
            return 1

        meta = export_mod_glb(sname, 6, sflags, os.path.join(mods_dir, sfile), make_sp)
        manifest["mods"].append(meta)

    # =========================================================================
    # SLOT 7: MS_MIRROR (4 side mirror designs, mirrored L/R, moves with PK_DOOR)
    # Note: on BAY_MIRROR, u is forward (+Z_car), v is up (+Y_car), w is outward (+X_car)!
    # =========================================================================
    mirrors = [
        ("Modern Aerodinamik (Sinyalli)", "mr_00_aero.glb", "aero"),
        ("Spor Çift Ayaklı GT", "mr_01_gt.glb", "gt"),
        ("Klasik Krom Ayna", "mr_02_classic.glb", "classic"),
        ("Arazi / SUV Geniş Ayna", "mr_03_suv.glb", "suv"),
    ]
    for mname, mfile, style in mirrors:
        def make_mr(obj, bm, mats, st=style):
            mpaint = ensure_mat(obj, mats["Paint_Body"])
            mgloss = ensure_mat(obj, mats["Plastic_Black_Gloss"])
            mchr = ensure_mat(obj, mats["Chrome"])
            mglass = ensure_mat(obj, mats["Mirror_Glass"])
            mturn = ensure_mat(obj, mats["Lamp_Turn"])
            w0 = 0.0025

            cap_mat = mchr if st == "classic" else mpaint
            # Stalk(s) from the door mount out into the housing: smooth curve, wide foot
            def stalk(f0, f1, mat):
                secs = []
                for k in range(11):
                    t = k / 10.0
                    e = t * t * (3 - 2 * t)
                    foot = math.exp(-t / 0.10)
                    q = [f0[i] + (f1[i] - f0[i]) * (e if i < 2 else t) for i in range(4)]
                    secs.append(rounded_rect_ring(q[0], q[1], q[2] * (1 + 0.18 * foot), q[3] * (1 + 0.25 * foot), w0 + (f1[4]) * t, corner=0.48))
                add_loft(bm, secs, mat, closed_ring=True, cap_start=True, cap_end=True)
            if st == "gt":
                for dv in (-0.62, -0.40):
                    stalk((0.15, dv, 0.26, 0.07), (-0.06, dv + 0.42, 0.20, 0.06, 0.085), mgloss)
            else:
                stalk((0.12, -0.52, 0.40, 0.17), (-0.04, -0.06, 0.28, 0.14, 0.080), mchr if st == "classic" else mgloss)

            hv = 0.74 if st == "suv" else (0.52 if st == "classic" else 0.58)
            w_end = 0.255 if st == "suv" else (0.205 if st == "classic" else 0.240)
            sq = 1.0 if st == "classic" else (0.62 if st == "suv" else 0.76)
            NA, u0, u1 = 44, -0.16, 0.54
            hw0, w_mid = 0.5 * (w_end - 0.055), 0.5 * (0.055 + w_end)

            def cap_pt(u_val, scale, a, e, dw=0.0):          # superellipse section: round (1.0) to square (0.5)
                ca, sa = math.cos(a), math.sin(a)
                return (u_val, 0.26 + hv * scale * math.copysign(abs(sa) ** e, sa), w_mid + dw + hw0 * scale * math.copysign(abs(ca) ** e, ca))

            def dome(q, a, grow=1.0):                        # q 0 widest section .. 1 nose: one dome, round at the nose
                scale = max(0.0, 1.0 - q ** 2.3) ** (1 / 2.0)
                return cap_pt(u0 + (u1 - u0) * q, scale * grow, a, sq + (1.0 - sq) * q * q, -0.014 * q * q)

            ang = [2.0 * math.pi * (k + 0.5) / NA for k in range(NA)]
            secs = [[cap_pt(u, sc, a, sq) for a in ang] for (u, sc) in ((-0.515, 0.925), (-0.530, 0.940), (-0.530, 0.955), (-0.515, 0.966), (-0.44, 0.978), (-0.30, 0.993))]
            NQ = 15
            secs += [[dome(math.sin(0.5 * math.pi * i / NQ), a) for a in ang] for i in range(NQ)]
            rings = add_loft(bm, secs, cap_mat, closed_ring=True)
            nose = bm.verts.new(v_bl(*dome(1.0, 0.0)))
            for j in range(NA):
                f = bm.faces.new((rings[-1][j], nose, rings[-1][(j + 1) % NA]))
                f.material_index = cap_mat
                f.smooth = True
            # Black inner bezel, glass set back behind it
            add_loft(bm, [[cap_pt(u, sc, a, sq) for a in ang] for (u, sc) in ((-0.460, 0.895), (-0.505, 0.900), (-0.515, 0.910), (-0.515, 0.925))], mgloss, closed_ring=True)
            add_loft(bm, [[cap_pt(-0.470, sc, a, sq) for a in ang] for sc in (0.02, 0.45, 0.897)], mglass, closed_ring=True, cap_start=True)

            # Turn signal: a slim lens that follows the housing from the nose to the outer end
            if st in ("aero", "suv"):
                nq, prof = 14, ((-0.105, 0.985), (-0.100, 1.012), (-0.085, 1.020), (-0.015, 1.020), (0.0, 1.012), (0.005, 0.985))
                rows = []
                for i in range(nq + 1):
                    t = i / nq
                    grow_end = 0.985 if i in (0, nq) else None
                    rows.append([dome(0.10 + 0.66 * t, a0 - 0.10, grow_end if grow_end else g) for (a0, g) in prof])
                add_loft(bm, rows, mturn, closed_ring=False)
            return -1

        meta = export_mod_glb(mname, 7, MODF_MIRRORED, os.path.join(mods_dir, mfile), make_mr)
        manifest["mods"].append(meta)

    with open(os.path.join(out_dir, "manifest.json"), "w", encoding="utf-8") as mf:
        json.dump(manifest, mf, indent=2, ensure_ascii=False)
    print(f"Generated {len(manifest['wheels'])} wheels and {len(manifest['mods'])} modular parts.", flush=True)
