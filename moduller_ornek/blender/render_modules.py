# Close-up renders of the example modules (Cycles).
#   python render_modules.py <valtorre_moduller.blend> <outdir> [samples]
import bpy, math, os, sys
from mathutils import Vector, Matrix

args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else sys.argv[1:]
blend, OUT = args[0], args[1]
SAMPLES = int(args[2]) if len(args) > 2 else 128
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=blend)
sc = bpy.context.scene
sc.render.engine = 'CYCLES'
sc.cycles.device = 'CPU'
sc.cycles.samples = SAMPLES
sc.cycles.use_denoising = True
sc.cycles.max_bounces = 16; sc.cycles.transmission_bounces = 16; sc.cycles.glossy_bounces = 8
sc.cycles.caustics_reflective = False; sc.cycles.caustics_refractive = False
sc.render.resolution_x, sc.render.resolution_y = 1600, 1000
sc.view_settings.view_transform = 'AgX'
sc.view_settings.look = 'AgX - Medium High Contrast'

# right headlamp: the same meshes mirrored in Y (what the game does with MODF_MIRRORED)
root_L = bpy.data.objects['MOD_Headlamp_L']
right = bpy.data.collections.new('Headlamp_R'); sc.collection.children.link(right)
root_R = bpy.data.objects.new('MOD_Headlamp_R', None); right.objects.link(root_R)
for o in bpy.data.collections['Headlamp_L'].objects:
    if o.type != 'MESH': continue
    c = o.copy(); c.data = o.data; right.objects.link(c); c.parent = root_R
root_R.scale = (1, -1, 1)

# studio: dark backdrop, gloss floor, soft boxes
world = bpy.data.worlds.new('studio'); sc.world = world
world.use_nodes = True
bg = world.node_tree.nodes['Background']; bg.inputs['Color'].default_value = (0.012, 0.012, 0.014, 1); bg.inputs['Strength'].default_value = 1.0


def plane(name, size, loc, rot, mat):
    bpy.ops.mesh.primitive_plane_add(size=size, location=loc, rotation=rot)
    o = bpy.context.object; o.name = name; o.data.materials.append(mat)
    return o


floor_m = bpy.data.materials.new('Floor'); floor_m.use_nodes = True
b = floor_m.node_tree.nodes['Principled BSDF']
b.inputs['Base Color'].default_value = (0.006, 0.006, 0.007, 1); b.inputs['Roughness'].default_value = 0.3
floor = plane('Floor', 20, (0, 0, -0.35), (0, 0, 0), floor_m)


def area(name, loc, target, size, power, color=(1, 1, 1)):
    l = bpy.data.lights.new(name, 'AREA'); l.shape = 'RECTANGLE'; l.size, l.size_y = size
    l.energy = power; l.color = color
    o = bpy.data.objects.new(name, l); sc.collection.objects.link(o)
    o.location = loc
    d = Vector(target) - Vector(loc); o.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    return o


lights = [area('Key', (2.2, 1.6, 1.8), (0, 0, 0), (2.5, 1.2), 900),
          area('Top', (0.3, 0.0, 2.6), (0, 0, 0), (3.0, 1.0), 600),
          area('Rim', (-1.0, -2.2, 0.8), (0, 0, 0), (1.5, 1.5), 300, (0.85, 0.9, 1.0)),
          area('Strip', (1.6, -1.8, 0.4), (0, 0, 0), (2.4, 0.25), 350)]

cam_d = bpy.data.cameras.new('cam'); cam = bpy.data.objects.new('cam', cam_d); sc.collection.objects.link(cam); sc.camera = cam
cam_d.lens = 85; cam_d.dof.use_dof = True; cam_d.dof.aperture_fstop = 8.0


def look(loc, target, lens=85):
    cam.location = loc
    cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    cam_d.lens = lens
    cam_d.dof.focus_distance = (Vector(target) - Vector(loc)).length


def show(only, extra=()):
    for c in ('Headlamp_L', 'Headlamp_R', 'Grille'):
        for o in bpy.data.collections[c].objects:
            o.hide_render = c not in only
    for c in ('Bays', 'Mock_Body'):
        if c in bpy.data.collections:
            for o in bpy.data.collections[c].objects:
                o.hide_render = o.name not in extra
    floor.hide_render = False


def lamps(on):
    for nm in ('Lamp_DRL', 'Lamp_Low', 'Lamp_High', 'Lamp_Turn_Front'):
        m = bpy.data.materials[nm]
        m.node_tree.nodes['Principled BSDF'].inputs['Emission Strength'].default_value = m['lamp_on'] if nm in on else 0.0


def shot(fn):
    sc.render.filepath = os.path.join(OUT, fn)
    bpy.ops.render.render(write_still=True)
    print('rendered', fn, flush=True)


# place modules like a car's nose: lamps at +-0.58 m, 0.10 m up; grille between them, lower
root_L.location = (0, 0.58, 0.10); root_R.location = (0, -0.58, 0.10)
gr = bpy.data.objects['MOD_Grille']; gr.location = (0.02, 0, -0.02)
# body pockets and mock body panels sit where their module sits
for nm, at in (('Bay_Headlamp_L', root_L), ('Mock_Body_Headlamp', root_L), ('Bay_Grille', gr), ('Mock_Body_Grille', gr)):
    if nm in bpy.data.objects: bpy.data.objects[nm].location = at.location

which = os.environ.get('SHOTS', 'far,far_yanik,far_yakin,izgara,izgara_yakin,on,far_yuvada,far_sokuk,izgara_yuvada')
lamps([])
if 'far' in which.split(','):
    show(['Headlamp_L']); look((0.80, 1.22, 0.24), (-0.05, 0.60, 0.10), 58); shot('far.png')
if 'far_yakin' in which.split(','):
    show(['Headlamp_L']); look((0.42, 0.50, 0.13), (-0.03, 0.47, 0.095), 85); shot('far_yakin.png')
if 'far_yanik' in which.split(','):
    for l in lights: l.data.energy *= 0.15
    lamps(['Lamp_DRL', 'Lamp_Low', 'Lamp_Turn_Front'])
    show(['Headlamp_L']); look((0.80, 1.22, 0.24), (-0.05, 0.60, 0.10), 58); shot('far_yanik.png')
    for l in lights: l.data.energy /= 0.15
    lamps([])
if 'izgara' in which.split(','):
    show(['Grille']); look((1.55, 0.75, 0.36), (0.0, 0.03, -0.02), 55); shot('izgara.png')
if 'izgara_yakin' in which.split(','):
    show(['Grille']); look((0.45, 0.16, 0.05), (0.02, 0.02, -0.02), 85); shot('izgara_yakin.png')
if 'on' in which.split(','):
    lamps(['Lamp_DRL'])
    show(['Headlamp_L', 'Headlamp_R', 'Grille']); look((2.6, 1.15, 0.55), (0, 0, 0.03), 60); shot('on_dizilim.png')
if 'far_yuvada' in which.split(','):
    lamps(['Lamp_DRL'])
    show(['Headlamp_L'], ('Bay_Headlamp_L', 'Mock_Body_Headlamp')); look((0.85, 1.25, 0.30), (-0.04, 0.60, 0.09), 55); shot('far_yuvada.png')
    lamps([])
if 'far_sokuk' in which.split(','):
    show([], ('Bay_Headlamp_L', 'Mock_Body_Headlamp')); look((0.85, 1.25, 0.30), (-0.04, 0.60, 0.09), 55); shot('far_sokuk.png')
if 'izgara_yuvada' in which.split(','):
    show(['Grille'], ('Bay_Grille', 'Mock_Body_Grille')); look((1.55, 0.75, 0.36), (0.0, 0.03, -0.02), 55); shot('izgara_yuvada.png')
