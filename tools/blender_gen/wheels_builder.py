# tools/blender_gen/wheels_builder.py
# Wheel unit (tyre, brake disc + caliper, default rim) and small Blender helpers, shared by the body builder.

import bpy
import bmesh
import math
from mathutils import Vector

def clamp(v, a, b):
    return a if v < a else (b if v > b else v)


def smooth01(t):
    t = clamp(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def smoother01(t):
    t = clamp(t, 0.0, 1.0)
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


def lerp(a, b, t):
    return a + (b - a) * t


def bell(u):
    """Smooth C2 compact bell curve on [-1, 1], 1 at 0, 0 outside [-1, 1]."""
    au = abs(u)
    if au >= 1.0:
        return 0.0
    t = 1.0 - au * au
    return t * t


def v_bl(x_left, y_up, z_fwd):
    """Engine coords (x_left, y_up, z_fwd) -> Blender world coords (X=z_fwd, Y=x_left, Z=y_up)."""
    return Vector((float(z_fwd), float(x_left), float(y_up)))


def new_mesh_obj(name, collection, parent=None):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    if parent is not None:
        obj.parent = parent
    return obj, bmesh.new()


def new_empty(name, loc_out, collection, parent=None):
    obj = bpy.data.objects.new(name, None)
    obj.empty_display_size = 0.1
    obj.location = v_bl(*loc_out)
    collection.objects.link(obj)
    if parent is not None:
        obj.parent = parent
    return obj


def ensure_mat_slot(obj, mat):
    for idx, sl in enumerate(obj.material_slots):
        if sl.material == mat:
            return idx
    obj.data.materials.append(mat)
    return len(obj.material_slots) - 1


def finalize_bmesh(obj, bm, subsurf_levels=1, auto_smooth=True):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    for poly in obj.data.polygons:
        poly.use_smooth = auto_smooth
    if subsurf_levels > 0:
        mod = obj.modifiers.new("Subd", 'SUBSURF')
        mod.levels = subsurf_levels
        mod.render_levels = subsurf_levels
        mod.quality = 3


def build_wheel_unit(col, parent_empty, env, axle, mats):
    """Builds left-side wheel unit under WFL / WRL: _Tyre, _Brake (rotor + multi-piston caliper), and default _Rim."""
    c = env.c
    r_tyre = env.r_tyre_f if axle == 0 else env.r_tyre_r
    w_tyre = c["tyre_w_f"] if axle == 0 else c["tyre_w_r"]
    r_rim = c["rim_r_f"] if axle == 0 else c["rim_r_r"]
    prefix = parent_empty.name

    # 1. Tyre (rounded shoulder + tread crown + sidewall profile + rim bead lip)
    tyre_obj, bm = new_mesh_obj(f"{prefix}_Tyre", col, parent=parent_empty)
    tyre_obj.location = (0, 0, 0)
    m_tyre = ensure_mat_slot(tyre_obj, mats["Tyre_Rubber"])
    hw = 0.5 * w_tyre
    # Cross-section profile in (x_local, radius) around full 360 circle
    sec = [
        (-hw * 0.78, r_rim - 0.004),
        (-hw * 0.90, r_rim + 0.014),
        (-hw * 1.00, lerp(r_rim, r_tyre, 0.48)),
        (-hw * 0.97, lerp(r_rim, r_tyre, 0.84)),
        (-hw * 0.84, r_tyre - 0.010),
        (-hw * 0.52, r_tyre - 0.002),
        (0.0,        r_tyre),
        ( hw * 0.52, r_tyre - 0.002),
        ( hw * 0.84, r_tyre - 0.010),
        ( hw * 0.97, lerp(r_rim, r_tyre, 0.84)),
        ( hw * 1.00, lerp(r_rim, r_tyre, 0.48)),
        ( hw * 0.90, r_rim + 0.014),
        ( hw * 0.78, r_rim - 0.004),
    ]
    N_ANG = 48
    rings = []
    for ia in range(N_ANG):
        ang = 2.0 * math.pi * ia / N_ANG
        ca, sa = math.cos(ang), math.sin(ang)
        ring = [bm.verts.new(v_bl(xl, rad * sa, rad * ca)) for (xl, rad) in sec]
        rings.append(ring)
    for ia in range(N_ANG):
        ib = (ia + 1) % N_ANG
        for j in range(len(sec) - 1):
            bm.faces.new((rings[ia][j], rings[ib][j], rings[ib][j + 1], rings[ia][j + 1])).material_index = m_tyre
    finalize_bmesh(tyre_obj, bm, subsurf_levels=1)

    # 2. Brake Disc + Hub Hat (Brake_Disc / Alu_Satin -> rotating) + 6-Piston Caliper (Caliper_Main -> fixed!)
    brk_obj, bm = new_mesh_obj(f"{prefix}_Brake", col, parent=parent_empty)
    brk_obj.location = (0, 0, 0)
    m_disc = ensure_mat_slot(brk_obj, mats["Brake_Disc"])
    m_hat = ensure_mat_slot(brk_obj, mats["Alu_Satin"])
    m_cal = ensure_mat_slot(brk_obj, mats["Caliper_Main"])

    r_disc = r_rim * 0.74
    r_hat = r_rim * 0.34
    x_disc = hw * 0.16   # slightly outboard of center for realistic brake caliper depth behind spokes
    disc_sec = [
        (x_disc + 0.022, 0.035, m_hat),
        (x_disc + 0.022, r_hat * 0.85, m_hat),
        (x_disc + 0.008, r_hat, m_disc),
        (x_disc + 0.008, r_disc, m_disc),
        (x_disc - 0.016, r_disc, m_disc),
        (x_disc - 0.016, r_hat, m_disc),
    ]
    N_D = 36
    drings = []
    for ia in range(N_D):
        ang = 2.0 * math.pi * ia / N_D
        ca, sa = math.cos(ang), math.sin(ang)
        drings.append([bm.verts.new(v_bl(xl, rad * sa, rad * ca)) for (xl, rad, _) in disc_sec])
    for ia in range(N_D):
        ib = (ia + 1) % N_D
        for j in range(len(disc_sec) - 1):
            f = bm.faces.new((drings[ia][j], drings[ib][j], drings[ib][j + 1], drings[ia][j + 1]))
            f.material_index = disc_sec[j + 1][2]

    # Sculpted curved multi-piston caliper straddling the rotor at 2 o'clock / 10 o'clock
    cal_a0 = (-0.42 if axle == 0 else 0.42) + math.pi * 0.5
    N_CA = 10
    cal_r0, cal_r1 = r_hat + 0.012, r_disc + 0.018
    cal_x0, cal_x1 = x_disc - 0.034, x_disc + 0.034
    # Build closed curved box around the rotor arc
    c_prof = [
        (cal_x0, cal_r0), (cal_x1, cal_r0), (cal_x1 + 0.004, 0.5*(cal_r0+cal_r1)),
        (cal_x1, cal_r1), (cal_x0, cal_r1), (cal_x0 - 0.004, 0.5*(cal_r0+cal_r1))
    ]
    c_slices = []
    for i in range(N_CA):
        u = i / (N_CA - 1)
        ang = cal_a0 + (u - 0.5) * 0.92
        ca, sa = math.cos(ang), math.sin(ang)
        taper = 1.0 - 0.14 * ((2.0 * u - 1.0) ** 2)
        sl = []
        for (cx, cr) in c_prof:
            rr = lerp(0.5*(cal_r0+cal_r1), cr, taper)
            sl.append(bm.verts.new(v_bl(cx, rr * sa, rr * ca)))
        c_slices.append(sl)
    for i in range(N_CA - 1):
        for j in range(len(c_prof)):
            jn = (j + 1) % len(c_prof)
            bm.faces.new((c_slices[i][j], c_slices[i + 1][j], c_slices[i + 1][jn], c_slices[i][jn])).material_index = m_cal
    bm.faces.new(list(reversed(c_slices[0]))).material_index = m_cal
    bm.faces.new(c_slices[-1]).material_index = m_cal
    finalize_bmesh(brk_obj, bm, subsurf_levels=1)

    # 3. Default Rim (_Rim) - sculpted split-spoke alloy wheel clear of caliper (cal_x1 = x_disc + 0.038)
    from modules_builder import populate_rim_bmesh
    rim_obj, bm = new_mesh_obj(f"{prefix}_Rim", col, parent=parent_empty)
    rim_obj.location = (0, 0, 0)
    m_rim = ensure_mat_slot(rim_obj, mats["Rim_Main"])
    m_bar = ensure_mat_slot(rim_obj, mats["Rim_Barrel_Dark"])
    populate_rim_bmesh(bm, r_rim, w_tyre * 0.86, x_disc + 0.044, c["default_wheel"], m_rim, m_bar)
    finalize_bmesh(rim_obj, bm, subsurf_levels=1)


class WheelEnv:
    """Adapter: the wheel unit reads tyre sizes from a resolved design."""

    def __init__(self, d):
        self.c = dict(tyre_w_f=d["twf"], tyre_w_r=d["twr"], rim_r_f=d["rimf"], rim_r_r=d["rimr"],
                      default_wheel=d["default_wheel"])
        self.r_tyre_f = d["rf"]
        self.r_tyre_r = d["rr"]
