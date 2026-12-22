# tools/blender_gen/mesh_ref.py - reference numbers of the Python half mesh (for the C++ port, core/vk_bodygen):
# per body the area and triangle count of every face label, the vertex count and the bounding box.
#   blender -b --factory-startup --python tools/blender_gen/mesh_ref.py -- <outdir> [slug ...]
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import archetypes, proportions, body_surface, body_mesh

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
out = argv[0]
want = set(argv[1:])
for cfg in archetypes.ARCHETYPES:
    if want and cfg["slug"] not in want:
        continue
    d, notes = proportions.resolve(cfg)
    b = body_surface.Body(d)
    P, T, L, st, charts, N = body_mesh.build_half(b)
    tri = P[T]
    area = 0.5 * np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
    labs = {}
    for lab in sorted(set(L.tolist())):
        m = L == lab
        labs[str(lab)] = {"tris": int(m.sum()), "area": float(area[m].sum())}
    rec = {"slug": cfg["slug"], "verts": int(len(P)), "tris": int(len(T)), "bmin": P.min(0).tolist(), "bmax": P.max(0).tolist(),
           "stations": {k: (None if v is None else float(v)) for k, v in st.items()}, "labels": labs,
           "charts": {c.name: int(len(c.tris)) for c in charts}}
    with open(os.path.join(out, cfg["slug"] + ".json"), "w") as f:
        json.dump(rec, f, indent=1)
    print("mesh_ref", cfg["slug"], len(P), len(T), flush=True)
