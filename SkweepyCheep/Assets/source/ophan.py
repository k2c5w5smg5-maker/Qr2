"""ophan.png: Angel One, an Ophan - three nested golden wheels full of eyes around a core of light.
blender -b --factory-startup -P ophan.py -- <outdir> [frames] [samples]
Seamless loop: every ring tumbles exactly 180 degrees about an axis lying in its own plane; the eye
layout (both faces, positions k*360/N) maps onto itself under that half turn, and no eye blinks at the
loop boundary, so frame 36 == frame 0."""
import sys, os, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh, math
from mathutils import Vector, Matrix, Euler
from common import *
from eyes import *

a = args()
OUT = a[0]
NF = 36
FR = list(range(NF)) if len(a) < 2 or a[1] == 'all' else [int(x) for x in a[1].split(',')]
SAMPLES = int(a[2]) if len(a) > 2 else 128
RES = int(a[3]) if len(a) > 3 else 320
os.makedirs(OUT, exist_ok=True)

reset()
setup_render(RES, RES, samples=SAMPLES)
studio_world(0.8)
standard_lights(1.0, key=1.0, rim=1.3, fill=0.9)
add_camera((0, -30, 0), (0, 0, 0), ortho_scale=2.0 * 1.05 * 160.0 / 148.0)

root = empty("Root")
root.rotation_euler = (math.radians(90), 0, 0)     # local +Z toward the viewer, +Y up

gold_m = gold("Gold", GOLD, rough=0.14)
gold_b = gold("GoldBright", (1.0, 0.80, 0.46), rough=0.10)
lid_m = gold("LidWG", WHITE_GOLD, rough=0.15)
lash_m = principled("Lash", (0.03, 0.018, 0.01), rough=0.45)

lid_m = gold("LidGold", (1.0, 0.74, 0.36), rough=0.14)
PROTOS = {}
PUPILS = []


def proto_eye(re_):
    if re_ in PROTOS:
        return PROTOS[re_]
    em_, pn, _ = eye_material("SmallEye%d" % len(PROTOS), re_, ri=0.54, rp=0.22, fibres=False, veins=False, glow=0.9,
                              sclera=(0.84, 0.81, 0.76), iris_stops=SMALL_IRIS)
    PUPILS.append(pn)
    pr = make_eye("EyeProto%d" % len(PROTOS), re_, em_, lid_m, open_up=37, open_lo=37, span_up=56, span_lo=56,
                  lid_gap=0.07, lid_thick=0.075, segs=40, margin_mat=lash_m)
    pr['root'].location = (50, 0, 0)
    for ob in [pr['root']] + list(pr['root'].children_recursive):
        ob.hide_render = True
    PROTOS[re_] = pr
    return pr


def ring_profile(rmid, hw=0.12, bead=0.026, face=0.022, bulge=0.004, n=10):
    ri_, ro_ = rmid - hw, rmid + hw
    pts = []
    # front face inner -> outer
    for i in range(n + 1):
        s = i / n
        r = (ri_ + bead * 0.8) + (ro_ - ri_ - 1.6 * bead) * s
        pts.append((r, face + bulge * math.sin(math.pi * s)))
    # outer bead (front -> back, around the outside)
    for i in range(1, 12):
        t = math.pi / 2 - math.pi * i / 12 + 0.35
        pts.append((ro_ + bead * math.cos(t) * 1.0, bead * 1.25 * math.sin(t)))
    for i in range(n + 1):
        s = i / n
        r = (ro_ - bead * 0.8) - (ro_ - ri_ - 1.6 * bead) * s
        pts.append((r, -(face + bulge * math.sin(math.pi * s))))
    for i in range(1, 12):
        t = -math.pi / 2 - math.pi * i / 12 + 0.35
        pts.append((ri_ + bead * math.cos(t) * 1.0, bead * 1.25 * math.sin(t)))
    return pts


rng = random.Random(7)
RINGS = []
# (r_mid, n_eyes per face, fixed orientation of the tumble axis (ring-local X) in panel space, phase, direction)
SPEC = [(0.88, 18, Euler((0, 0, math.radians(90)), 'XYZ'), 0.0, +1, 0.135, 0.084),
        (0.56, 12, Euler((0, 0, 0), 'XYZ'), 60.0, +1, 0.125, 0.076),
        (0.27, 6, Euler((0, 0, math.radians(45)), 'XYZ'), 120.0, +1, 0.10, 0.060)]
EYES = []
for ri, (rm, ne, fix, ph, dr, hw, re_) in enumerate(SPEC):
    proto = proto_eye(re_)
    holder = empty("Fix%d" % ri)
    holder.parent = root
    holder.rotation_euler = fix
    tum = empty("Tumble%d" % ri)
    tum.parent = holder
    ring = lathe("Wheel%d" % ri, ring_profile(rm, hw), segments=256, mat=gold_m, loop=True)
    ring.parent = tum
    for side in (+1, -1):
        for k in range(ne):
            phi = 2 * math.pi * k / ne
            E = clone_eye(proto, "E%d_%d_%d" % (ri, side, k))
            E['root'].parent = tum
            radial = Vector((math.cos(phi), math.sin(phi), 0))
            look = Vector((0, 0, side))
            # eye local: +Z = look, +Y = up(radial)
            xax = radial.cross(look)
            M = Matrix((xax, radial, look)).transposed()
            E['root'].matrix_basis = Matrix.Translation(radial * rm + look * 0.004) @ M.to_4x4()
            blink = None
            if rng.random() < 0.55:
                blink = rng.randint(2, 29)
            E['blink'] = blink
            EYES.append(E)
    RINGS.append((tum, ph, dr))

# ---------------------------------------------------------------- core of light
core_m = emission("CoreLight", (1.0, 0.86, 0.62), 30.0)
core = uv_sphere("Core", 0.085, 48, 24, core_m)
core.parent = root
corona = bpy.data.materials.new("Corona"); corona.use_nodes = True
nt = corona.node_tree; nt.nodes.clear(); b = NB(nt)
o = b.n('ShaderNodeOutputMaterial'); lw = b.n('ShaderNodeLayerWeight'); lw.inputs['Blend'].default_value = 0.5
f = b.math('MULTIPLY', b.math('POWER', b.math('SUBTRACT', 1.0, lw.outputs['Facing']), 3.0), 0.55)
em = b.n('ShaderNodeEmission'); em.inputs['Color'].default_value = (1.0, 0.74, 0.40, 1); em.inputs['Strength'].default_value = 7.0
tr = b.n('ShaderNodeBsdfTransparent'); mx = b.n('ShaderNodeMixShader')
b._in(mx.inputs[0], f); nt.links.new(tr.outputs[0], mx.inputs[1]); nt.links.new(em.outputs[0], mx.inputs[2])
nt.links.new(mx.outputs[0], o.inputs[0])
cor = uv_sphere("Corona", 0.135, 48, 24, corona)
cor.parent = root
# corona must not cast shadows or block light
cor.visible_shadow = False
cor.visible_diffuse = False
cor.visible_glossy = False

# starburst of light around the core (8 long + 8 short rays, symmetric under a 45 degree turn)
def glow_material(name, strength, r0, r1, color, power=1.6):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); b = NB(nt)
    o = b.n('ShaderNodeOutputMaterial'); tc = b.n('ShaderNodeTexCoord')
    x, y, z = b.sep(tc.outputs['Object'])
    r = b.vmath('LENGTH', b.comb(x, y, 0.0))
    fade = b.math('POWER', b.maprange(r, r1, r0, 0.0, 1.0, smooth=False), power)
    em = b.n('ShaderNodeEmission'); em.inputs['Color'].default_value = (*color, 1)
    em.inputs['Strength'].default_value = strength
    tr = b.n('ShaderNodeBsdfTransparent'); mx = b.n('ShaderNodeMixShader')
    b._in(mx.inputs[0], fade); nt.links.new(tr.outputs[0], mx.inputs[1]); nt.links.new(em.outputs[0], mx.inputs[2])
    nt.links.new(mx.outputs[0], o.inputs[0])
    return m, em

burst_m, burst_em = glow_material("Burst", 6.0, 0.05, 0.62, (1.0, 0.78, 0.45), 1.8)
bbm = bmesh.new()
for k in range(16):
    ang = math.radians(90 + 22.5 * k)
    L = 0.62 if k % 2 == 0 else 0.40
    w = 0.05 if k % 2 == 0 else 0.035
    d = Vector((math.cos(ang), math.sin(ang), 0)); n = Vector((-d.y, d.x, 0))
    vs = [bbm.verts.new(p) for p in (d * 0.06 + n * w / 2, d * L, d * 0.06 - n * w / 2)]
    bbm.faces.new(vs)
burst_root = empty("BurstRoot"); burst_root.parent = root
burst = mesh_object("Burst", bbm, burst_m, smooth=False); burst.parent = burst_root
burst.visible_shadow = False; burst.visible_diffuse = False; burst.visible_glossy = False
halo_m, halo_em = glow_material("Halo", 0.9, 0.0, 1.12, (1.0, 0.72, 0.40), 2.2)
hbm = bmesh.new(); bmesh.ops.create_circle(hbm, cap_ends=True, segments=96, radius=1.12)
for v in hbm.verts:
    v.co.z = -1.2
halo = mesh_object("Halo", hbm, halo_m, smooth=False); halo.parent = root
halo.visible_shadow = False; halo.visible_diffuse = False; halo.visible_glossy = False

CL = [0.5, 1.0, 0.75, 0.35, 0.08]
cam_dir = Vector((0, -1, 0))
for fr in FR:
    t = fr / NF
    for tum, ph, dr in RINGS:
        tum.rotation_euler = (math.radians(ph + dr * 180.0 * t), 0, 0)
    pulse = 1.0 + 0.10 * math.sin(2 * math.pi * t) + 0.04 * math.sin(6 * math.pi * t)
    core_m.node_tree.nodes['Emission'].inputs['Strength'].default_value = 30.0 * pulse
    em.inputs['Strength'].default_value = 7.0 * pulse
    burst_root.rotation_euler = (0, 0, math.radians(-45.0 * t))
    burst_em.inputs['Strength'].default_value = 6.0 * pulse
    for pn in PUPILS:
        pn.outputs[0].default_value = 0.22 + 0.03 * math.sin(2 * math.pi * t)
    bpy.context.view_layer.update()
    for E in EYES:
        c = 0.0
        if E['blink'] is not None and 0 <= fr - E['blink'] < len(CL):
            c = CL[fr - E['blink']]
        E['close'](c)
        aim_ball(E, cam_dir, 40.0)
    render_to(os.path.join(OUT, "f_%04d.exr" % fr))
