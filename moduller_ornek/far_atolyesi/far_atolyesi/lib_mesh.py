# Mesh helpers shared by the module generators: every surface is a structured quad grid, a swept
# tube or a surface of revolution. No booleans, no fills: clean topology by construction.
import bpy, bmesh, math
from mathutils import Vector


def principled(name, color, metallic=0.0, rough=0.5, transmission=0.0, ior=1.5, emission=None,
               coat=0.0, spec=0.5):
    m = bpy.data.materials.get(name)
    if m:
        return m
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
        b.inputs['Emission Strength'].default_value = 0.0   # lamps start off
    if transmission > 0:
        m.surface_render_method = 'DITHERED'
    return m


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
    (col or bpy.context.scene.collection).objects.link(ob)
    bm = bmesh.new(); bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me); bm.free()
    me.shade_smooth()
    me.set_sharp_from_angle(angle=math.radians(sharp_deg))
    return ob


def solidify_away(ob, thickness, away, even=True):
    """solidify an open surface so the new wall lies on the side `away`"""
    n = sum((p.normal * p.area for p in ob.data.polygons), Vector())
    sm = ob.modifiers.new('wall', 'SOLIDIFY'); sm.thickness = thickness
    sm.offset = 1.0 if n.dot(away) > 0 else -1.0
    sm.use_even_offset = even; sm.use_rim = True
    return sm


def grid_faces(nu, nv, base=0):
    f = []
    for i in range(nu):
        for j in range(nv):
            f.append((base + i * (nv + 1) + j, base + (i + 1) * (nv + 1) + j, base + (i + 1) * (nv + 1) + j + 1, base + i * (nv + 1) + j + 1))
    return f


def sweep(path, section, closed=False, up=Vector((1, 0, 0)), caps=True):
    """tube along path; section: 2D points (a, b) in the frame (N, B), B starts as `up` and is
    parallel-transported. Open tubes get triangle caps to the section's centre."""
    n = len(path)
    T = []
    for i in range(n):
        a = path[(i - 1) % n] if (closed or i > 0) else path[i]
        b = path[(i + 1) % n] if (closed or i < n - 1) else path[i]
        T.append((b - a).normalized())
    B = (up - up.dot(T[0]) * T[0]).normalized()
    verts, ns = [], len(section)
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
        for end, flip in ((0, True), (n - 1, False)):
            c = len(verts)
            ring = [end * ns + k for k in range(ns)]
            verts.append(sum((verts[r] for r in ring), Vector()) / ns)
            for k in range(ns):
                tri = (ring[k], ring[(k + 1) % ns], c)
                faces.append(tri[::-1] if flip else tri)
    return verts, faces


def rounded_rect(w, h, r, seg=4, tilt=0.0):
    r = min(r, w / 2 * 0.999, h / 2 * 0.999)
    pts = []
    for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        for s in range(seg + 1):
            a = math.radians(a0 + 90 * s / seg)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    c, s_ = math.cos(tilt), math.sin(tilt)
    return [(x * c - y * s_, x * s_ + y * c) for x, y in pts]


def lathe(profile, centre, axis_seg=56, axis=None):
    """surface of revolution around `axis` (default +X) through centre; profile (x along axis, r).
    r == 0 at an end closes it with a pole."""
    ax = (axis or Vector((1, 0, 0))).normalized()
    u = Vector((0, 0, 1)) if abs(ax.z) < 0.9 else Vector((0, 1, 0))
    e1 = ax.cross(u).normalized(); e2 = ax.cross(e1).normalized()
    verts, faces, rings = [], [], []
    for (x, r) in profile:
        if r <= 1e-7:
            rings.append([len(verts)]); verts.append(centre + ax * x)
        else:
            ring = []
            for k in range(axis_seg):
                a = 2 * math.pi * k / axis_seg
                ring.append(len(verts)); verts.append(centre + ax * x + (e1 * math.cos(a) + e2 * math.sin(a)) * r)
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


def lathe_loop(profile, centre, axis_seg=56, axis=None):
    """closed ring solid: the profile is a closed loop (last connects to first)"""
    v, f = lathe(profile, centre, axis_seg, axis)
    n = axis_seg
    last = (len(profile) - 1) * n
    for k in range(n):
        k1 = (k + 1) % n
        f.append((last + k, last + k1, k1, k))
    return v, f


def offset_loop(pts, d):
    """offset a closed counter-clockwise (y, z) loop outwards by d"""
    n = len(pts); out = []
    for i in range(n):
        a, b = pts[i - 1], pts[(i + 1) % n]
        ty, tz = b[0] - a[0], b[1] - a[1]
        l = math.hypot(ty, tz) or 1.0
        out.append((pts[i][0] + tz / l * d, pts[i][1] - ty / l * d))
    return out


def ring_mesh(rings, mats_per_band=None, closed_rings=True):
    L = len(rings[0]); verts = [v for r in rings for v in r]; faces = []; mid = []
    for k in range(len(rings) - 1):
        for q in range(L if closed_rings else L - 1):
            q1 = (q + 1) % L
            faces.append((k * L + q, k * L + q1, (k + 1) * L + q1, (k + 1) * L + q))
            mid.append(mats_per_band[k] if mats_per_band else 0)
    return verts, faces, mid


def cap_rings(last, xfun, n=8):
    cy = sum(v.y for v in last) / len(last); cz = sum(v.z for v in last) / len(last)
    rings = []
    for r in range(1, n + 1):
        f = max(1 - r / n, 0.02)
        rings.append([Vector((xfun(cy + (v.y - cy) * f, cz + (v.z - cz) * f), cy + (v.y - cy) * f, cz + (v.z - cz) * f)) for v in last])
    return rings


def close_with_fan(v, f, mid, rings, mat):
    c0 = len(v); last = rings[-1]; v.append(sum(last, Vector()) / len(last))
    n0 = (len(rings) - 1) * len(last)
    for q in range(len(last)):
        f.append((n0 + q, n0 + (q + 1) % len(last), c0)); mid.append(mat)


def orient_into(ob, inside_dir, mat_index=1):
    me = ob.data
    n = sum((p.normal * p.area for p in me.polygons if p.material_index == mat_index), Vector())
    if n.dot(inside_dir) < 0:
        bm = bmesh.new(); bm.from_mesh(me)
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
        bm.to_mesh(me); bm.free()
        me.set_sharp_from_angle(angle=math.radians(40))


def merge(parts):
    """concatenate (verts, faces) lists"""
    V, F = [], []
    for v, f in parts:
        b = len(V); V += v; F += [tuple(i + b for i in ff) for ff in f]
    return V, F
