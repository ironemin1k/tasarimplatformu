# tools/blender_gen/chart_mesher.py
# Meshes one 2D chart domain with a constrained Delaunay triangulation (Blender's delaunay_2d_cdt).
#
#   * the domain boundary and every feature line (glass outline, panel gap, region border) are constraint
#     edges, so no triangle ever crosses a feature: window edges and shut lines come out as clean,
#     perfectly smooth curves instead of the stair steps a grid would give;
#   * the interior is filled with a staggered (near equilateral) point lattice that keeps its distance
#     from the constraints;
#   * points that carry an exact 3D position (samples of a seam shared with another chart) keep it, so two
#     charts that share a seam produce bit-identical vertices there and weld without cracks.

import numpy as np
from mathutils import Vector
from mathutils.geometry import delaunay_2d_cdt
from mathutils.kdtree import KDTree


def resample_polyline(pts, h, closed=False, keep=None):
    """Resample a 2D polyline at spacing <= h. Original vertices listed in keep (indices) are kept exactly."""
    pts = np.asarray(pts, float)
    if closed:
        pts = np.vstack([pts, pts[:1]])
    keep = set(keep or [])
    out = [pts[0]]
    for i in range(1, len(pts)):
        a, b = pts[i - 1], pts[i]
        L = float(np.hypot(*(b - a)))
        n = max(1, int(np.ceil(L / h - 1e-9)))
        for k in range(1, n):
            out.append(a + (b - a) * (k / n))
        out.append(b)
    out = np.array(out)
    if closed:
        out = out[:-1]
    return out


def pip(px, py, poly):
    """Vectorised point in polygon (even-odd). px, py arrays; poly (M,2)."""
    px = np.asarray(px, float)
    py = np.asarray(py, float)
    x1 = poly[:, 0]
    y1 = poly[:, 1]
    x2 = np.roll(x1, -1)
    y2 = np.roll(y1, -1)
    inside = np.zeros(px.shape, bool)
    CH = 512
    for s in range(0, len(x1), CH):
        a1, b1, a2, b2 = x1[s:s + CH], y1[s:s + CH], x2[s:s + CH], y2[s:s + CH]
        Y = py[:, None]
        cond = (b1[None, :] > Y) != (b2[None, :] > Y)
        with np.errstate(divide="ignore", invalid="ignore"):
            xi = (a2 - a1)[None, :] * (Y - b1[None, :]) / (b2 - b1)[None, :] + a1[None, :]
        cross = cond & (px[:, None] < xi)
        inside ^= (np.count_nonzero(cross, axis=1) % 2).astype(bool)
    return inside


class Chart:
    """2D domain + constraints -> triangles. map_fn(uv (N,2)) -> (N,3) positions."""

    def __init__(self, name, map_fn, h=0.024, hc=0.012):
        self.name = name
        self.map_fn = map_fn
        self.h = h
        self.hc = hc
        self.boundary = None          # (N,2) closed loop, already sampled
        self.boundary_exact = None    # list of (3,) or None
        self.lines = []               # (pts (N,2), closed, exact list or None)
        self.regions = []             # (label, polygon (M,2)) in priority order
        self.label_fn = None          # optional: centroids (N,2) -> labels (N,) object array
        self.points_fn = None         # optional: () -> (pts (N,2), local spacing (N,)) instead of the lattice
        self.extra_pts = []
        self.normal_fn = None         # optional: uv (N,2) -> (N,3) surface normals, either sign
        self.N = None
        self.warp = None              # optional: (fwd, back): the plane the triangles are made in, (N,2) -> (N,2)

    def set_boundary(self, pts, exact=None):
        self.boundary = np.asarray(pts, float)
        self.boundary_exact = exact if exact is not None else [None] * len(pts)

    def add_line(self, pts, closed=False, exact=None, resample=True):
        pts = np.asarray(pts, float)
        if resample and exact is None:
            pts = resample_polyline(pts, self.hc, closed)
        self.lines.append((pts, closed, exact))

    def add_region(self, label, poly):
        self.regions.append((label, np.asarray(poly, float)))

    def build(self, stagger_axis=0):
        h = self.h
        verts, exact = [], []
        edges = []

        def add_loop(pts, closed, ex):
            base = len(verts)
            for i, p in enumerate(pts):
                verts.append((float(p[0]), float(p[1])))
                exact.append(None if ex is None else ex[i])
            n = len(pts)
            for i in range(n - 1):
                edges.append((base + i, base + i + 1))
            if closed and n > 2:
                edges.append((base + n - 1, base))

        add_loop(self.boundary, True, self.boundary_exact)
        for pts, closed, ex in self.lines:
            add_loop(pts, closed, ex)

        fwd, back = self.warp if self.warp is not None else ((lambda q: q), (lambda q: q))
        verts = [tuple(q) for q in fwd(np.array(verts))]
        boundary = np.array(verts[:len(self.boundary)])

        # constraint sample tree (densify for distance tests)
        cpts = []
        for i, j in edges:
            a = np.array(verts[i])
            b = np.array(verts[j])
            L = float(np.hypot(*(b - a)))
            n = max(1, int(L / (0.5 * self.hc)))
            for k in range(n):
                cpts.append(a + (b - a) * (k / n))
        kd = KDTree(len(cpts))
        for i, p in enumerate(cpts):
            kd.insert((p[0], p[1], 0.0), i)
        kd.balance()

        if self.points_fn is not None:
            G, sp = self.points_fn()
            G = np.asarray(G, float)
            sp = np.asarray(sp, float)
        else:
            # staggered lattice
            bmin = self.boundary.min(axis=0)
            bmax = self.boundary.max(axis=0)
            ax, bx = stagger_axis, 1 - stagger_axis
            hr = h * 0.8660254           # row spacing for equilateral triangles
            A = np.arange(bmin[ax] + 0.5 * hr, bmax[ax], hr)
            G = []
            for i, a in enumerate(A):
                off = 0.5 * h if (i % 2) else 0.0
                B = np.arange(bmin[bx] + off, bmax[bx], h)
                col = np.empty((len(B), 2))
                col[:, ax] = a
                col[:, bx] = B
                G.append(col)
            G = np.vstack(G)
            sp = np.full(len(G), h)
        if self.warp is not None:
            W = fwd(G)
            sp = sp * np.clip((fwd(G + [0.0, 1e-4]) - W)[:, 1] / 1e-4, 0.4, 1.5)
            G = W
        m = pip(G[:, 0], G[:, 1], boundary)
        G, sp = G[m], sp[m]
        for p, s_ in zip(G, sp):
            _, _, dist = kd.find((p[0], p[1], 0.0))
            if dist >= 0.55 * s_:
                verts.append((float(p[0]), float(p[1])))
                exact.append(None)
        for p in (fwd(np.array(self.extra_pts, float)) if len(self.extra_pts) else ()):
            verts.append((float(p[0]), float(p[1])))
            exact.append(None)

        vin = [Vector(v) for v in verts]
        out = delaunay_2d_cdt(vin, edges, [], 0, 1e-7, True)
        ov, oe, of, orig_v = out[0], out[1], out[2], out[3]
        uv = np.array([(v[0], v[1]) for v in ov])
        tris = np.array([f for f in of if len(f) == 3], dtype=np.int64)
        # keep triangles inside the domain
        c = uv[tris].mean(axis=1)
        inside = pip(c[:, 0], c[:, 1], boundary)
        tris = tris[inside]
        uv = back(uv)
        # region labels
        c = uv[tris].mean(axis=1)
        labels = np.full(len(tris), "body", dtype=object)
        if self.label_fn is not None:
            labels = self.label_fn(c)
        unset = np.ones(len(tris), bool)
        for lab, poly in self.regions:
            m = unset & pip(c[:, 0], c[:, 1], poly)
            labels[m] = lab
            unset &= ~m
        # 3D positions: exact where known, mapped otherwise
        P = self.map_fn(uv)
        for k, ids in enumerate(orig_v):
            for i in ids:
                if i < len(exact) and exact[i] is not None:
                    P[k] = exact[i]
                    break
        # drop unused verts
        used = np.zeros(len(uv), bool)
        used[tris.ravel()] = True
        remap = -np.ones(len(uv), np.int64)
        remap[used] = np.arange(used.sum())
        self.uv = uv[used]
        self.P = P[used]
        self.N = self.normal_fn(self.uv) if self.normal_fn is not None else np.zeros_like(self.P)
        self.tris = remap[tris]
        self.labels = labels
        return self
