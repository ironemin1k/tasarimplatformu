# Measures the example modules: per object triangles, open / non-manifold edges, faces with no
# area, faces facing the wrong way, and every pair of objects that cuts through another (BVH
# overlap of their triangles), plus the smallest gap between parts that sit close together.
#   python check_modules.py <valtorre_moduller.blend> [report.md]
import bpy, bmesh, sys, itertools
from mathutils.bvhtree import BVHTree

blend = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv else sys.argv[1]
out = (sys.argv[sys.argv.index('--') + 2] if '--' in sys.argv else (sys.argv[2] if len(sys.argv) > 2 else None))
bpy.ops.wm.open_mainfile(filepath=blend)
dg = bpy.context.evaluated_depsgraph_get()

lines = []
def say(s=''):
    print(s); lines.append(s)

mods = {}
for c in bpy.data.collections:
    obs = [o for o in c.objects if o.type == 'MESH']
    if obs and c.name not in ('Mock_Body',): mods[c.name] = obs
# body pockets (open surfaces by design: their rim is the cut line the body is welded to)
OPEN_OK = {'Bays'}

bad = 0
for cname, obs in mods.items():
    say(f'## {cname}')
    say('')
    say('| Parça | Üçgen | Açık kenar | Çok yüzlü kenar | Alansız yüz | Ters yüz |')
    say('|---|---|---|---|---|---|')
    trees = {}
    total = 0
    for o in obs:
        ev = o.evaluated_get(dg)
        me = ev.to_mesh()
        bm = bmesh.new(); bm.from_mesh(me); bm.transform(o.matrix_world)
        bmesh.ops.triangulate(bm, faces=bm.faces)
        tris = len(bm.faces); total += tris
        open_e = sum(1 for e in bm.edges if len(e.link_faces) == 1)
        nonman = sum(1 for e in bm.edges if len(e.link_faces) > 2)
        zero = sum(1 for f in bm.faces if f.calc_area() < 1e-12)
        # consistent winding: the two faces of an edge must run along it in opposite directions
        flip = 0
        for e in bm.edges:
            if len(e.link_faces) != 2: continue
            d = []
            for f in e.link_faces:
                vs = list(f.verts)
                i = vs.index(e.verts[0])
                d.append(vs[(i + 1) % len(vs)] == e.verts[1])
            if d[0] == d[1]: flip += 1
        bad += (0 if cname in OPEN_OK else open_e) + nonman + zero + flip
        say(f'| {o.name} | {tris} | {open_e} | {nonman} | {zero} | {flip} |')
        trees[o.name] = (BVHTree.FromBMesh(bm), [v.co.copy() for v in bm.verts])
        bm.free(); ev.to_mesh_clear()
    say(f'| **Toplam** | **{total}** | | | | |')
    say('')
    if cname in OPEN_OK:     # each pocket sits in its own module frame: not compared with each other
        say(''); continue
    # pairwise intersections
    names = list(trees)
    hits = []
    for a, b in itertools.combinations(names, 2):
        ov = trees[a][0].overlap(trees[b][0])
        if ov: hits.append((a, b, len(ov)))
    if hits:
        say('Kesişen parça çiftleri:')
        for a, b, n in hits: say(f'- {a} × {b}: {n} üçgen çifti')
        bad += sum(n for _, _, n in hits)
    else:
        say('Kesişen parça çifti: **0**')
    # smallest gaps between neighbours (vertex to the other's surface, both ways)
    say('')
    say('En küçük aralıklar:')
    gaps = []
    for a, b in itertools.combinations(names, 2):
        ta, va = trees[a]; tb, vb = trees[b]
        d = min([tb.find_nearest(v)[3] for v in va[::3]] + [ta.find_nearest(v)[3] for v in vb[::3]])
        gaps.append((d, a, b))
    gaps.sort()
    for d, a, b in gaps[:6]:
        say(f'- {a} ↔ {b}: {d * 1000:.2f} mm')
    say('')

# pockets against the modules they hold
def mesh_tree(o):
    ev = o.evaluated_get(dg); me = ev.to_mesh()
    bm = bmesh.new(); bm.from_mesh(me); bm.transform(o.matrix_world); bmesh.ops.triangulate(bm, faces=bm.faces)
    t = (BVHTree.FromBMesh(bm), [v.co.copy() for v in bm.verts]); bm.free(); ev.to_mesh_clear(); return t
if 'Bays' in bpy.data.collections:
    say('## Yuvalar (gövde tarafı) ve içlerindeki modüller')
    say('')
    say('| Yuva | Modül | Kesişen üçgen çifti | En küçük aralık | Yuva derinliği |')
    say('|---|---|---|---|---|')
    for b in bpy.data.collections['Bays'].objects:
        if b.type != 'MESH': continue
        tb, vb = mesh_tree(b)
        hits = 0; gap = 1e9
        for o in bpy.data.collections[b['for_module']].objects:
            if o.type != 'MESH': continue
            to, vo = mesh_tree(o)
            hits += len(tb.overlap(to))
            gap = min(gap, min(tb.find_nearest(v)[3] for v in vo[::2]), min(to.find_nearest(v)[3] for v in vb))
        depth = -min(v.x for v in vb)
        bad += hits
        say(f'| {b.name} | {b["for_module"]} | {hits} | {gap * 1000:.2f} mm | {depth * 1000:.0f} mm |')
    say('')
say(f'Toplam sorun: {bad}')
if out:
    open(out, 'w').write('\n'.join(lines) + '\n')
