# tools/blender_gen/interior_builder.py
# Cabin: floor, toe board, dash with cluster binnacle and centre screen, console, steering wheel, seats,
# headliner, parcel shelf. Every dimension is derived from the resolved body (cowl, roof, belt, sill,
# door stations), so the cabin always fits inside the glasshouse: seats under the roof, wheel in front
# of the driver, dash under the windscreen.

import math
import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from wheels_builder import v_bl, new_empty


def _obj(name, col, parent):
    me = bpy.data.meshes.new(name + "_Mesh")
    ob = bpy.data.objects.new(name, me)
    col.objects.link(ob)
    ob.parent = parent
    return ob


def _slot(ob, mat):
    for i, s in enumerate(ob.data.materials):
        if s == mat:
            return i
    ob.data.materials.append(mat)
    return len(ob.data.materials) - 1


def rbox(bm, ctr, size, r, mat, pitch=0.0, segs=3):
    """Rounded box. ctr/size in engine coords (x left, y up, z fwd); pitch tilts the top rearwards (rad)."""
    sx, sy, sz = size
    r = min(r, 0.49 * min(sx, sy, sz))
    before_v = set(bm.verts)
    before_f = set(bm.faces)
    geom = bmesh.ops.create_cube(bm, size=1.0)
    vs = geom["verts"]
    bmesh.ops.scale(bm, vec=Vector((sz, sx, sy)), verts=vs)
    if r > 0.0005:
        edges = list({e for v in vs for e in v.link_edges})
        bmesh.ops.bevel(bm, geom=vs + edges, offset=r, segments=segs, profile=0.5, affect='EDGES',
                        clamp_overlap=True)
    allv = [v for v in bm.verts if v not in before_v]
    for f in bm.faces:
        if f not in before_f:
            f.material_index = mat
            f.smooth = True
    M = Matrix.Translation(v_bl(*ctr)) @ Matrix.Rotation(-pitch, 4, 'Y')
    bmesh.ops.transform(bm, matrix=M, verts=list(allv))
    return allv


def torus(bm, ctr, R, r, mat, pitch=0.0, nu=40, nv=12):
    """Ring in the engine x-y plane (wheel facing +z), tilted by pitch about x."""
    rows = []
    for i in range(nu):
        a = 2 * math.pi * i / nu
        row = []
        for j in range(nv):
            b = 2 * math.pi * j / nv
            rr = R + r * math.cos(b)
            x, y, z = rr * math.cos(a), rr * math.sin(a), r * math.sin(b)
            row.append(bm.verts.new(v_bl(x, y, z)))
        rows.append(row)
    vs = []
    for i in range(nu):
        for j in range(nv):
            a, b_, c, d = rows[i][j], rows[(i + 1) % nu][j], rows[(i + 1) % nu][(j + 1) % nv], rows[i][(j + 1) % nv]
            f = bm.faces.new((a, b_, c, d))
            f.material_index = mat
            f.smooth = True
        vs += rows[i]
    M = Matrix.Translation(v_bl(*ctr)) @ Matrix.Rotation(-pitch, 4, 'Y')
    bmesh.ops.transform(bm, matrix=M, verts=vs)


def _finish(ob, bm):
    bm.normal_update()
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(ob.data)
    bm.free()


def build_interior(col, body, st, mats, y_tray):
    b = body
    D = b.d
    style = D["style"]
    cab = new_empty("Cabin", (0.0, 0.0, 0.0), col)

    hp = {"supercar": 0.11, "fastback_gt": 0.16, "fastback": 0.17, "sedan": 0.22, "hatch": 0.24,
          "suv": 0.30, "offroad": 0.32}[style]
    y_floor = D["y_sill"] + 0.075
    z_cowl = D["z_cowl"]
    y_belt = D["y_belt_f"]

    def x_in(z, y):
        return float(b.X(np.array([z]), np.array([y]))[0]) - 0.075

    # ---- stations
    z_toe = z_cowl - 0.20
    z_dash_front = z_cowl - 0.02
    z_dash_rear = z_cowl - 0.47
    z_hp_f = z_cowl - (1.0 if style == "supercar" else 1.10)
    if st["z_B"] is not None:
        z_hp_f = max(z_hp_f, st["z_B"] + 0.10)
    seats_rear = style != "supercar"
    z_hp_r = z_hp_f - 0.84
    z_rear_limit = D["z_blb"] + (0.30 if not D["is_hatch"] else 0.0)
    if style in ("hatch", "suv", "offroad", "fastback", "fastback_gt"):
        z_rear_limit = max(D["z_tail"] + 0.55, D["z_rhdr"] - 0.25)
    if seats_rear and z_hp_r - 0.32 < z_rear_limit:
        z_hp_r = z_rear_limit + 0.32
        if z_hp_f - z_hp_r < 0.66:
            seats_rear = False
    x_drv = min(0.37, 0.5 * x_in(z_hp_f, y_belt - 0.05))

    def roof_in(x, z):
        return float(b.top_y(np.array([x]), np.array([z]))[0]) - 0.045

    # ---- floor, toe board, rear end
    z_floor_rear = (z_hp_r - 0.42) if seats_rear else (z_hp_f - 0.45)
    if D["is_hatch"] and style not in ("fastback", "fastback_gt"):
        z_floor_rear = D["z_tail"] + 0.30
    xf = min(x_in(z, y_floor + 0.1) for z in np.linspace(z_floor_rear, z_toe, 12))
    fl = _obj("Cabin_Floor", col, cab)
    bm = bmesh.new()
    m = _slot(fl, mats["Carpet"])
    # the floor steps in beside the wheel tubs: a straight plate would come out inside the wheel arch
    def tub(axle):
        zh, yh, R = (D["zF"], D["rf"], D["Raf"]) if axle == 0 else (D["zR"], D["rr"], D["Rar"])
        tuck, tw = (D["tuck_f"], D["twf"]) if axle == 0 else (D["tuck_r"], D["twr"])
        return zh, R + 0.075, float(b.X(np.array([zh]), np.array([yh]))[0]) - tuck - tw - 0.07 - 0.065
    zs = {z_floor_rear, z_toe}
    for ax in (0, 1):
        zh, R, _ = tub(ax)
        zs |= {z for z in (zh - R, zh + R) if z_floor_rear < z < z_toe}
    # behind the seats the under-body tray climbs towards the tail: the boot floor climbs with it
    zs |= {float(z) for z in np.linspace(z_floor_rear, z_toe, 41)}
    zs = sorted(zs)
    zs = [z for i, z in enumerate(zs) if i == 0 or z - zs[i - 1] > 1e-4]

    def y_fl(z):
        return max(y_floor, y_tray(z) + 0.055)
    edge = []
    for z0_, z1_ in zip(zs[:-1], zs[1:]):
        w_ = xf
        for ax in (0, 1):
            zh, R, xl = tub(ax)
            if abs(0.5 * (z0_ + z1_) - zh) < R:
                w_ = min(w_, xl)
        edge += [(w_, z0_), (w_, z1_)]
    def quad(*c):
        f = bm.faces.new([bm.verts.new(v_bl(*q)) for q in c])
        f.material_index = m
    n_ = len(edge) // 2
    for i in range(n_):                                              # one plank between two stations: always flat
        (w, a), (_, c) = edge[2 * i], edge[2 * i + 1]
        ya, yc = y_fl(a), y_fl(c)
        quad((w, ya, a), (-w, ya, a), (-w, yc, c), (w, yc, c))
        quad((w, yc - 0.03, c), (-w, yc - 0.03, c), (-w, ya - 0.03, a), (w, ya - 0.03, a))
        for s in (1, -1):
            q = [(s * w, ya - 0.03, a), (s * w, ya, a), (s * w, yc, c), (s * w, yc - 0.03, c)]
            quad(*(q if s > 0 else q[::-1]))
        nxt = edge[2 * i + 2][0] if i + 1 < n_ else 0.0
        prv = edge[2 * i - 1][0] if i else 0.0
        for o, y, z, d_ in ((nxt, yc, c, 1), (prv, ya, a, -1)):      # end walls where the width steps
            if w > o + 1e-6:
                for s in (1, -1):
                    q = [(s * o, y - 0.03, z), (s * w, y - 0.03, z), (s * w, y, z), (s * o, y, z)]
                    quad(*(q if s * d_ > 0 else q[::-1]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    # transmission tunnel
    rbox(bm, (0.0, y_floor + 0.07, 0.5 * (z_hp_r + z_toe) if seats_rear else 0.5 * (z_hp_f + z_toe)),
         (0.26, 0.16, z_toe - (z_hp_r if seats_rear else z_hp_f) - 0.10), 0.05, m)
    _finish(fl, bm)

    tb = _obj("Toe_Board", col, cab)
    bm = bmesh.new()
    m = _slot(tb, mats["Carpet"])
    y_dash_bot = y_floor + 0.30
    L = math.hypot(z_dash_front - z_toe, y_dash_bot - y_floor)
    ang = math.atan2(z_dash_front - z_toe, y_dash_bot - y_floor)
    x_tyre_in = float(b.X(np.array([D["zF"]]), np.array([D["rf"]]))[0]) - D["tuck_f"] - D["twf"] - 0.07
    xt = xf if z_dash_front < D["zF"] - D["Raf"] - 0.05 else min(xf, x_tyre_in)
    rbox(bm, (0.0, 0.5 * (y_floor + y_dash_bot), 0.5 * (z_toe + z_dash_front) + 0.02),
         (2 * xt, L, 0.03), 0.01, m, pitch=-ang)
    _finish(tb, bm)

    # ---- dash
    y_dash_top = D["y_cowl"] - 0.015
    xd = x_in(z_cowl - 0.25, y_dash_top - 0.05) - 0.005
    da = _obj("Dash_Main", col, cab)
    bm = bmesh.new()
    m = _slot(da, mats["Dash_Soft"])
    # full width only behind the front wheel arch; ahead of it the dash fits between the tyres
    # (with room for the wheelbase / track sliders), so a shorter car never pushes a tyre into it
    z_arch = D["zF"] - D["Raf"] - 0.05
    x_tyre_in = float(b.X(np.array([D["zF"]]), np.array([D["rf"]]))[0]) - D["tuck_f"] - D["twf"] - 0.07
    z_full = min(z_dash_front, z_arch)
    rbox(bm, (0.0, 0.5 * (y_dash_bot + y_dash_top), 0.5 * (z_full + z_dash_rear)),
         (2 * xd, y_dash_top - y_dash_bot, z_full - z_dash_rear), 0.05, m)
    if z_dash_front > z_full + 0.02:
        xn = min(xd, x_tyre_in)
        rbox(bm, (0.0, 0.5 * (y_dash_bot + y_dash_top), 0.5 * (z_dash_front + z_full - 0.04)),
             (2 * xn, y_dash_top - y_dash_bot, z_dash_front - z_full + 0.04), 0.05, m)
    _finish(da, bm)

    bi = _obj("Binnacle", col, cab)
    bm = bmesh.new()
    m = _slot(bi, mats["Dash_Soft"])
    rbox(bm, (x_drv, y_dash_top + 0.035, z_dash_rear + 0.10), (0.36, 0.08, 0.20), 0.03, m)
    _finish(bi, bm)

    sc = _obj("Screen_Cluster", col, cab)
    bm = bmesh.new()
    m = _slot(sc, mats["Screen_UI"])
    rbox(bm, (x_drv, y_dash_top + 0.02, z_dash_rear - 0.005), (0.30, 0.10, 0.012), 0.004, m, pitch=0.25)
    _finish(sc, bm)

    cs = _obj("Center_Screen", col, cab)
    bm = bmesh.new()
    m = _slot(cs, mats["Screen_UI"])
    rbox(bm, (0.0, y_dash_top - 0.06, z_dash_rear - 0.01), (0.26, 0.16, 0.014), 0.005, m, pitch=0.12)
    _finish(cs, bm)

    # ---- console
    co = _obj("Console", col, cab)
    bm = bmesh.new()
    m = _slot(co, mats["Dash_Soft"])
    m2 = _slot(co, mats["Leather_Secondary"])
    z0, z1 = z_hp_f - 0.12, z_dash_rear + 0.05
    rbox(bm, (0.0, y_floor + 0.12, 0.5 * (z0 + z1)), (0.22, 0.24, z1 - z0), 0.04, m)
    rbox(bm, (0.0, y_floor + 0.25, z_hp_f + 0.05), (0.18, 0.05, 0.30), 0.02, m2)
    _finish(co, bm)

    # ---- steering
    y_sw = y_floor + hp + 0.42
    z_sw = z_dash_rear - 0.14
    y_sw = min(y_sw, y_dash_top - 0.02)
    sw = _obj("Steering_Wheel", col, cab)
    bm = bmesh.new()
    m = _slot(sw, mats["Leather_Main"] if "Leather_Main" in mats else mats["Dash_Soft"])
    m2 = _slot(sw, mats["Dash_Soft"])
    torus(bm, (x_drv, y_sw, z_sw), 0.185, 0.016, m, pitch=0.42)
    rbox(bm, (x_drv, y_sw, z_sw + 0.02), (0.11, 0.11, 0.05), 0.02, m2, pitch=0.42)
    for a in (0.0, math.pi, 1.5 * math.pi):
        cx, cy = math.cos(a) * 0.09, math.sin(a) * 0.09
        rbox(bm, (x_drv + cx, y_sw + cy * math.cos(0.42), z_sw + 0.012 - cy * math.sin(0.42)),
             (0.16 if abs(cx) > 0.01 else 0.03, 0.03 if abs(cx) > 0.01 else 0.16, 0.02), 0.008, m2, pitch=0.42)
    _finish(sw, bm)
    scol = _obj("Steering_Column", col, cab)
    bm = bmesh.new()
    m = _slot(scol, mats["Dash_Soft"])
    Lc = 0.30
    rbox(bm, (x_drv, y_sw + 0.06 * math.sin(0.42) + 0.02, z_sw + 0.16), (0.08, 0.08, Lc), 0.03, m, pitch=0.42 - math.pi / 2 + math.pi / 2)
    _finish(scol, bm)

    # ---- seats
    def seat(name, x, z_hp, y_cush, bench_w=None, rear=False):
        ob = _obj(name, col, cab)
        bm = bmesh.new()
        ml = _slot(ob, mats["Leather_Main"])
        ms = _slot(ob, mats["Leather_Secondary"])
        w = bench_w or 0.50
        # cushion (front edge at z_hp + 0.42)
        cz = z_hp + 0.20
        rbox(bm, (x, y_cush - 0.06, cz), (w, 0.14, 0.50), 0.04, ml)
        if not rear:
            for sx in (-1, 1):
                rbox(bm, (x + sx * (w * 0.5 - 0.035), y_cush - 0.02, cz), (0.07, 0.17, 0.46), 0.03, ms)
        # backrest: from cushion rear up, reclined ~22 deg, height fits under the roof
        roof = roof_in(abs(x), z_hp - 0.15)
        hb = max(0.42, min(0.68, roof - 0.12 - y_cush))
        rec = math.radians(22.0 if not rear else 25.0)

        def clear(h_, rest):
            """Does the seat back (and its headrest) stay 25 mm under the roof and the back window?"""
            top = h_ + (0.18 if rest else 0.0)
            zc, yc = z_hp - 0.06 - top * math.sin(rec), y_cush + top * math.cos(rec)
            hw = 0.5 * (min(0.26, w * 0.55) if rest else w)
            for dx_ in (-hw, 0.0, hw):
                for dz_ in (-0.10, 0.0):
                    if yc + 0.02 > roof_in(abs(x + dx_), zc + dz_) + 0.02:
                        return False
            return True
        if rear:
            while hb > 0.36 and not (clear(hb, True) and clear(hb, False)):
                hb -= 0.01
        by = y_cush + 0.5 * hb * math.cos(rec)
        bz = z_hp - 0.06 - 0.5 * hb * math.sin(rec)
        rbox(bm, (x, by, bz), (w, hb, 0.13), 0.045, ml, pitch=rec)
        if not rear:
            for sx in (-1, 1):
                rbox(bm, (x + sx * (w * 0.5 - 0.035), by, bz + 0.03), (0.07, hb * 0.86, 0.17), 0.03, ms, pitch=rec)
        # headrest
        hy = y_cush + hb * math.cos(rec) + 0.08
        hz = z_hp - 0.06 - hb * math.sin(rec) - 0.03
        if hy + 0.09 < roof - 0.02 and (not rear or clear(hb, True)):
            rbox(bm, (x, hy, hz), (min(0.26, w * 0.55), 0.17, 0.10), 0.04, ms, pitch=rec)
        _finish(ob, bm)

    y_cf = y_floor + hp
    seat("Seat_F_L", x_drv, z_hp_f, y_cf)
    seat("Seat_F_R", -x_drv, z_hp_f, y_cf)
    if seats_rear:
        xr = min(x_drv, 0.5 * x_in(z_hp_r, y_belt - 0.05) + 0.02)
        y_cr = y_cf + 0.04
        # keep the head under the roof
        y_cr = min(y_cr, roof_in(xr, z_hp_r - 0.1) - 0.90)
        y_cr = max(y_cr, y_floor + 0.14)
        seat("Seat_R_L", xr, z_hp_r, y_cr, bench_w=0.52, rear=True)
        seat("Seat_R_R", -xr, z_hp_r, y_cr, bench_w=0.52, rear=True)

    # ---- headliner: the roof skin offset inwards, between the headers and the rails
    hl = _obj("Headliner", col, cab)
    bm = bmesh.new()
    m = _slot(hl, mats["Headliner_Alcantara"])
    z0 = D["z_rhdr"] - 0.02
    z1 = D["z_hdr"] + 0.02
    nz, nx = 40, 14
    grid = []
    for i in range(nz + 1):
        z = z0 + (z1 - z0) * i / nz
        s = b.section(z)
        xr_ = float(np.interp(s["uR"], s["u"], s["x"])) - 0.03
        row = []
        for j in range(-nx, nx + 1):
            x = xr_ * j / nx
            y = float(b.top_y(np.array([abs(x)]), np.array([z]))[0]) - 0.035
            row.append(bm.verts.new(v_bl(x, y, z)))
        grid.append(row)
    for i in range(nz):
        for j in range(2 * nx):
            f = bm.faces.new((grid[i][j], grid[i][j + 1], grid[i + 1][j + 1], grid[i + 1][j]))
            f.material_index = m
            f.smooth = True
    _finish(hl, bm)

    # ---- parcel shelf / boot wall (three box sedans and coupes with a deck)
    if not D["is_hatch"] and seats_rear:
        ps = _obj("Parcel_Shelf", col, cab)
        bm = bmesh.new()
        m = _slot(ps, mats["Carpet"])
        za, zb = D["z_blb"] + 0.03, z_hp_r - 0.30
        if zb - za > 0.05:
            yps = D["y_belt_r"] - 0.03
            xs = x_in(0.5 * (za + zb), yps) - 0.02
            rbox(bm, (0.0, yps, 0.5 * (za + zb)), (2 * xs, 0.02, zb - za), 0.008, m)
            xw = xs                                              # the boot wall stands between the wheel tubs
            for ax in (0, 1):
                zh, R, xl = tub(ax)
                if abs(za - zh) < R + 0.02:
                    xw = min(xw, xl)
            yw = max(y_floor, y_tray(za) + 0.055)
            rbox(bm, (0.0, 0.5 * (yw + yps), za + 0.01), (2 * xw, yps - yw, 0.02), 0.008, m)
        _finish(ps, bm)
    return cab, dict(y_floor=y_floor, z_hp_f=z_hp_f, x_drv=x_drv, y_cf=y_cf, z_dash_rear=z_dash_rear)
