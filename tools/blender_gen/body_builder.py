# tools/blender_gen/body_builder.py
# Builds one vehicle body from an archetype:
#
#   proportions.resolve   -> a consistent design (every value inside the measured style windows)
#   body_surface.Body      -> analytic C1 surface (side, front, rear, top charts)
#   body_mesh.build_half   -> one welded, crack-free half mesh with glass / panel / gap labels
#   here                   -> symmetric objects (body, hood, trunk / tailgate, doors, glass), 10 mm sheet
#                             thickness with closed panel edges, hinges, wheels, liners, undertray, engine bay,
#                             cabin, sockets, module bays (.bays.json) and the .glb export.
#
# Naming follows tools/kitbuild.cpp: Pivot_* empties for moving parts, WFL/WFR/WRL/WRR wheel empties,
# SKT_* sockets, Cabin children for the interior, Underbody* / Undertray for the underbody.

import json
import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.geometry import delaunay_2d_cdt
from mathutils.kdtree import KDTree

import body_features as bf
import body_mesh
import body_surface
import proportions
from interior_builder import build_interior, rbox
from materials import create_library_materials
from wheels_builder import WheelEnv, build_wheel_unit, new_empty, v_bl

PK_STATIC, PK_DOOR, PK_HOOD, PK_TRUNK = 0, 1, 2, 3
SHEET = 0.010


# ------------------------------------------------------------------------------------------ mesh helpers
def half_to_mesh(P, T, mask, mode, N=None):
    """mode 'sym': half + mirror welded on x = 0; 'L': left half; 'R': mirrored copy only."""
    sel = np.nonzero(mask)[0]
    Ts = T[sel]
    used = np.unique(Ts)
    remap = -np.ones(len(P), np.int64)
    remap[used] = np.arange(len(used))
    V = P[used].copy() if N is None else np.hstack([P[used], N[used]])
    F = remap[Ts]
    if mode == "R":
        V[:, 0::3] *= -1.0
        F = F[:, ::-1].copy()
    elif mode == "sym":
        n = len(V)
        V2 = V.copy()
        V2[:, 0::3] *= -1.0
        idx = np.arange(2 * n)
        cen = np.nonzero(np.abs(V[:, 0]) < 1e-7)[0]
        idx[n + cen] = cen
        F2 = idx[F[:, ::-1] + n]
        V = np.vstack([V, V2])
        F = np.vstack([F, F2])
        used2 = np.unique(F)
        rm = -np.ones(len(V), np.int64)
        rm[used2] = np.arange(len(used2))
        V = V[used2]
        F = rm[F]
        sel = np.concatenate([sel, sel])
    return V, F, sel


def make_obj(name, col, V, F, mat_ids, mats_list, parent=None, pivot=(0.0, 0.0, 0.0)):
    me = bpy.data.meshes.new(name + "_Mesh")
    px, py, pz = pivot
    verts = [(float(v[2] - pz), float(v[0] - px), float(v[1] - py)) for v in V]
    me.from_pydata(verts, [], [tuple(int(i) for i in f) for f in F])
    for m in mats_list:
        me.materials.append(m)
    me.polygons.foreach_set("material_index", [int(i) for i in mat_ids])
    me.polygons.foreach_set("use_smooth", [True] * len(F))
    me.update()
    # collapse sliver triangles (zero-area CDT leftovers) so the sheet offset has clean normals
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.dissolve_degenerate(bm, dist=1e-4, edges=bm.edges[:])
    bad = [f for f in bm.faces if f.calc_area() < 1e-9]
    if bad:
        bmesh.ops.delete(bm, geom=bad, context='FACES')
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    col.objects.link(ob)
    if parent is not None:
        ob.parent = parent
    return ob


def shell(V, N, F, thickness=SHEET):
    """Closed sheet: outer skin, inner skin along the exact surface normals, rim. Returns V, F, part (0 outer,
    1 inner, 2 rim). (Blender's Solidify takes its normals from the triangles; a needle there throws the inner
    skin out through the paint.)"""
    n = len(V)
    E = {}
    for f in F:
        for k in range(3):
            E[(int(f[k]), int(f[(k + 1) % 3]))] = 1
    rim = []
    for (a, b_) in E:
        if (b_, a) not in E:
            rim += [(b_, a, a + n), (b_, a + n, b_ + n)]
    parts = [np.zeros(len(F), np.int64), np.ones(len(F), np.int64), np.full(len(rim), 2, np.int64)]
    Fs = [np.asarray(F, np.int64), np.asarray(F, np.int64)[:, ::-1] + n]
    if rim:
        Fs.append(np.asarray(rim, np.int64))
    return np.vstack([V, V - N * thickness]), np.vstack(Fs), np.concatenate(parts)


def make_patch_from_fn(host_kind, eval_pt_fn, outward_hint):
    """5x5 BayPatch over (u, v) in [-1, 1]^2 with outward unit normals."""
    G = 5
    pos = [[[0.0, 0.0, 0.0] for _ in range(G)] for _ in range(G)]
    nrm = [[[0.0, 0.0, 0.0] for _ in range(G)] for _ in range(G)]
    eps = 0.02
    oh = Vector(outward_hint).normalized()
    for iv in range(G):
        v = -1.0 + 2.0 * iv / (G - 1)
        for iu in range(G):
            u = -1.0 + 2.0 * iu / (G - 1)
            p = Vector(eval_pt_fn(u, v))
            tu = Vector(eval_pt_fn(u + eps, v)) - Vector(eval_pt_fn(u - eps, v))
            tv = Vector(eval_pt_fn(u, v + eps)) - Vector(eval_pt_fn(u, v - eps))
            n = tu.cross(tv)
            if n.length < 1e-9:
                n = oh.copy()
            else:
                n.normalize()
                if n.dot(oh) < 0.0:
                    n = -n
            pos[iv][iu] = [round(p.x, 5), round(p.y, 5), round(p.z, 5)]
            nrm[iv][iu] = [round(n.x, 5), round(n.y, 5), round(n.z, 5)]
    return {"valid": 1, "host_kind": host_kind, "pos": pos, "nrm": nrm}


def _cr_row(f, G=5):
    """Catmull-Rom weights of the 5 grid nodes at grid coordinate f (same clamping as BayPatch::eval)."""
    x = min(max(f, 0.0), G - 1 - 1e-6)
    i1 = min(G - 2, int(x))
    t = x - i1
    w = (0.5 * (-t + 2 * t * t - t ** 3), 0.5 * (2 - 5 * t * t + 3 * t ** 3),
         0.5 * (t + 4 * t * t - 3 * t ** 3), 0.5 * (-t * t + t ** 3))
    row = np.zeros(G)
    for j in range(4):
        row[min(max(i1 - 1 + j, 0), G - 1)] += w[j]
    return row


def conform_patch(patch, eval_pt_fn, margin=0.0008, n=15):
    """The engine interpolates the 5x5 nodes with Catmull-Rom; on a wrapped corner that curve cuts under
    the skin (up to 2-3 cm on a full-width rear bar). Fit the nodes by least squares to the exact surface,
    then lift them along their normals until the interpolated patch lies on or just outside the skin
    everywhere, so a module never has paint poking through it."""
    G = 5
    ts = np.linspace(-1.0, 1.0, n)
    Eg = np.array([[eval_pt_fn(u, v) for u in ts] for v in ts], dtype=float)      # (v, u, 3)
    tu = np.gradient(Eg, axis=1)
    tv = np.gradient(Eg, axis=0)
    Nn = np.cross(tu, tv).reshape(-1, 3)
    oh = np.array(patch["nrm"][2][2])
    Nn /= np.linalg.norm(Nn, axis=1, keepdims=True).clip(1e-12)
    Nn[np.einsum("ij,j->i", Nn, oh) < 0] *= -1.0
    E = Eg.reshape(-1, 3)
    rows = [_cr_row((t + 1.0) * 0.5 * (G - 1)) for t in ts]
    W = np.array([np.outer(rv, ru).ravel() for rv in rows for ru in rows])      # (n*n, 25), node k = iv*5+iu
    X = np.linalg.lstsq(W, E, rcond=None)[0]
    NN = np.array(patch["nrm"]).reshape(-1, 3)
    colw = W.sum(axis=0) + 1e-9
    for _ in range(60):
        sd = np.einsum("ij,ij->i", W @ X - E, Nn)
        deficit = np.maximum(0.0, margin - sd)
        if deficit.max() < 2e-5:
            break
        X += NN * (1.3 * (np.abs(W).T @ deficit) / np.abs(W).sum(axis=0).clip(1e-9))[:, None]
    P = X.reshape(G, G, 3)
    patch["pos"] = [[[round(float(c), 5) for c in P[iv][iu]] for iu in range(G)] for iv in range(G)]
    return patch


def lerp(a, b, t):
    return a + (b - a) * t


# ------------------------------------------------------------------------------------------ main
def build_vehicle_archetype(cfg, out_glb_path, out_bays_path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    col = bpy.context.scene.collection
    mats = create_library_materials(paint_rgb=cfg["paint"], leather_rgb=cfg["leather"], caliper_rgb=cfg["caliper"])

    d, notes = proportions.resolve(cfg)
    for n in notes:
        print(f"  [{cfg['slug']}] solver: {n}", flush=True)
    b = body_surface.Body(d)
    P, T, L, st, charts, N = body_mesh.build_half(b)
    style = d["style"]
    is_hatch = d["is_hatch"]
    four = st["z_B"] is not None

    # ---------------------------------------------------------------- panels
    paint, jamb, gapm = mats["Paint_Body"], mats["Door_Jamb_Paint"], mats["Panel_Gap"]
    card = mats["Leather_Secondary"]
    black = mats["Plastic_Black_Gloss"]

    def panel(name, labels, mode, inner, parent=None, pivot=(0, 0, 0)):
        mask = np.isin(L, labels)
        if not mask.any():
            return None
        V, F, sel = half_to_mesh(P, T, mask, mode, N)
        V, F, part = shell(V[:, :3], V[:, 3:], F)
        return make_obj(name, col, V, F, part, [paint, inner, gapm], parent, pivot)

    def glass(name, glab, flab, gmat, mode, parent=None, pivot=(0, 0, 0)):
        mask = np.isin(L, [glab, flab])
        if not mask.any():
            return None
        V, F, sel = half_to_mesh(P, T, mask, mode)
        mid = np.where(L[sel] == glab, 0, 1)
        return make_obj(name, col, V, F, mid, [gmat, black], parent, pivot)

    def hinge_top(labels, front=True):
        """Hinge point of a lid: its front-most (max z) vertex near the centre line."""
        m = np.isin(L, labels)
        idx = np.unique(T[m])
        Q = P[idx]
        Q = Q[Q[:, 0] < 0.06] if (Q[:, 0] < 0.06).any() else Q
        k = int(np.argmax(Q[:, 2])) if front else int(np.argmin(Q[:, 2]))
        return (0.0, float(Q[k, 1]) - 0.012, float(Q[k, 2]) - (0.012 if front else -0.012))

    panel("Body", ["body"], "sym", jamb)

    # flange behind every shut line, as on a real door frame: looking into a gap ends on dark metal, not in the cabin
    gv = np.unique(T[L == "gap"])
    if len(gv):
        kd = KDTree(len(gv))
        for k, i in enumerate(gv):
            kd.insert(Vector(P[i]), k)
        kd.balance()
        dist = np.array([kd.find(Vector(p))[2] for p in P]) - 0.016
        dist[np.abs(dist) < 1e-4] = 1e-4
        glassy = np.array([str(l).startswith(("glass", "frit")) for l in L])
        Q, cut, Tf = [q for q in P - N * (SHEET + 0.0035)], {}, []

        def mid(a, b_):                                    # cut at the distance itself: a straight edge, no teeth
            k = (min(a, b_), max(a, b_))
            if k not in cut:
                t = dist[k[0]] / (dist[k[0]] - dist[k[1]])
                cut[k] = len(Q)
                Q.append(Q[k[0]] + (Q[k[1]] - Q[k[0]]) * t)
            return cut[k]
        for tri in T[(dist[T] < 0).any(axis=1) & ~glassy]:
            poly = []
            for k in range(3):
                a, b_ = int(tri[k]), int(tri[(k + 1) % 3])
                if dist[a] < 0:
                    poly.append(a)
                if (dist[a] < 0) != (dist[b_] < 0):
                    poly.append(mid(a, b_))
            Tf += [(poly[0], poly[k], poly[k + 1]) for k in range(1, len(poly) - 1)]
        Tf = np.array(Tf, np.int64)
        V, F, sel = half_to_mesh(np.array(Q), Tf, np.ones(len(Tf), bool), "sym")
        make_obj("Body_Flange", col, V, F, np.zeros(len(F), np.int64), [gapm])

    # hood
    hp = hinge_top(["hood"], front=False)
    piv = new_empty("Pivot_Hood", hp, col)
    panel("Hood", ["hood"], "sym", jamb, piv, hp)

    # trunk lid / tailgate / engine cover
    tr_name = "Tailgate" if is_hatch else ("Engine_Cover" if style == "supercar" else "Trunk_Lid")
    tp = hinge_top(["trunk"], front=True)
    pivt = new_empty(f"Pivot_{tr_name}", tp, col)
    panel(tr_name, ["trunk"], "sym", jamb, pivt, tp)

    # glass
    glass("Glass_Windscreen", "glass_ws", "frit_ws", mats["Glass_Windscreen"], "sym")
    if is_hatch:
        glass("Glass_Rear", "glass_bk", "frit_bk", mats["Glass_Windscreen"], "sym", pivt, tp)
    else:
        glass("Glass_Rear", "glass_bk", "frit_bk", mats["Glass_Windscreen"], "sym")

    # doors (+ their glass) on both sides
    door_defs = [("Door_F", "door_f", "glass_sf", "frit_sf")]
    if four:
        door_defs.append(("Door_R", "door_r", "glass_sr", "frit_sr"))
    for base, lab, gl, fr in door_defs:
        m = L == lab
        idx = np.unique(T[m])
        Q = P[idx]
        zmax = float(Q[:, 2].max())
        front = Q[Q[:, 2] > zmax - 0.03]
        xh = float(front[:, 0].max()) - 0.012
        yh = float(0.5 * (Q[:, 1].min() + Q[:, 1].max()))
        for side, mode in ((1, "L"), (-1, "R")):
            suf = "_L" if side > 0 else "_R"
            pv = (side * xh, yh, zmax - 0.01)
            pe = new_empty(f"Pivot_{base}{suf}", pv, col)
            panel(f"{base}{suf}", [lab], mode, card, pe, pv)
            glass(f"Glass_{base}{suf}", gl, fr, mats["Glass_Side"], mode, pe, pv)
            zr = (st["z_B"] if four and base == "Door_F" else st["z_dr"]) + 0.155
            Vh, Fh = door_handle(b, zr, float(b.y_e(zr)) - 0.105, side)
            make_obj(f"Handle_{base}{suf}", col, Vh, Fh, np.zeros(len(Fh), np.int64),
                     [mats["Chrome"] if style in ("sedan", "fastback") else paint], pe, pv)
    for side, mode in ((1, "L"), (-1, "R")):
        glass(f"Glass_Quarter{'_L' if side > 0 else '_R'}", "glass_sq", "frit_sq", mats["Glass_Side"], mode)

    # ---------------------------------------------------------------- wheels
    def x_flank(z, y):
        return float(b.X(np.array([z]), np.array([y]))[0])

    x_hub_f = x_flank(b.zF, d["rf"]) - d["tuck_f"] - 0.5 * d["twf"]
    x_hub_r = x_flank(b.zR, d["rr"]) - d["tuck_r"] - 0.5 * d["twr"]
    hubs = {"WFL": (x_hub_f, d["rf"], b.zF), "WFR": (-x_hub_f, d["rf"], b.zF),
            "WRL": (x_hub_r, d["rr"], b.zR), "WRR": (-x_hub_r, d["rr"], b.zR)}
    wenv = WheelEnv(d)
    for wn, hpos in hubs.items():
        emp = new_empty(wn, hpos, col)
        if wn in ("WFL", "WRL"):
            build_wheel_unit(col, emp, wenv, 0 if wn == "WFL" else 1, mats)

    # ---------------------------------------------------------------- underbody: liners, tray, bays
    build_liners(col, b, d, mats, x_hub_f, x_hub_r)
    build_undertray(col, b, d, mats, x_hub_f, x_hub_r)
    build_engine_bay(col, b, d, st, mats, P, T, L, style)

    # ---------------------------------------------------------------- interior
    cab, ii = build_interior(col, b, st, mats, lambda z: tray_y(b, d, z))

    # ---------------------------------------------------------------- bays + sockets
    bays = compute_bays(b, d, st, is_hatch)
    hl = bays["BAY_HEADLAMP"]["pos"][2][2]
    hn = bays["BAY_HEADLAMP"]["nrm"][2][2]
    tl = bays["BAY_TAILLAMP"]["pos"][2][2]
    tn = bays["BAY_TAILLAMP"]["nrm"][2][2]
    ex = rear_point(b, 0.52, 0.10)
    sockets = [
        ("SKT_COM", (0.0, d["rf"] + 0.14, 0.05 * d["WB"])),
        ("SKT_Camera_Driver", (ii["x_drv"], ii["y_cf"] + 0.70, ii["z_hp_f"] - 0.02)),
        ("SKT_Camera_Hood", (0.0, d["y_cowl"] + 0.08, d["z_cowl"] + 0.12)),
        ("SKT_Light_Headlamp_L", tuple(hl[k] - 0.05 * hn[k] for k in range(3))),
        ("SKT_Light_Headlamp_R", (-(hl[0] - 0.05 * hn[0]), hl[1] - 0.05 * hn[1], hl[2] - 0.05 * hn[2])),
        ("SKT_Light_Taillamp_L", tuple(tl[k] - 0.05 * tn[k] for k in range(3))),
        ("SKT_Light_Taillamp_R", (-(tl[0] - 0.05 * tn[0]), tl[1] - 0.05 * tn[1], tl[2] - 0.05 * tn[2])),
        ("SKT_Exhaust_0_L_Out", (ex[0], ex[1], ex[2] + 0.01)),
        ("SKT_Exhaust_0_R_Out", (-ex[0], ex[1], ex[2] + 0.01)),
    ]
    for sn, sp in sockets:
        new_empty(sn, sp, col)

    os.makedirs(os.path.dirname(out_bays_path), exist_ok=True)
    with open(out_bays_path, "w", encoding="utf-8") as fh:
        json.dump({"slug": cfg["slug"], "name": cfg["name"], "desc": cfg["desc"],
                   "default_wheel": cfg["default_wheel"], "default_mods": cfg["default_mods"],
                   "bays": bays}, fh, indent=2, ensure_ascii=False)

    # exact normals of the left half (x, y, z, nx, ny, nz per vertex): tools/kitbuild.cpp gives them to the skin
    np.hstack([P, N]).astype("<f4").tofile(os.path.splitext(out_glb_path)[0] + ".nrm")

    os.makedirs(os.path.dirname(out_glb_path), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=out_glb_path, export_format='GLB', export_yup=True, export_apply=True,
                              export_normals=True, export_materials='EXPORT')
    print(f"Exported {cfg['name']} -> {out_glb_path} & {out_bays_path}", flush=True)


# ------------------------------------------------------------------------------------------ underbody
def arch_outline(b, d, axle, grow=0.0, n=40):
    """Arch lip in (z, y): rear foot -> top -> front foot."""
    zh = b.zF if axle == 0 else b.zR
    yh = d["rf"] if axle == 0 else d["rr"]
    R = (d["Raf"] if axle == 0 else d["Rar"]) + grow
    p = 2.0 + 1.4 * d["arch_trap"]
    pts = [(zh - R, float(b.y_low(zh - R)) - 0.01)]
    for k in range(n + 1):
        t = math.pi * (1.0 - k / n)
        c, s = math.cos(t), math.sin(t)
        rr = 1.0 / (abs(c) ** p + abs(s) ** p) ** (1.0 / p)
        pts.append((zh + R * c * rr, yh + R * s * rr))
    pts.append((zh + R, float(b.y_low(zh + R)) - 0.01))
    return pts


def build_liners(col, b, d, mats, x_hub_f, x_hub_r):
    for axle, xh, tw in ((0, x_hub_f, d["twf"]), (1, x_hub_r, d["twr"])):
        pts = arch_outline(b, d, axle, grow=0.0)
        x_in = xh - 0.5 * tw - 0.07
        for side, suf in ((1, "L"), (-1, "R")):
            name = f"Underbody_Liner_{'F' if axle == 0 else 'R'}{suf}"
            me = bpy.data.meshes.new(name + "_Mesh")
            bm = bmesh.new()
            outer, inner = [], []
            for z, y in pts:
                xo = float(b.X(np.array([min(max(z, b.z_rc), b.z_fc)]), np.array([max(y, float(b.y_low(z)))]))[0]) - 0.012
                outer.append(bm.verts.new(v_bl(side * xo, y, z)))
                inner.append(bm.verts.new(v_bl(side * x_in, y, z)))
            for k in range(len(pts) - 1):
                f = bm.faces.new((outer[k], outer[k + 1], inner[k + 1], inner[k]) if side > 0 else
                                 (outer[k], inner[k], inner[k + 1], outer[k + 1]))
                f.smooth = True
            # inner wall closing the tub
            try:
                bm.faces.new(inner if side > 0 else list(reversed(inner)))
            except ValueError:
                pass
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            # normals must face the wheel (inwards of the tub)
            bm.to_mesh(me)
            bm.free()
            me.materials.append(mats["Wheelhouse_Liner"])
            ob = bpy.data.objects.new(name, me)
            col.objects.link(ob)
            mod = ob.modifiers.new("Sheet", 'SOLIDIFY')
            mod.thickness = 0.004


def door_handle(b, z0, y0, side):
    """Flush pull handle: a slim dome that follows the flank, 1.2 mm clear of the sheet. Returns V, F."""
    RI, SE = 8, 40
    rows = [(math.sin(0.5 * math.pi * i / RI), math.cos(0.5 * math.pi * i / RI)) for i in range(RI + 1)]
    q, h = [], []
    for r, c in rows:
        for k in range(SE):
            a = 2.0 * math.pi * k / SE
            ca, sa = math.cos(a), math.sin(a)
            q.append((0.095 * r * math.copysign(abs(ca) ** 0.62, ca), 0.0145 * r * math.copysign(abs(sa) ** 0.80, sa)))
            h.append(0.0012 + 0.0125 * c ** 0.8)
    q, h = np.array(q), np.array(h)
    z, y = z0 + q[:, 0], y0 + q[:, 1]
    e = 0.002
    xz = (b.X(z + e, y) - b.X(z - e, y)) / (2 * e)
    xy = (b.X(z, y + e) - b.X(z, y - e)) / (2 * e)
    n = np.stack([np.ones_like(z), -xy, -xz], axis=1)
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    V = np.stack([b.X(z, y), y, z], axis=1) + n * h[:, None]
    F = []
    for i in range(RI):
        for k in range(SE):
            p, o = i * SE + k, i * SE + (k + 1) % SE
            if i:
                F.append((p, o, o + SE))
            F.append((p, o + SE, p + SE))
    V = np.vstack([V[:1], V[SE:]])                                    # the first ring is one point
    F = np.maximum(np.array(F) - SE + 1, 0)
    if side < 0:
        V[:, 0] *= -1.0
    t = V[F]
    out = np.einsum("ij,ij->i", np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), np.tile([float(side), 0.0, 0.0], (len(F), 1)))
    if out.sum() < 0:
        F = F[:, ::-1]
    return V, F


def tray_y(b, d, z):
    """Height of the flat under-body tray: level with the sills, rising to the chin and to the tail."""
    if z > b.z_fc:
        return lerp(float(b.y_low(b.z_fc)), d["y_chin"], min(1.0, (z - b.z_fc) / max(0.05, d["z_nose"] - b.z_fc))) + 0.015
    if z < b.z_rc:
        return lerp(float(b.y_low(b.z_rc)), d["y_tail_bot"], min(1.0, (b.z_rc - z) / max(0.05, b.z_rc - d["z_tail"]))) + 0.015
    return float(b.y_low(z)) + 0.015


def build_undertray(col, b, d, mats, x_hub_f, x_hub_r):
    """Flat floor pan following the lower edge of the body, with wheel cut-outs."""
    pts = []
    # front chin (centre -> corner)
    for ph in np.linspace(1.0, 0.0, 30):
        p = b.front.points(ph, np.array([0.0]))[0]
        pts.append((max(0.0, p[0] - 0.012), p[2] - 0.012))
    zs = np.linspace(b.z_fc, b.z_rc, 160)
    for z in zs:
        x = float(b.X(np.array([z]), np.array([float(b.y_low(z)) + 0.005]))[0]) - 0.02
        for axle, xh, tw in ((0, x_hub_f, d["twf"]), (1, x_hub_r, d["twr"])):
            zh = b.zF if axle == 0 else b.zR
            R = (d["Raf"] if axle == 0 else d["Rar"]) + 0.02
            if abs(z - zh) < R:
                x = min(x, xh - 0.5 * tw - 0.07 - 0.008)
        pts.append((x, z))
    for ph in np.linspace(0.0, 1.0, 30):
        p = b.rear.points(ph, np.array([0.0]))[0]
        pts.append((max(0.0, p[0] - 0.012), p[2] + 0.012))
    half = np.array(pts)
    full = np.vstack([half, (half[::-1] * np.array([-1.0, 1.0]))[1:-1]])
    vin = [Vector((float(x), float(z))) for x, z in full]
    n = len(vin)
    edges = [(i, (i + 1) % n) for i in range(n)]
    out = delaunay_2d_cdt(vin, edges, [list(range(n))], 1, 1e-6, True)
    ov, of = out[0], out[2]

    me = bpy.data.meshes.new("Undertray_Mesh")
    verts = [tuple(v_bl(v[0], tray_y(b, d, v[1]), v[1])) for v in ov]
    faces = [tuple(f) for f in of]
    me.from_pydata(verts, [], faces)
    me.materials.append(mats["Undertray"])
    me.materials.append(mats["Carpet"])        # the inner face is seen through the gaps beside the boot floor
    for p in me.polygons:
        if p.normal.z > 0:
            p.flip()
    ob = bpy.data.objects.new("Undertray", me)
    col.objects.link(ob)
    mod = ob.modifiers.new("Sheet", 'SOLIDIFY')
    mod.thickness = 0.006
    mod.material_offset = 1


def build_engine_bay(col, b, d, st, mats, P, T, L, style):
    """Dark tub under the hood (and under the trunk lid / engine cover) so an opened lid never shows
    the inside of the car or the ground."""
    def tub(name, za, zb, mat, depth_floor, lamp=None):
        xs = []
        for z in np.linspace(za, zb, 8):
            xs.append(float(b.x_e(z)) - 0.10)
        xw = max(0.2, min(xs))
        ytop = min(float(b.top_y(np.array([0.0]), np.array([z]))[0]) for z in np.linspace(za, zb, 8)) - 0.03
        ybot = depth_floor
        if ytop - ybot < 0.08:
            return
        me = bpy.data.meshes.new(name + "_Mesh")
        bm = bmesh.new()
        # open-top box over a plan outline; it steps in between the lamp pockets (lamp = inner x, rear z)
        half = [(xw, za), (xw, zb)]
        if lamp and lamp[0] < xw and za + 0.05 < lamp[1] < zb:
            half = [(xw, za), (xw, lamp[1]), (lamp[0], lamp[1]), (lamp[0], zb)]
        plan = half + [(-x, z) for x, z in reversed(half)]
        lo = [bm.verts.new(v_bl(x, ybot, z)) for x, z in plan]
        hi = [bm.verts.new(v_bl(x, ytop, z)) for x, z in plan]
        n = len(half)
        for i in range(n - 1):                                   # floor strips
            if abs(half[i][1] - half[i + 1][1]) > 1e-6:
                x = min(half[i][0], half[i + 1][0])
                bm.faces.new([bm.verts.new(v_bl(sx * x, ybot, z)) for sx, z in
                              ((-1, half[i][1]), (1, half[i][1]), (1, half[i + 1][1]), (-1, half[i + 1][1]))])
        for i in range(len(plan)):
            j = (i + 1) % len(plan)
            bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        for f in bm.faces:
            f.normal_flip()
        bm.to_mesh(me)
        bm.free()
        me.materials.append(mat)
        ob = bpy.data.objects.new(name, me)
        col.objects.link(ob)

    # engine bay / frunk: between the hood hinge and the front bumper
    mh = L == "hood"
    Q = P[np.unique(T[mh])]
    za, zb = float(Q[:, 2].min()) + 0.02, float(Q[:, 2].max()) - 0.04
    lb = [front_point(b, s, t) for s in (0.46, 0.71, 0.96) for t in (0.55, 0.72, 0.90)]      # the lamp bay
    tub("Underbody_Engine_Bay", za, zb, mats["Plastic_Black_Satin"], d["y_sill"] + 0.10,
        lamp=(min(p[0] for p in lb) - 0.03, min(p[2] for p in lb) - 0.30))
    mt = L == "trunk"
    if mt.any():
        Q = P[np.unique(T[mt])]
        za, zb = float(Q[:, 2].min()) + 0.03, float(Q[:, 2].max()) - 0.03
        if not d["is_hatch"]:
            tub("Underbody_Trunk_Tub", za, zb, mats["Carpet"] if style != "supercar" else mats["Plastic_Black_Satin"],
                d["y_sill"] + 0.12)


# ------------------------------------------------------------------------------------------ bays
def front_point(b, s, vf):
    ec = b.front
    tau = min(max(vf, 0.0), 1.0)
    xr = float(b.X(np.array([ec.z_end]), np.array([ec.y_side(tau)]))[0]) * 0.94
    p, _ = ec.eval_xt(abs(s) * xr, tau)
    return (math.copysign(float(p[0]), s if s != 0 else 1.0), float(p[1]), float(p[2]))


def rear_point(b, s, vf):
    ec = b.rear
    tau = min(max(vf, 0.0), 1.0)
    xr = float(b.X(np.array([ec.z_end]), np.array([ec.y_side(tau)]))[0]) * 0.94
    p, _ = ec.eval_xt(abs(s) * xr, tau)
    return (math.copysign(float(p[0]), s if s != 0 else 1.0), float(p[1]), float(p[2]))


def compute_bays(b, d, st, is_hatch):
    bays = {}
    _raw = globals()["make_patch_from_fn"]

    def make_patch_from_fn(host_kind, fn, hint, margin=0.0008):          # noqa: shadow on purpose
        return conform_patch(_raw(host_kind, fn, hint), fn, margin=margin)
    bays["BAY_HEADLAMP"] = make_patch_from_fn(
        PK_STATIC, lambda u, v: front_point(b, lerp(0.46, 0.96, 0.5 * (u + 1)), lerp(0.55, 0.90, 0.5 * (v + 1))),
        (0.20, 0.12, 1.0))
    # the grille never overlaps the bumper bay (0.05-0.32)
    glo, ghi = (0.36, 0.86) if d["style"] != "supercar" else (0.36, 0.72)
    bays["BAY_GRILLE"] = make_patch_from_fn(
        PK_STATIC, lambda u, v: front_point(b, 0.44 * u, lerp(glo, ghi, 0.5 * (v + 1))), (0.0, 0.05, 1.0))
    bays["BAY_BUMPER_F"] = make_patch_from_fn(
        PK_STATIC, lambda u, v: front_point(b, 0.88 * u, lerp(0.05, 0.32, 0.5 * (v + 1))), (0.0, -0.05, 1.0))
    bays["BAY_BUMPER_R"] = make_patch_from_fn(
        PK_STATIC, lambda u, v: rear_point(b, 0.86 * u, lerp(0.06, 0.30 if b.gate else 0.36, 0.5 * (v + 1))), (0.0, -0.10, -1.0))
    # a tailgate that comes down the rear face carries the lamps with it
    pk_rear = PK_TRUNK if b.gate else PK_STATIC
    bays["BAY_TAILLAMP"] = make_patch_from_fn(
        pk_rear, lambda u, v: rear_point(b, lerp(0.46, 0.90, 0.5 * (u + 1)), lerp(0.52, 0.74, 0.5 * (v + 1))),
        (0.18, 0.08, -1.0))
    bays["BAY_TAILBAR"] = make_patch_from_fn(
        pk_rear, lambda u, v: rear_point(b, 0.88 * u, lerp(0.54, 0.72, 0.5 * (v + 1))), (0.0, 0.06, -1.0))

    def top(x, z):
        return (float(x), float(b.top_y(np.array([abs(x)]), np.array([z]))[0]), float(z))

    # hood centre
    z_hr = d["z_cowl"] + 0.10
    z_hf = b.z_nose_top - 0.10

    def hood(u, v):
        z = lerp(z_hr, z_hf, lerp(0.18, 0.78, 0.5 * (v + 1)))
        return top(0.40 * u * (float(b.x_e(z)) - 0.06), z)
    bays["BAY_HOOD"] = make_patch_from_fn(PK_HOOD, hood, (0.0, 1.0, 0.15))

    def deck(u, v):
        z0 = b.z_tail_top + 0.06
        z1 = min(z0 + 0.22, d["z_blb"] - 0.08) if not is_hatch else z0 + 0.18
        if z1 < z0 + 0.10:
            z1 = z0 + 0.12
        z = lerp(z0, z1, 0.5 * (v + 1))
        return top(0.84 * u * (float(b.x_e(z)) - 0.08), z)
    # spoilers are wide flat modules with coarse triangles that ride the body's shape sliders; 4 mm of
    # clearance keeps their chords above a roof or deck that the sliders bend
    bays["BAY_SPOILER_DECK"] = make_patch_from_fn(PK_TRUNK, deck, (0.0, 1.0, -0.15), margin=0.004)

    def roof(u, v):
        z = lerp(d["z_rhdr"] + 0.06, d["z_rhdr"] + 0.24, 0.5 * (v + 1))
        s = b.section(z)
        xr = float(np.interp(s["uR"], s["u"], s["x"])) - 0.06
        return top(0.9 * u * xr, z)
    bays["BAY_SPOILER_ROOF"] = make_patch_from_fn(PK_TRUNK if is_hatch else PK_STATIC, roof, (0.0, 1.0, -0.10),
                                                  margin=0.004)

    def mirror(u, v):
        # a vertical plane at the door's belt (like a sail panel): x does not follow the shoulder roll,
        # so the mirror module is never bent over it. It stands at the front corner of the side glass.
        z = min(st["z_df"] - 0.13, d["z_cowl"] - d["ws_wrap"] - 0.13) + 0.085 * u
        yc = float(b.y_e(z)) - 0.045
        y = yc + 0.065 + 0.11 * v
        x = float(b.X(np.array([z]), np.array([yc]))[0]) + 0.002
        return (x, y, z)
    bays["BAY_MIRROR"] = make_patch_from_fn(PK_DOOR, mirror, (1.0, 0.15, 0.0))
    return bays
