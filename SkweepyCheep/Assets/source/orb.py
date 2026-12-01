"""orb.png: on/off crystal orb in a small gold setting, 2 frames (0 = off, 1 = on).
blender -b --factory-startup -P orb.py -- <outdir> [samples]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh, math
from mathutils import Vector
from common import *
from eyes import NB

a = args()
OUT = a[0]
SAMPLES = int(a[1]) if len(a) > 1 else 192
os.makedirs(OUT, exist_ok=True)
reset()
setup_render(96, 96, samples=SAMPLES)
s = bpy.context.scene
s.cycles.volume_step_rate = 0.5
s.cycles.caustics_refractive = False
s.cycles.caustics_reflective = False
s.cycles.sample_clamp_indirect = 3.0
studio_world(1.0, boxes=[((-0.55, 0.45, 0.70), 18, 10.0, (1.0, 0.94, 0.82)),
                         ((0.75, 0.6, 0.3), 14, 6.0, (1.0, 0.85, 0.62)),
                         ((0.7, -0.6, 0.35), 25, 1.6, (1.0, 0.68, 0.38)),
                         ((-0.2, -0.3, 0.95), 12, 3.0, (1.0, 0.95, 0.88))],
             top=(0.16, 0.14, 0.12), horizon=(0.16, 0.11, 0.07))
add_area("Key", (-3.0, 2.4, 4.6), (0, 0, 0.5), size=2.4, energy=900, color=(1.0, 0.95, 0.86))
add_area("Rim", (3.2, 3.0, 1.6), (0, 0, 0.5), size=1.4, energy=500, color=(1.0, 0.86, 0.66))
add_area("Fill", (2.8, -3.2, 2.2), (0, 0, 0.4), size=2.6, energy=180, color=(1.0, 0.72, 0.46))
TILT = math.radians(28)
D = 20.0
add_camera((0, -D * math.sin(TILT), D * math.cos(TILT) + 0.6), (0, 0, 0.6), ortho_scale=2.40)

bm = bmesh.new(); bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=3.0)
g = mesh_object("Ground", bm, principled("GroundM", (0.5, 0.5, 0.5)), smooth=False)
g.is_shadow_catcher = True

gold_m = gold("Gold", GOLD, rough=0.13)
gold_b = gold("GoldBright", (1.0, 0.80, 0.45), rough=0.10)

RO = 0.62
CZ = 0.70
# setting: base disc + cup
prof = [(0.0, 0.10), (0.30, 0.10), (0.46, 0.085), (0.52, 0.06), (0.535, 0.03), (0.52, 0.0), (0.0, 0.0)]
base = lathe("Base", prof[::-1], segments=128, mat=gold_m, loop=True)
cup = [(0.20, 0.10), (0.26, 0.16), (0.36, 0.22), (0.47, 0.32), (0.52, 0.38), (0.535, 0.41), (0.52, 0.43),
       (0.47, 0.36), (0.36, 0.27), (0.22, 0.17)]
cupob = lathe("Cup", cup, segments=128, mat=gold_b, loop=True)
cupob.data.use_auto_smooth = True; cupob.data.auto_smooth_angle = math.radians(40)
# six claws hugging the sphere up to just above the equator
for k in range(6):
    ang = math.radians(30 + 60 * k)
    cu = bpy.data.curves.new("Claw%d" % k, 'CURVE'); cu.dimensions = '3D'
    cu.bevel_depth = 0.028; cu.bevel_resolution = 3; cu.use_fill_caps = True
    sp = cu.splines.new('POLY'); n = 12; sp.points.add(n - 1)
    for i, p in enumerate(sp.points):
        th = math.radians(-58 + 72 * i / (n - 1))           # latitude on the sphere
        r = RO + 0.025
        x, z = r * math.cos(th), CZ + r * math.sin(th)
        p.co = (x * math.cos(ang), x * math.sin(ang), z, 1)
        p.radius = 1.0 - 0.55 * (i / (n - 1)) ** 2
    ob = bpy.data.objects.new("Claw%d" % k, cu); link(ob); cu.materials.append(gold_b)
    tip = uv_sphere("ClawTip%d" % k, 0.032, 16, 8, gold_b)
    th = math.radians(14); r = RO + 0.025
    tip.location = (r * math.cos(th) * math.cos(ang), r * math.cos(th) * math.sin(ang), CZ + r * math.sin(th))

# crystal orb: glass surface + volume (smoky absorption, emission when on)
m = bpy.data.materials.new("Crystal"); m.use_nodes = True
nt = m.node_tree; P = nt.nodes["Principled BSDF"]; out = nt.nodes["Material Output"]
P.inputs['Base Color'].default_value = (1, 1, 1, 1)
P.inputs['Transmission Weight'].default_value = 1.0
P.inputs['Roughness'].default_value = 0.0
P.inputs['IOR'].default_value = 1.5
# shadow rays pass through the glass so the smoky interior is lit without caustic noise
lp = nt.nodes.new('ShaderNodeLightPath'); trn = nt.nodes.new('ShaderNodeBsdfTransparent')
mxs = nt.nodes.new('ShaderNodeMixShader')
nt.links.new(lp.outputs['Is Shadow Ray'], mxs.inputs[0])
nt.links.new(P.outputs[0], mxs.inputs[1]); nt.links.new(trn.outputs[0], mxs.inputs[2])
nt.links.new(mxs.outputs[0], out.inputs['Surface'])
vol = nt.nodes.new('ShaderNodeVolumePrincipled')
vol.inputs['Color'].default_value = (0.55, 0.50, 0.46, 1)
vol.inputs['Density'].default_value = 2.2
vol.inputs['Absorption Color'].default_value = (0.20, 0.17, 0.15, 1)
vol.inputs['Emission Color'].default_value = (1.0, 0.80, 0.50, 1)
nt.links.new(vol.outputs[0], out.inputs['Volume'])
orb = uv_sphere("Orb", RO, 96, 48, m, loc=(0, 0, CZ))
core_m = emission("Core", (1.0, 0.86, 0.62), 0.0)
core = uv_sphere("CoreSphere", 0.16, 32, 16, core_m, loc=(0, 0, CZ))

for f, on in [(0, False), (1, True)]:
    ce = core_m.node_tree.nodes['Emission']
    if on:
        vol.inputs['Density'].default_value = 0.6
        vol.inputs['Color'].default_value = (1.0, 0.90, 0.75, 1)
        vol.inputs['Absorption Color'].default_value = (1.0, 0.82, 0.55, 1)
        vol.inputs['Emission Strength'].default_value = 1.1
        ce.inputs['Color'].default_value = (1.0, 0.84, 0.56, 1)
        ce.inputs['Strength'].default_value = 45.0
        P.inputs['Base Color'].default_value = (1.0, 0.95, 0.85, 1)
    else:
        vol.inputs['Density'].default_value = 2.4
        vol.inputs['Color'].default_value = (0.09, 0.085, 0.08, 1)
        vol.inputs['Absorption Color'].default_value = (0.17, 0.155, 0.14, 1)
        vol.inputs['Emission Strength'].default_value = 0.0
        ce.inputs['Color'].default_value = (1.0, 0.60, 0.24, 1)
        ce.inputs['Strength'].default_value = 0.6
    render_to(os.path.join(OUT, "f_%04d.exr" % f))
