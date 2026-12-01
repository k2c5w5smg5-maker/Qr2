"""knob.png: 101-frame celestial knob. blender -b --factory-startup -P knob.py -- <outdir> [frames]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh, math
from mathutils import Vector, Matrix
from common import *

a = args()
OUT = a[0]
FR = list(range(101)) if len(a) < 2 or a[1] == 'all' else [int(x) for x in a[1].split(',')]
SAMPLES = int(a[2]) if len(a) > 2 else 96
os.makedirs(OUT, exist_ok=True)

reset()
scene = setup_render(144, 144, samples=SAMPLES)
studio_world(1.0, boxes=[
    ((-0.55, 0.50, 0.66), 20, 9.0, (1.0, 0.94, 0.82)),    # key softbox, upper left
    ((-0.15, 0.10, 0.98), 9, 3.0, (1.0, 0.92, 0.80)),     # small overhead box
    ((0.75, 0.6, 0.25), 14, 6.0, (1.0, 0.85, 0.62)),      # rim, back right
    ((0.7, -0.6, 0.35), 25, 1.4, (1.0, 0.68, 0.38)),      # warm fill, front right
    ((-0.6, -0.7, 0.3), 25, 0.8, (0.9, 0.85, 0.8)),       # front left bounce
], top=(0.13, 0.11, 0.09), horizon=(0.16, 0.11, 0.06))

# lights (fixed for all frames)
add_area("Key", (-3.2, 2.6, 5.0), (0, 0, 0), size=3.0, energy=1100, color=(1.0, 0.95, 0.86))
add_area("Rim", (3.6, 3.4, 1.3), (0, 0, 0.1), size=1.6, energy=600, color=(1.0, 0.86, 0.66))
add_area("Fill", (3.0, -3.4, 2.4), (0, 0, 0), size=3.0, energy=260, color=(1.0, 0.72, 0.46))

TILT = math.radians(16)
D = 20.0
cam = add_camera((0, -D * math.sin(TILT), D * math.cos(TILT) + 0.12), (0, 0, 0.12), ortho_scale=2.40)

# shadow catcher
bm = bmesh.new(); bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=4.0)
sc = mesh_object("Ground", bm, principled("GroundM", (0.5, 0.5, 0.5)), smooth=False)
sc.is_shadow_catcher = True

gold_m = gold("Gold", GOLD, rough=0.13)
gold_bright = gold("GoldBright", (1.0, 0.78, 0.40), rough=0.12)
dark_m = principled("Engrave", (0.035, 0.022, 0.012), metallic=0.0, rough=0.35)

# ---- bezel -------------------------------------------------------------------
prof = [(0.70, 0.07), (0.725, 0.07), (0.735, 0.08), (0.738, 0.17), (0.745, 0.185), (0.758, 0.192),
        (0.772, 0.188), (0.782, 0.178), (0.79, 0.172),
        (0.86, 0.162), (0.93, 0.150), (0.950, 0.146), (0.970, 0.140), (0.986, 0.128),
        (0.997, 0.112), (1.0, 0.095), (1.0, 0.03), (0.995, 0.012), (0.985, 0.0)]
bez = lathe("Bezel", prof, segments=256, mat=gold_m)
bez.data.use_auto_smooth = True
bez.data.auto_smooth_angle = math.radians(35)


def wedge(bm, ang_deg, r0, r1, w0, w1, z0=0.13, z1=0.25):
    """Tapered radial bar between r0 (width w0) and r1 (width w1), angle clockwise from +Y."""
    t = math.radians(ang_deg)
    d = Vector((math.sin(t), math.cos(t), 0))
    n = Vector((d.y, -d.x, 0))
    pts = [d * r0 + n * w0 / 2, d * r1 + n * w1 / 2, d * r1 - n * w1 / 2, d * r0 - n * w0 / 2]
    if w1 < 1e-4:
        pts = [d * r0 + n * w0 / 2, d * r1, d * r0 - n * w0 / 2]
    bot = [bm.verts.new((p.x, p.y, z0)) for p in pts]
    top = [bm.verts.new((p.x, p.y, z1)) for p in pts]
    k = len(pts)
    bm.faces.new(bot[::-1])
    bm.faces.new(top)
    for i in range(k):
        j = (i + 1) % k
        bm.faces.new((bot[i], bot[j], top[j], top[i]))


cut = bmesh.new()
for k in range(11):                       # major sun-ray ticks at the 11 decade positions
    ang = -135 + 27 * k
    wedge(cut, ang, 0.80, 0.95, 0.07, 0.0)
for k in range(10):                       # minor ticks between them
    for j in range(1, 5):
        ang = -135 + 27 * k + 5.4 * j
        ln = 0.905 if j == 2 or j == 3 else 0.915
        wedge(cut, ang, 0.86 if j != 2 and j != 3 else 0.875, 0.945, 0.016, 0.014)
# dead-zone ornament at the bottom: a little four-point star
for ang, r0, r1, w in [(180, 0.80, 0.95, 0.05)]:
    t = math.radians(ang); cx, cy = 0.875 * math.sin(t), 0.875 * math.cos(t)
    for rot in range(4):
        a2 = rot * 90
        L = 0.075 if rot % 2 == 0 else 0.05
        tt = math.radians(a2)
        d = Vector((math.sin(tt), math.cos(tt), 0)); n = Vector((d.y, -d.x, 0))
        c = Vector((cx, cy, 0))
        pts = [c + n * 0.016, c + d * L, c - n * 0.016]
        bot = [cut.verts.new((p.x, p.y, 0.13)) for p in pts]
        top = [cut.verts.new((p.x, p.y, 0.25)) for p in pts]
        cut.faces.new(bot[::-1]); cut.faces.new(top)
        for i in range(3):
            j = (i + 1) % 3
            cut.faces.new((bot[i], bot[j], top[j], top[i]))
cutter = mesh_object("Cutter", cut, dark_m, smooth=False)
# lower the cutter so engravings are ~0.012 deep
cutter.location.z = 0.0
for v in cutter.data.vertices:
    if v.co.z < 0.2:
        v.co.z = 0.120
bmod = bez.modifiers.new("Engrave", 'BOOLEAN')
bmod.operation = 'DIFFERENCE'
bmod.solver = 'EXACT'
bmod.object = cutter
bmod.material_mode = 'TRANSFER'
cutter.hide_render = True
bpy.context.view_layer.update()
bake_modifiers(bez)
cutter.hide_viewport = True

# ---- cap (rotates) ------------------------------------------------------------
cap_root = empty("CapRoot")

def zdome(r):
    return 0.300 - 0.18 * r * r

cprof = [(0.0, zdome(0.0))]
for i in range(1, 25):
    r = 0.62 * i / 24
    cprof.append((r, zdome(r)))
cprof += [(0.645, 0.224), (0.664, 0.215), (0.680, 0.198), (0.690, 0.175), (0.694, 0.15), (0.694, 0.07)]

marble = bpy.data.materials.new("Marble"); marble.use_nodes = True
nt = marble.node_tree; P = nt.nodes["Principled BSDF"]
tc = nt.nodes.new('ShaderNodeTexCoord')
noise = nt.nodes.new('ShaderNodeTexNoise')
noise.inputs['Scale'].default_value = 1.3
noise.inputs['Detail'].default_value = 6.0
noise.inputs['Roughness'].default_value = 0.55
noise.inputs['Distortion'].default_value = 0.6
nt.links.new(tc.outputs['Object'], noise.inputs['Vector'])
ramp = nt.nodes.new('ShaderNodeValToRGB')
cr = ramp.color_ramp
W = (0.88, 0.85, 0.78, 1); V = (0.70, 0.60, 0.46, 1)
cr.elements[0].position = 0.0; cr.elements[0].color = W
cr.elements[1].position = 1.0; cr.elements[1].color = W
for pos, col in [(0.475, W), (0.5, V), (0.525, W), (0.30, (0.84, 0.80, 0.72, 1)), (0.70, (0.90, 0.87, 0.81, 1))]:
    e = cr.elements.new(pos); e.color = col
nt.links.new(noise.outputs['Fac'], ramp.inputs[0])
nt.links.new(ramp.outputs[0], P.inputs['Base Color'])
P.inputs['Roughness'].default_value = 0.32
P.inputs['Subsurface Weight'].default_value = 0.25
P.inputs['Subsurface Radius'].default_value = (1.0, 0.75, 0.5)
P.inputs['Subsurface Scale'].default_value = 0.04
P.inputs['Coat Weight'].default_value = 0.7
P.inputs['Coat Roughness'].default_value = 0.06

cap = lathe("Cap", cprof, segments=192, mat=marble)
cap.data.use_auto_smooth = True
cap.data.auto_smooth_angle = math.radians(40)
cap.parent = cap_root

# gold collar ring on the cap shoulder
bpy.ops.mesh.primitive_torus_add(major_radius=0.684, minor_radius=0.022, major_segments=192, minor_segments=16,
                                 location=(0, 0, 0.19))
collar = bpy.context.active_object; collar.name = "Collar"
collar.data.materials.append(gold_bright); bpy.ops.object.shade_smooth()
collar.parent = cap_root

# pointer: enamel channel + raised gold bar along the dome, toward local +Y
def strip(name, r0, r1, w, lift, mat, n=24, taper=1.0):
    bm = bmesh.new()
    rows = []
    for i in range(n + 1):
        r = r0 + (r1 - r0) * i / n
        z = zdome(r) + lift
        ww = w * (1 - (1 - taper) * i / n)
        rows.append([bm.verts.new((-ww / 2, r, z)), bm.verts.new((ww / 2, r, z))])
    # thickness: extrude down
    bot = [[bm.verts.new((v.co.x, v.co.y, v.co.z - lift - 0.02)) for v in row] for row in rows]
    for i in range(n):
        bm.faces.new((rows[i][0], rows[i][1], rows[i + 1][1], rows[i + 1][0]))
        bm.faces.new((rows[i][0], rows[i + 1][0], bot[i + 1][0], bot[i][0]))
        bm.faces.new((rows[i][1], bot[i][1], bot[i + 1][1], rows[i + 1][1]))
    bm.faces.new((rows[0][0], bot[0][0], bot[0][1], rows[0][1]))
    bm.faces.new((rows[n][0], rows[n][1], bot[n][1], bot[n][0]))
    ob = mesh_object(name, bm, mat, smooth=False)
    bevel(ob, 0.010, 3)
    ob.parent = cap_root
    return ob

enamel = principled("Enamel", (0.010, 0.008, 0.012), rough=0.25, Coat_Weight=0.4, Coat_Roughness=0.15)
strip("Channel", 0.09, 0.61, 0.120, 0.004, enamel)
strip("Pointer", 0.11, 0.595, 0.056, 0.014, gold_bright, taper=0.6)
gem = uv_sphere("Gem", 0.040, 32, 16, emission("GemGlow", (1.0, 0.88, 0.64), 10.0), loc=(0, 0.535, zdome(0.535) + 0.034))
gem.parent = cap_root
# centre boss
boss = uv_sphere("Boss", 0.05, 32, 16, gold_bright, loc=(0, 0, zdome(0) - 0.012))
boss.scale = (1, 1, 0.55)
boss.parent = cap_root

for f in FR:
    ang = -135.0 + 270.0 * f / 100.0              # clockwise from 12 o'clock
    cap_root.rotation_euler = (0, 0, math.radians(-ang))
    render_to(os.path.join(OUT, "f_%04d.exr" % f))
