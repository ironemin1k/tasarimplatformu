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


def add_bar_3d(bm, u0, v0, u1, v1, thick_v, w_back, w_front, mat_idx, n_seg=7, arch_w=0.0):
    """Adds a clean 3D chamfered bar/lightguide/slat from (u0,v0) to (u1,v1)."""
    dx, dy = u1 - u0, v1 - v0
    L = math.hypot(dx, dy) + 1e-8
    nx, ny = -dy / L, dx / L
    ht = 0.5 * thick_v
    secs = []
    for i in range(n_seg):
        t = i / (n_seg - 1)
        cu = u0 + dx * t
        cv = v0 + dy * t
        wb = w_back
        wf = w_front + arch_w * math.sin(math.pi * t)
        taper = 0.55 if (i == 0 or i == n_seg - 1) else 1.0
        ring = [
            (cu - nx * ht * taper, cv - ny * ht * taper, wb),
            (cu + nx * ht * taper, cv + ny * ht * taper, wb),
            (cu + nx * ht * 0.78 * taper, cv + ny * ht * 0.78 * taper, wf),
            (cu - nx * ht * 0.78 * taper, cv - ny * ht * 0.78 * taper, wf),
        ]
        secs.append(ring)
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
    ("Strale Torq",     5, "muscle",  0.032),
    ("Forged Y-Spoke",  5, "yspoke",  0.020),
    ("Motorsport Mesh", 8, "yspoke",  0.022),
    ("Rally Monoblock",12, "rally",   0.006),
]


def populate_rim_bmesh(bm, radius, width, x_outer_min, design_idx, m_rim, m_barrel):
    """Populates bm with a detailed 3D wheel rim in left-wheel hub space (+X outward, radius in YZ)."""
    _, n_spokes, style, dish = RIM_DESIGNS[design_idx % len(RIM_DESIGNS)]
    hw = 0.5 * width
    x_out = max(hw, x_outer_min + 0.010)
    x_in = -hw

    # 1. Outer lip + deep stepped barrel + center hub boss
    barrel_prof = [
        (x_in,        radius * 0.96),
        (x_in,        radius * 0.90),
        (x_out - 0.038, radius * 0.89),
        (x_out - 0.016, radius * 0.95),
        (x_out,       radius * 1.00),
        (x_out + 0.004, radius * 0.985),
        (x_out - 0.010, radius * 0.93),
    ]
    N_R = 40
    brings = []
    for ia in range(N_R):
        a = 2.0 * math.pi * ia / N_R
        ca, sa = math.cos(a), math.sin(a)
        brings.append([bm.verts.new(Vector((rad * ca, xl, rad * sa))) for (xl, rad) in barrel_prof])
    for ia in range(N_R):
        ib = (ia + 1) % N_R
        for j in range(len(barrel_prof) - 1):
            f = bm.faces.new((brings[ia][j], brings[ib][j], brings[ib][j + 1], brings[ia][j + 1]))
            f.material_index = m_rim if j >= 3 else m_barrel
            f.smooth = True

    # Center hub cylinder + lug recess
    r_hub = radius * 0.25
    x_hub_face = x_out - dish
    hub_prof = [
        (x_hub_face - 0.045, r_hub * 0.92),
        (x_hub_face,         r_hub),
        (x_hub_face + 0.004, r_hub * 0.65),
        (x_hub_face - 0.014, r_hub * 0.36),
        (x_hub_face - 0.014, 0.008),
    ]
    hrings = []
    for ia in range(30):
        a = 2.0 * math.pi * ia / 30
        ca, sa = math.cos(a), math.sin(a)
        hrings.append([bm.verts.new(Vector((rad * ca, xl, rad * sa))) for (xl, rad) in hub_prof])
    for ia in range(30):
        ib = (ia + 1) % 30
        for j in range(len(hub_prof) - 1):
            f = bm.faces.new((hrings[ia][j], hrings[ib][j], hrings[ib][j + 1], hrings[ia][j + 1]))
            f.material_index = m_rim if j < 3 else m_barrel
            f.smooth = True

    # 2. 3D Sculpted Spokes (clearing caliper face cleanly!)
    r_s0 = r_hub * 0.88
    r_s1 = radius * 0.935

    def add_spoke(ang0, ang1_tip, w_base, w_tip, thick_x):
        secs = []
        NS = 6
        for k in range(NS):
            t = k / (NS - 1)
            rr = r_s0 + (r_s1 - r_s0) * t
            ang = ang0 + (ang1_tip - ang0) * t
            hw_ang = (w_base + (w_tip - w_base) * t) / max(0.05, rr)
            # Bow spoke slightly outward at mid-radius to guarantee generous brake caliper clearance!
            xf = (x_hub_face + (x_out - 0.006 - x_hub_face) * t) + 0.010 * math.sin(math.pi * t)
            xb = xf - thick_x
            ring = []
            for da, xx in ((-hw_ang, xb), (hw_ang, xb), (hw_ang * 0.78, xf), (-hw_ang * 0.78, xf)):
                aa = ang + da
                ring.append(bm.verts.new(Vector((rr * math.cos(aa), xx, rr * math.sin(aa)))))
            secs.append(ring)
        for k in range(NS - 1):
            for j in range(4):
                jn = (j + 1) % 4
                f = bm.faces.new((secs[k][j], secs[k + 1][j], secs[k + 1][jn], secs[k][jn]))
                f.material_index = m_rim if j >= 1 else m_barrel
                f.smooth = True

    for sp in range(n_spokes):
        base_a = 2.0 * math.pi * sp / n_spokes
        if style == "split":
            add_spoke(base_a - 0.07, base_a - 0.14, 0.014, 0.011, 0.022)
            add_spoke(base_a + 0.07, base_a + 0.14, 0.014, 0.011, 0.022)
        elif style == "yspoke":
            add_spoke(base_a, base_a - 0.16, 0.018, 0.011, 0.022)
            add_spoke(base_a, base_a + 0.16, 0.018, 0.011, 0.022)
        elif style == "turbine":
            add_spoke(base_a, base_a + 0.24, 0.024, 0.018, 0.020)
        elif style == "muscle":
            add_spoke(base_a, base_a, 0.032, 0.024, 0.028)
        elif style == "offroad":
            add_spoke(base_a, base_a, 0.036, 0.032, 0.026)
        elif style in ("rally", "dish"):
            add_spoke(base_a, base_a, 0.030, 0.026, 0.018)
        else:
            add_spoke(base_a, base_a, 0.020 if n_spokes <= 6 else 0.012, 0.014 if n_spokes <= 6 else 0.010, 0.022)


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
        populate_rim_bmesh(bm, 0.260, 0.225, 0.085, wi, mr, mb)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(mesh)
        bm.free()
        for p in mesh.polygons: p.use_smooth = True
        mod = obj.modifiers.new("Subd", 'SUBSURF')
        mod.levels = 1; mod.render_levels = 1
        wfile = f"wheel_{wi:02d}.glb"
        bpy.ops.export_scene.gltf(filepath=os.path.join(wheels_dir, wfile), export_format='GLB',
                                  export_yup=True, export_apply=True, export_normals=True, export_materials='EXPORT')
        manifest["wheels"].append({"name": wname, "file": f"wheels/{wfile}"})

    mods_dir = os.path.join(out_dir, "mods")

    # =========================================================================
    # SLOT 0: MS_HEADLAMP (7 multi-layer 3D headlamp modules, mirrored L/R)
    # =========================================================================
    headlamps = [
        ("Modern Matrix LED", "hl_00_matrix.glb", "matrix"),
        ("Klasik Tek Yuvarlak", "hl_01_round.glb", "single_round"),
        ("Muscle Çift Yuvarlak", "hl_02_quad_round.glb", "quad_round"),
        ("İnce Jilet Cyber DRL", "hl_03_blade.glb", "blade"),
        ("Dörtlü Spor Projektör", "hl_04_quad_pod.glb", "quad_pod"),
        ("Off-Road Kare LED", "hl_05_offroad.glb", "offroad"),
        ("Prestij Kristal Kama", "hl_06_prestige.glb", "prestige"),
    ]
    for hname, hfile, style in headlamps:
        def make_hl(obj, bm, mats, st=style):
            mh = ensure_mat(obj, mats["Lamp_Housing_Dark"])
            mc = ensure_mat(obj, mats["Chrome"])
            mdrl = ensure_mat(obj, mats["Lamp_DRL"])
            mlow = ensure_mat(obj, mats["Lamp_Low"])
            mhi = ensure_mat(obj, mats["Lamp_High"])
            mturn = ensure_mat(obj, mats["Lamp_Turn"])
            mlens = ensure_mat(obj, mats["Lens_Clear"])
            w0 = 0.0026
            if st == "matrix":
                build_housing_tray(bm, 0.0, 0.0, 0.88, 0.56, w0, w0 + 0.016, mh, corner=0.22, slant=0.14)
                add_projector_pod(bm, -0.34, 0.04, 0.22, 0.30, w0 + 0.004, 0.018, mc, mhi)
                add_projector_pod(bm,  0.22, 0.06, 0.25, 0.34, w0 + 0.004, 0.020, mc, mlow)
                # Crisp L-shaped DRL lightguide + turn bar
                add_bar_3d(bm, -0.74, -0.36, 0.62, -0.32, 0.09, w0 + 0.012, w0 + 0.023, mdrl)
                add_bar_3d(bm,  0.62, -0.32, 0.78,  0.34, 0.09, w0 + 0.012, w0 + 0.023, mdrl)
                add_bar_3d(bm, -0.72,  0.36, -0.10, 0.38, 0.07, w0 + 0.012, w0 + 0.021, mturn)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.87, 0.55, w0 + 0.016, w0 + 0.029, mlens, corner=0.22, slant=0.14)
            elif st == "single_round":
                # Heritage / 4x4 deep round bucket + chrome ring + halo DRL + central crystal lens
                build_housing_tray(bm, 0.0, 0.0, 0.72, 0.78, w0, w0 + 0.018, mh, corner=0.42)
                add_projector_pod(bm, 0.0, 0.0, 0.48, 0.56, w0 + 0.004, 0.022, mc, mlow)
                # Glowing Halo DRL ring
                halo0 = circle_ring(0.0, 0.0, 0.55, 0.64, w0 + 0.016, n=28)
                halo1 = circle_ring(0.0, 0.0, 0.49, 0.57, w0 + 0.024, n=28)
                add_loft(bm, [halo0, halo1], mdrl, closed_ring=True)
                add_bar_3d(bm, 0.52, -0.46, 0.64, 0.46, 0.10, w0 + 0.012, w0 + 0.022, mturn)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.71, 0.77, w0 + 0.018, w0 + 0.030, mlens, corner=0.42)
            elif st == "quad_round":
                # Iconic Muscle Twin-Round buckets (Challenger / Classic GT inspiration!)
                build_housing_tray(bm, 0.0, 0.0, 0.90, 0.64, w0, w0 + 0.020, mh, corner=0.18)
                add_projector_pod(bm, -0.42, 0.0, 0.31, 0.44, w0 + 0.004, 0.022, mc, mhi)
                add_projector_pod(bm,  0.38, 0.0, 0.33, 0.47, w0 + 0.004, 0.022, mc, mlow)
                for cx in (-0.42, 0.38):
                    h0 = circle_ring(cx, 0.0, 0.35, 0.49, w0 + 0.018, n=24)
                    h1 = circle_ring(cx, 0.0, 0.31, 0.43, w0 + 0.024, n=24)
                    add_loft(bm, [h0, h1], mdrl, closed_ring=True)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.89, 0.63, w0 + 0.020, w0 + 0.027, mlens, corner=0.18)
            elif st == "blade":
                # Razor-thin Supercar / Cyber LED blade
                build_housing_tray(bm, 0.0, 0.08, 0.92, 0.34, w0, w0 + 0.015, mh, corner=0.16, slant=0.22)
                add_bar_3d(bm, -0.80, 0.08, 0.82, 0.24, 0.12, w0 + 0.010, w0 + 0.024, mdrl, arch_w=0.003)
                for px in (-0.36, 0.02, 0.40):
                    add_projector_pod(bm, px, -0.04 + 0.08 * px, 0.13, 0.16, w0 + 0.004, 0.017, mc, mlow)
                add_curved_cover_lens(bm, 0.0, 0.08, 0.91, 0.33, w0 + 0.015, w0 + 0.027, mlens, corner=0.16, slant=0.22)
            elif st == "quad_pod":
                # 4-Point Sport Jewel Pods
                build_housing_tray(bm, 0.0, 0.0, 0.88, 0.60, w0, w0 + 0.016, mh, corner=0.24, slant=0.10)
                for (px, py, mt) in ((-0.38, 0.22, mdrl), (0.34, 0.24, mdrl), (-0.36, -0.20, mhi), (0.36, -0.18, mlow)):
                    add_bar_3d(bm, px - 0.18, py, px + 0.18, py + 0.03, 0.16, w0 + 0.008, w0 + 0.023, mt)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.87, 0.59, w0 + 0.016, w0 + 0.029, mlens, corner=0.24, slant=0.10)
            elif st == "offroad":
                # Rugged Chamfered Rectangular 4x4 LED Headlamp + Amber Bar
                build_housing_tray(bm, 0.0, 0.0, 0.86, 0.72, w0, w0 + 0.018, mh, corner=0.14)
                add_projector_pod(bm, -0.28, 0.08, 0.24, 0.32, w0 + 0.004, 0.020, mc, mhi)
                add_projector_pod(bm,  0.30, 0.08, 0.26, 0.34, w0 + 0.004, 0.020, mc, mlow)
                add_bar_3d(bm, -0.70, 0.52, 0.70, 0.52, 0.11, w0 + 0.012, w0 + 0.024, mdrl)
                add_bar_3d(bm, -0.70, -0.48, 0.70, -0.48, 0.11, w0 + 0.012, w0 + 0.023, mturn)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.85, 0.71, w0 + 0.018, w0 + 0.028, mlens, corner=0.14)
            else:  # prestige
                build_housing_tray(bm, 0.0, 0.0, 0.90, 0.58, w0, w0 + 0.016, mh, corner=0.26, slant=0.12, pinch_top=0.10)
                add_bar_3d(bm, -0.76, 0.34, 0.74, 0.40, 0.09, w0 + 0.012, w0 + 0.024, mdrl)
                add_bar_3d(bm, -0.72, -0.34, 0.66, -0.28, 0.07, w0 + 0.012, w0 + 0.022, mdrl)
                add_projector_pod(bm, -0.42, 0.02, 0.18, 0.24, w0 + 0.004, 0.019, mc, mhi)
                add_projector_pod(bm,  0.02, 0.04, 0.19, 0.25, w0 + 0.004, 0.020, mc, mlow)
                add_projector_pod(bm,  0.46, 0.06, 0.19, 0.25, w0 + 0.004, 0.020, mc, mlow)
                add_curved_cover_lens(bm, 0.0, 0.0, 0.89, 0.57, w0 + 0.016, w0 + 0.029, mlens, corner=0.26, slant=0.12, pinch_top=0.10)
            return 1

        meta = export_mod_glb(hname, 0, MODF_MIRRORED, os.path.join(mods_dir, hfile), make_hl)
        manifest["mods"].append(meta)

    # =========================================================================
    # SLOT 1: MS_GRILLE (7 sculpted 3D grille modules, centre symmetric)
    # =========================================================================
    grilles = [
        ("Yatay Prestij Çıtalar", "gr_00_horiz.glb", "horiz"),
        ("Spor Petek (Honeycomb)", "gr_01_hex.glb", "hex"),
        ("Dikey Şelale Barlar", "gr_02_vert.glb", "vert"),
        ("Gömülü Muscle (Shark-Nose)", "gr_03_muscle.glb", "muscle"),
        ("Çift Bölmeli (Split Twin)", "gr_04_twin.glb", "twin"),
        ("Off-Road Koruma Izgarası", "gr_05_offroad.glb", "offroad"),
        ("Modern Kapalı Aero (EV)", "gr_06_ev.glb", "ev"),
    ]
    for gname, gfile, style in grilles:
        def make_gr(obj, bm, mats, st=style):
            mback = ensure_mat(obj, mats["Grille_Backing"])
            mchr = ensure_mat(obj, mats["Chrome"])
            mgloss = ensure_mat(obj, mats["Plastic_Black_Gloss"])
            msatin = ensure_mat(obj, mats["Plastic_Black_Satin"])
            mpaint = ensure_mat(obj, mats["Paint_Body"])
            w0 = 0.0026

            if st == "twin":
                for sgn in (-1.0, 1.0):
                    cx = sgn * 0.48
                    build_housing_tray(bm, cx, 0.0, 0.41, 0.78, w0, w0 + 0.022, mback, corner=0.26)
                    # Bright chrome surround bezel
                    f0 = rounded_rect_ring(cx, 0.0, 0.42, 0.80, w0 + 0.010, corner=0.26, n_side=6)
                    f1 = rounded_rect_ring(cx, 0.0, 0.40, 0.77, w0 + 0.026, corner=0.26, n_side=6)
                    f2 = rounded_rect_ring(cx, 0.0, 0.35, 0.70, w0 + 0.022, corner=0.26, n_side=6)
                    add_loft(bm, [f0, f1, f2], mchr, closed_ring=True)
                    for k in range(5):
                        u_bar = cx + (-0.24 + 0.12 * k)
                        add_bar_3d(bm, u_bar, -0.66, u_bar, 0.66, 0.045, w0 + 0.006, w0 + 0.023, mchr)
                return 1

            if st == "ev":
                # Flush painted aero shield + chrome/gloss accent frame + lower cooling slot
                f0 = rounded_rect_ring(0.0, 0.06, 0.88, 0.72, w0, corner=0.28, n_side=6, pinch_top=-0.08)
                f1 = rounded_rect_ring(0.0, 0.06, 0.84, 0.68, w0 + 0.018, corner=0.28, n_side=6, pinch_top=-0.08)
                f2 = rounded_rect_ring(0.0, 0.06, 0.20, 0.16, w0 + 0.022, corner=0.45, n_side=6)
                add_loft(bm, [f0, f1, f2], mpaint, closed_ring=True, cap_end=True)
                add_bar_3d(bm, -0.76, -0.72, 0.76, -0.72, 0.14, w0 + 0.003, w0 + 0.016, mgloss)
                return 1

            pinch = -0.10 if st in ("horiz", "hex") else (0.08 if st == "muscle" else 0.0)
            cor = 0.16 if st in ("muscle", "offroad") else 0.26
            depth = 0.028 if st == "muscle" else 0.022
            build_housing_tray(bm, 0.0, 0.0, 0.90, 0.82, w0, w0 + depth, mback, corner=cor, pinch_top=pinch)

            # Outer sculpted chrome/bright surround frame
            s_mat = msatin if st == "offroad" else mchr
            f0 = rounded_rect_ring(0.0, 0.0, 0.92, 0.84, w0 + 0.006, corner=cor, n_side=6, pinch_top=pinch)
            f1 = rounded_rect_ring(0.0, 0.0, 0.89, 0.81, w0 + depth + 0.006, corner=cor, n_side=6, pinch_top=pinch)
            f2 = rounded_rect_ring(0.0, 0.0, 0.82, 0.73, w0 + depth, corner=cor, n_side=6, pinch_top=pinch)
            add_loft(bm, [f0, f1, f2], s_mat, closed_ring=True)

            if st == "horiz":
                for k in range(5):
                    vv = -0.52 + 0.26 * k
                    w_span = 0.78 * (1.0 + 0.08 * vv)
                    add_bar_3d(bm, -w_span, vv, w_span, vv, 0.065, w0 + 0.008, w0 + 0.025, mchr, arch_w=0.004)
            elif st == "vert":
                for k in range(11):
                    uu = -0.72 + 0.144 * k
                    add_bar_3d(bm, uu, -0.68, uu, 0.68, 0.048, w0 + 0.008, w0 + 0.025, mchr, arch_w=0.003)
            elif st == "hex":
                # Criss-cross 3D diamond/honeycomb sport lattice!
                for k in range(-5, 6):
                    u_a = clamp(k * 0.22 - 0.35, -0.78, 0.78)
                    u_b = clamp(k * 0.22 + 0.35, -0.78, 0.78)
                    add_bar_3d(bm, u_a, -0.66, u_b, 0.66, 0.036, w0 + 0.008, w0 + 0.019, mgloss)
                    add_bar_3d(bm, -u_a, -0.66, -u_b, 0.66, 0.036, w0 + 0.008, w0 + 0.019, mgloss)
            elif st == "muscle":
                # Deeply recessed Shark-Nose cavity with floating horizontal center spear bar!
                add_bar_3d(bm, -0.78, 0.0, 0.78, 0.0, 0.09, w0 + 0.010, w0 + 0.026, mchr, arch_w=0.004)
                for k in (-0.32, 0.32):
                    add_bar_3d(bm, k, -0.58, k, 0.58, 0.045, w0 + 0.006, w0 + 0.016, mgloss)
            elif st == "offroad":
                # 3 Thick rugged Overland bars + vertical slots
                for vv in (-0.42, 0.0, 0.42):
                    add_bar_3d(bm, -0.80, vv, 0.80, vv, 0.14, w0 + 0.008, w0 + 0.026, msatin)
                for uu in (-0.45, 0.0, 0.45):
                    add_bar_3d(bm, uu, -0.66, uu, 0.66, 0.10, w0 + 0.006, w0 + 0.022, msatin)
            return 1

        meta = export_mod_glb(gname, 1, MODF_NONE, os.path.join(mods_dir, gfile), make_gr)
        manifest["mods"].append(meta)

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
        ("Muscle Üçlü Dikey Bar", "tl_02_muscle.glb", "muscle3", MODF_MIRRORED),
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
                # Iconic Mustang/Muscle triple vertical glowing red bars!
                build_housing_tray(bm, 0.0, 0.0, 0.86, 0.78, w0, w0 + 0.016, mh, corner=0.14)
                for ux in (-0.52, 0.0, 0.52):
                    add_bar_3d(bm, ux, -0.56, ux, 0.56, 0.22, w0 + 0.006, w0 + 0.026, mtail)
                    add_bar_3d(bm, ux, -0.44, ux, 0.44, 0.12, w0 + 0.014, w0 + 0.028, mbrk)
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
            # Stalk(s) from door mount (w0) out to mirror housing (w = 0.07..0.18)
            if st == "gt":
                for dv in (-0.28, 0.16):
                    s0 = rounded_rect_ring(0.15, dv, 0.24, 0.12, w0, corner=0.35)
                    s1 = rounded_rect_ring(-0.08, 0.25, 0.18, 0.10, w0 + 0.085, corner=0.35)
                    add_loft(bm, [s0, s1], mgloss, closed_ring=True, cap_start=True)
            else:
                s0 = rounded_rect_ring(0.18, -0.20, 0.34, 0.22, w0, corner=0.35)
                s1 = rounded_rect_ring(-0.05, 0.15, 0.24, 0.18, w0 + 0.075, corner=0.35)
                add_loft(bm, [s0, s1], mchr if st == "classic" else mgloss, closed_ring=True, cap_start=True)

            # Sculpted Mirror Cap Housing extending in w (outward +X) from 0.055 to 0.195 m,
            # with aerodynamic nose pointing forward (+u) and mirror glass facing rearward (-u)!
            hv = 1.15 if st == "suv" else (0.72 if st == "classic" else 0.78)
            w_end = 0.215 if st == "suv" else (0.165 if st == "classic" else 0.195)
            cor = 0.42 if st == "classic" else (0.18 if st == "suv" else 0.30)

            # Loft along u from rear mirror glass face (u = -0.55) to aerodynamic front cap tip (u = +0.55)
            def cap_sec(u_val, scale_vw, w_mid):
                hw = 0.5 * (w_end - 0.055) * scale_vw
                hvv = hv * scale_vw
                pts = []
                for k in range(16):
                    a = 2.0 * math.pi * k / 16
                    pts.append((u_val, 0.32 + hvv * math.sin(a), w_mid + hw * math.cos(a)))
                return pts

            w_mid = 0.5 * (0.055 + w_end)
            c_rear_in = cap_sec(-0.46, 0.86, w_mid)
            c_rear = cap_sec(-0.52, 0.96, w_mid)
            c_mid  = cap_sec(-0.08, 1.00, w_mid)
            c_fwd  = cap_sec( 0.36, 0.72, w_mid - 0.008)
            c_tip  = cap_sec( 0.52, 0.20, w_mid - 0.015)
            add_loft(bm, [c_rear, c_mid, c_fwd, c_tip], cap_mat, closed_ring=True, cap_end=True)
            add_loft(bm, [c_rear_in, c_rear], mgloss, closed_ring=True)
            # Reflective Mirror Glass Pane recessed slightly inside rear bezel!
            g_ctr = cap_sec(-0.47, 0.10, w_mid)
            add_loft(bm, [g_ctr, c_rear_in], mglass, closed_ring=True, cap_start=True)

            # Integrated LED Turn Signal strip on front cap (modern aero & SUV mirrors)
            if st in ("aero", "suv"):
                add_bar_3d(bm, 0.38, 0.28, 0.22, 0.34, 0.14, w_mid - 0.01, w_end + 0.004, mturn)
            return 1

        meta = export_mod_glb(mname, 7, MODF_MIRRORED, os.path.join(mods_dir, mfile), make_mr)
        manifest["mods"].append(meta)

    with open(os.path.join(out_dir, "manifest.json"), "w", encoding="utf-8") as mf:
        json.dump(manifest, mf, indent=2, ensure_ascii=False)
    print(f"Generated {len(manifest['wheels'])} wheels and {len(manifest['mods'])} modular parts.", flush=True)
