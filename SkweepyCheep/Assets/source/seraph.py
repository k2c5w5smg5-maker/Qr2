"""seraph.png: Angel Two, a six-winged Seraph covered with eyes, around a flame-crowned eye,
every feather its own colour with a polished silver lining, every eye a different iris colour,
in front of a rotating Metatron's-cube ring.  blender -b --factory-startup -P seraph.py -- <outdir> [frames] [samples] [res] [nframes]
Seamless loop: wing beat / feather spread / flame flicker are sums of sines with integer cycles per loop,
the Metatron ring turns 60 degrees (its 6-fold symmetry), the core eye blinks once mid-loop."""
import sys, os, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh, math
from mathutils import Vector, Matrix, Euler
from common import *
from eyes import *

a = args()
OUT = a[0]
NF = int(a[4]) if len(a) > 4 else 36          # frames per loop (5th argument)
FR = list(range(NF)) if len(a) < 2 or a[1] == 'all' else [int(x) for x in a[1].split(',')]
SAMPLES = int(a[2]) if len(a) > 2 else 128
RES = int(a[3]) if len(a) > 3 else 448
os.makedirs(OUT, exist_ok=True)

reset()
setup_render(RES, RES, samples=SAMPLES)
studio_world(0.8)
standard_lights(1.0, key=1.0, rim=1.4, fill=0.9)
FILL = 0.955                               # wings / Metatron ring (max radius ~1.006) reach 95.5 % of the half frame
add_camera((0, -30, 0), (0, 0, 0), ortho_scale=2.0 * 1.01 / FILL)

root = empty("Root")
root.rotation_euler = (math.radians(90), 0, 0)     # local +Z toward the viewer, +Y up
TAU = 2 * math.pi

gold_m = gold("Gold", GOLD, rough=0.14)
gold_b = gold("GoldBright", (1.0, 0.80, 0.46), rough=0.10)
lid_m = gold("LidGold", (1.0, 0.74, 0.36), rough=0.14)
lash_m = principled("Lash", (0.03, 0.018, 0.01), rough=0.45)


def glow_material(name, strength, r0, r1, color, power=1.6, axis='R'):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); b = NB(nt)
    o = b.n('ShaderNodeOutputMaterial'); tc = b.n('ShaderNodeTexCoord')
    x, y, z = b.sep(tc.outputs['Object'])
    r = b.vmath('LENGTH', b.comb(x, y, 0.0)) if axis == 'R' else x
    fade = b.math('POWER', b.maprange(r, r1, r0, 0.0, 1.0, smooth=False), power)
    em = b.n('ShaderNodeEmission'); em.inputs['Color'].default_value = (*color, 1)
    em.inputs['Strength'].default_value = strength
    tr = b.n('ShaderNodeBsdfTransparent'); mx = b.n('ShaderNodeMixShader')
    b._in(mx.inputs[0], fade); nt.links.new(tr.outputs[0], mx.inputs[1]); nt.links.new(em.outputs[0], mx.inputs[2])
    nt.links.new(mx.outputs[0], o.inputs[0])
    return m, em


def no_shadow(ob):
    ob.visible_shadow = False
    ob.visible_diffuse = False
    ob.visible_glossy = False
    return ob

# ------------------------------------------------------------------ feathers
silver_m = gold("Silver", (0.95, 0.96, 0.98), rough=0.08)
silver_m.node_tree.nodes["Principled BSDF"].inputs['Specular Tint'].default_value = (1, 1, 1, 1)
fm = bpy.data.materials.new("Feather"); fm.use_nodes = True
nt = fm.node_tree; Pf = nt.nodes["Principled BSDF"]; b = NB(nt)
uvn = b.n('ShaderNodeUVMap'); uvn.uv_map = "UV"
u, v, _ = b.sep(uvn.outputs['UV'])
d = b.math('MULTIPLY', b.math('ABSOLUTE', b.math('SUBTRACT', v, 0.5)), 2.0)
shaft = b.maprange(d, 0.07, 0.025)
edge = b.maprange(d, 0.70, 0.84)                     # the silver lining along the whole vane edge
barbs = b.math('SINE', b.math('MULTIPLY', b.math('SUBTRACT', b.math('MULTIPLY', u, 26.0), b.math('MULTIPLY', d, 7.0)), TAU))
oi = b.n('ShaderNodeObjectInfo')                      # per-feather colour lives in object.color
hue = oi.outputs['Color']
deep = b.mix(1.0, hue, (0.45, 0.45, 0.45), 'MULTIPLY')
base = b.mix(b.maprange(u, 0.05, 0.55), deep, hue)    # deeper toward the quill
base = b.mix(b.math('MULTIPLY', b.maprange(u, 0.55, 1.0), 0.10), base, (1.0, 1.0, 1.0))   # slightly lighter tip
vane = base
SILVER = (0.93, 0.94, 0.96)
base = b.mix(edge, base, SILVER)
base = b.mix(b.math('MULTIPLY', shaft, 0.9), base, SILVER)
b._in(Pf.inputs['Base Color'], base)
met = b.math('MAXIMUM', b.math('MULTIPLY', shaft, 0.9), edge)
b._in(Pf.inputs['Metallic'], met)
b._in(Pf.inputs['Roughness'], b.math('ADD', 0.07, b.math('MULTIPLY', b.math('SUBTRACT', 1.0, met), 0.38)))
Pf.inputs['Specular Tint'].default_value = (1, 1, 1, 1)
Pf.inputs['Sheen Weight'].default_value = 0.2
Pf.inputs['Sheen Tint'].default_value = (1.0, 1.0, 1.0, 1)
Pf.inputs['Subsurface Weight'].default_value = 0.12
Pf.inputs['Subsurface Radius'].default_value = (1.0, 1.0, 1.0)
Pf.inputs['Subsurface Scale'].default_value = 0.01
# a little self-light in the vane keeps the colours rich in shadow (stained-glass feel)
b._in(Pf.inputs['Emission Color'], vane)
b._in(Pf.inputs['Emission Strength'], b.math('MULTIPLY', b.math('SUBTRACT', 1.0, met), 0.22))
bump = b.n('ShaderNodeBump'); bump.inputs['Strength'].default_value = 0.12; bump.inputs['Distance'].default_value = 0.002
b._in(bump.inputs['Height'], b.math('MULTIPLY', barbs, b.math('SUBTRACT', 1.0, b.math('MAXIMUM', shaft, edge))))
b._in(Pf.inputs['Normal'], bump.outputs['Normal'])

_FEATHER_CACHE = {}


def feather_mesh(L, W, arch=0.22, curl=0.06, nx=20, ny=8):
    key = (round(L, 3), round(W, 3))
    if key in _FEATHER_CACHE:
        return _FEATHER_CACHE[key]
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UV")
    rows = []
    for i in range(nx + 1):
        uu = i / nx
        hw = 0.5 * W * (math.sin(math.pi * min(uu, 1.0) ** 0.72)) ** 0.55
        hw = max(hw, 0.004 * W) if i < nx else 0.0
        row = []
        for j in range(ny + 1):
            vv = -1 + 2 * j / ny
            y = vv * hw
            z = arch * hw * (1 - vv * vv) + curl * L * uu * uu
            row.append((bm.verts.new((uu * L, y, z)), (uu, (vv + 1) / 2)))
        rows.append(row)
    for i in range(nx):
        for j in range(ny):
            q = [rows[i][j], rows[i + 1][j], rows[i + 1][j + 1], rows[i][j + 1]]
            if i + 1 == nx:
                # tip: triangles toward the converging row
                pass
            try:
                f = bm.faces.new([p[0] for p in q])
            except ValueError:
                continue
            for lp, p in zip(f.loops, q):
                lp[uvl].uv = p[1]
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    me = bpy.data.meshes.new("Feather_%.2f_%.2f" % key)
    bm.to_mesh(me); bm.free()
    me.materials.append(fm)
    for p in me.polygons:
        p.use_smooth = True
    _FEATHER_CACHE[key] = me
    return me


def feather(name, L, W, parent):
    ob = bpy.data.objects.new(name, feather_mesh(L, W))
    link(ob)
    ob.parent = parent
    return ob

# ------------------------------------------------------------------ eyes
RE_W = 0.050
weye_mat, w_pupil, _ = eye_material("WingEye", RE_W, ri=0.54, rp=0.22, fibres=False, veins=False, glow=0.9,
                                    sclera=(0.84, 0.81, 0.76), iris_stops=SMALL_IRIS)
wproto = make_eye("WingEyeProto", RE_W, weye_mat, lid_m, open_up=37, open_lo=35, span_up=55, span_lo=55,
                  lid_gap=0.07, lid_thick=0.075, segs=32, margin_mat=lash_m)
wproto['root'].location = (50, 0, 0)
for ob in [wproto['root']] + list(wproto['root'].children_recursive):
    ob.hide_render = True

rng = random.Random(11)
ALL_EYES = []
FEATHERS = []        # (pivot, base_angle, spread_sign, row)
FEATHER_OBS = []     # (feather object, length)


def arm_point(s_):
    return Vector((0.11 + 0.52 * s_, 0.09 * math.sin(math.pi * s_ * 0.85), 0.0))


def build_wing(name, dir_deg, mirror, z, phase):
    """dir_deg: wing direction in the picture plane (0 = +X). Leading edge on the +Y side (mirrored
    for the left wings), feathers attach along the arm and point back toward the trailing edge."""
    pivot = empty(name)
    pivot.parent = root
    pivot.location = (0, 0, z)
    beat = empty(name + "_beat")
    beat.parent = pivot

    def theta(s_):          # feather direction relative to the wing axis (deg)
        return -96.0 + 86.0 * (s_ ** 1.2)

    # (row, count, s range, length fn, width, z, eye indices, eye u)
    rows = [
        (0, 8, (0.46, 1.0), lambda s_: 0.34 + 0.09 * math.sin(math.pi * min(1.0, (s_ - 0.46) / 0.42) * 0.8), 0.085, -0.04, (2, 5), 0.50),
        (1, 7, (0.0, 0.44), lambda s_: 0.28 + 0.08 * s_, 0.095, 0.0, (1, 4), 0.62),
        (2, 9, (0.02, 0.92), lambda s_: 0.13 + 0.03 * s_, 0.075, 0.04, (), 0.0),
        (3, 9, (0.0, 0.88), lambda s_: 0.075, 0.060, 0.07, (), 0.0),
    ]
    for ri_, n, (s0, s1), Lf, W, zo, eye_idx, eu in rows:
        for i in range(n):
            s_ = s0 + (s1 - s0) * i / (n - 1)
            ang = theta(s_) + (6.0 if ri_ >= 2 else 0.0)
            L = Lf(s_)
            ap = arm_point(s_)
            fp = empty("%s_f%d_%d" % (name, ri_, i))
            fp.parent = beat
            fp.location = (ap.x, ap.y * mirror, zo + 0.0035 * i)
            fp.rotation_euler = (0, 0, math.radians(ang * mirror))
            fo = feather("%s_F%d_%d" % (name, ri_, i), L, W, fp)
            fo.location = (-0.01, 0, 0)
            FEATHERS.append((fp, ang * mirror, ri_, phase))
            FEATHER_OBS.append((fo, L))
            if i in eye_idx:
                E = clone_eye(wproto, "%s_E%d_%d" % (name, ri_, i))
                E['root'].parent = fo
                E['root'].location = (L * eu, 0, 0.026)
                E['root'].rotation_euler = (0, 0, math.radians(90 * mirror))
                E['blink'] = rng.randint(3, 29) if rng.random() < 0.45 else None
                ALL_EYES.append(E)
    # golden leading-edge bone
    cu = bpy.data.curves.new(name + "_bone", 'CURVE'); cu.dimensions = '3D'
    cu.bevel_depth = 0.011; cu.bevel_resolution = 4; cu.use_fill_caps = True
    sp = cu.splines.new('POLY')
    npt = 24
    sp.points.add(npt - 1)
    for k, p in enumerate(sp.points):
        s_ = -0.04 + 1.06 * k / (npt - 1)
        ap = arm_point(s_) + Vector((0, 0.012, 0))
        p.co = (ap.x, ap.y * mirror, 0.10, 1)
        p.radius = 1.0 - 0.75 * max(0.0, s_)
    bone = bpy.data.objects.new(name + "_Bone", cu); link(bone); bone.parent = beat
    cu.materials.append(silver_m)
    pivot.rotation_euler = (0, 0, math.radians(dir_deg))
    return pivot, beat, dir_deg, mirror, phase


WINGS = []
for side in (+1, -1):
    for k, (deg, z, ph) in enumerate([(62.0, 0.00, 0.00), (4.0, -0.16, 0.06), (-54.0, -0.32, 0.12)]):
        d = deg if side > 0 else 180.0 - deg
        WINGS.append(build_wing("W%d%s" % (k, 'R' if side > 0 else 'L'), d, side, z, ph))

# ------------------------------------------------------------------ colours: one hue per feather, one iris per eye
import colorsys


def s2l(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def hue_dist(a_, b_):
    d_ = abs(a_ - b_) % 1.0
    return min(d_, 1.0 - d_)


def assign(points, values, dist_fn, radius, seed, cap):
    """Hill-climb a permutation of `values` over `points` so that close neighbours differ most."""
    n_ = len(points)
    nb = [[] for _ in range(n_)]
    for i in range(n_):
        for j in range(i + 1, n_):
            dd = (points[i] - points[j]).length
            if dd < radius:
                w = 1.0 - dd / radius
                nb[i].append((j, w)); nb[j].append((i, w))
    r_ = random.Random(seed)
    perm = list(range(len(values)))
    r_.shuffle(perm)
    perm = perm[:n_]

    def local(i, vi):
        return sum(w * min(dist_fn(values[vi], values[perm[j]]), cap) for j, w in nb[i])
    for it in range(40000):
        i, j = r_.sample(range(n_), 2)
        before = local(i, perm[i]) + local(j, perm[j])
        perm[i], perm[j] = perm[j], perm[i]
        after = local(i, perm[i]) + local(j, perm[j])
        if after < before:
            perm[i], perm[j] = perm[j], perm[i]
    worst = min((dist_fn(values[perm[i]], values[perm[j]]), i, j) for i in range(n_) for j, w in nb[i] if w > 0.5) \
        if any(w > 0.5 for i in range(n_) for j, w in nb[i]) else (1.0, 0, 0)
    return perm, worst[0]


bpy.context.view_layer.update()
NFE = len(FEATHER_OBS)
fpts = [fo.matrix_world @ Vector((L * 0.55, 0, 0)) for fo, L in FEATHER_OBS]
HUES = [((k * 0.6180339887) + 0.03) % 1.0 for k in range(NFE)]
fperm, fworst = assign(fpts, HUES, hue_dist, 0.16, 3, 0.22)
for k, (fo, L) in enumerate(FEATHER_OBS):
    h = HUES[fperm[k]]
    sat = 0.80 + 0.15 * ((k * 0.377) % 1.0)
    val = 0.66 + 0.20 * ((k * 0.531) % 1.0)
    fo.color = (*s2l(colorsys.hsv_to_rgb(h, sat, val)), 1.0)
print("feathers: %d, closest overlapping neighbours differ by %.0f degrees of hue" % (NFE, fworst * 360))

EYE_COLOURS = [("sapphire", (0.08, 0.28, 0.88)), ("emerald", (0.02, 0.66, 0.28)), ("violet", (0.55, 0.18, 0.92)),
               ("crimson", (0.86, 0.04, 0.14)), ("teal", (0.00, 0.60, 0.62)), ("hazel", (0.58, 0.46, 0.14)),
               ("ice blue", (0.55, 0.86, 1.00)), ("rose", (1.00, 0.42, 0.64)), ("jade", (0.30, 0.78, 0.48)),
               ("magenta", (0.92, 0.10, 0.78)), ("copper", (0.86, 0.38, 0.14)), ("cobalt", (0.12, 0.22, 0.72)),
               ("chartreuse", (0.62, 0.92, 0.08)), ("turquoise", (0.12, 0.86, 0.80)), ("lilac", (0.76, 0.58, 0.98)),
               ("orange", (1.00, 0.42, 0.00)), ("ruby", (0.66, 0.00, 0.26)), ("aquamarine", (0.42, 0.96, 0.76)),
               ("indigo", (0.30, 0.12, 0.68)), ("honey", (0.74, 0.48, 0.12)), ("silver", (0.66, 0.72, 0.78)),
               ("scarlet", (1.00, 0.18, 0.08)), ("coral", (1.00, 0.50, 0.40)), ("plum", (0.52, 0.16, 0.40))]


def lab(c):
    r, g, b2 = s2l(c)
    X = 0.4124 * r + 0.3576 * g + 0.1805 * b2
    Y = 0.2126 * r + 0.7152 * g + 0.0722 * b2
    Z = 0.0193 * r + 0.1192 * g + 0.9505 * b2
    f = lambda q: q ** (1 / 3) if q > 0.008856 else 7.787 * q + 16 / 116
    fx, fy, fz = f(X / 0.9505), f(Y), f(Z / 1.089)
    return Vector((116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz)))


def iris_stops(c):
    c = s2l(c)
    return [(0.00, tuple(0.03 * x for x in c)), (0.10, tuple(0.35 * x for x in c)), (0.30, c),
            (0.55, tuple(0.80 * x for x in c)), (0.80, tuple(0.35 * x for x in c)), (0.92, tuple(0.08 * x for x in c)),
            (1.00, (0.010, 0.008, 0.008))]


assert len(EYE_COLOURS) >= len(ALL_EYES)
epts = [E['root'].matrix_world.translation.copy() for E in ALL_EYES]
ELABS = [lab(c) for _, c in EYE_COLOURS]
eperm, eworst = assign(epts, list(range(len(EYE_COLOURS))), lambda a_, b_: (ELABS[a_] - ELABS[b_]).length, 0.45, 5, 70.0)
W_PUPILS = []
for k, E in enumerate(ALL_EYES):
    nm_, col = EYE_COLOURS[eperm[k]]
    m_, pn, _ = eye_material("WingIris_%s" % nm_, RE_W, ri=0.54, rp=0.22, fibres=False, veins=False, glow=1.6,
                             sclera=(0.84, 0.81, 0.76), iris_stops=iris_stops(col))
    for ch in E['ball'].children:
        ch.material_slots[0].link = 'OBJECT'
        ch.material_slots[0].material = m_
    W_PUPILS.append((pn, rng.uniform(0, TAU)))
    E['colour'] = nm_
print("wing eyes: %d, closest neighbours differ by dE %.0f" % (len(ALL_EYES), eworst))

# ------------------------------------------------------------------ Metatron's cube ring (behind)
met_m = gold("MetGold", (1.0, 0.78, 0.42), rough=0.12)
met_m.node_tree.nodes["Principled BSDF"].inputs['Emission Color'].default_value = (1.0, 0.70, 0.35, 1)
met_m.node_tree.nodes["Principled BSDF"].inputs['Emission Strength'].default_value = 1.2
mc = bpy.data.curves.new("Metatron", 'CURVE'); mc.dimensions = '3D'
mc.bevel_depth = 0.0075; mc.bevel_resolution = 2
DM = 0.355
cen = [Vector((0, 0, 0))]
for ring_k in (1, 2):
    for k in range(6):
        t = math.radians(90 + 60 * k)
        cen.append(Vector((math.cos(t), math.sin(t), 0)) * DM * ring_k)


def poly(points, closed=False):
    sp = mc.splines.new('POLY'); sp.points.add(len(points) - 1)
    for p, q in zip(sp.points, points):
        p.co = (q[0], q[1], q[2], 1)
    sp.use_cyclic_u = closed


for i in range(len(cen)):
    for j in range(i + 1, len(cen)):
        poly([cen[i], cen[j]])
for c in cen:
    poly([c + Vector((math.cos(TAU * k / 48), math.sin(TAU * k / 48), 0)) * DM * 0.5 for k in range(48)], True)
for rr in (0.955, 0.995):
    poly([Vector((math.cos(TAU * k / 180), math.sin(TAU * k / 180), 0)) * rr for k in range(180)], True)
# small hexagram between the two outer circles
met = bpy.data.objects.new("MetatronOb", mc); link(met)
met.parent = root
met.location = (0, 0, -0.55)
mc.materials.append(met_m)
no_shadow(met)
met.visible_shadow = False

# ------------------------------------------------------------------ core: eye in a crown of flame
RE_C = 0.105
ceye_mat, c_pupil, c_rot = eye_material("CoreEye", RE_C, ri=0.48, rp=0.17, fibres=True, M=6, veins=False, glow=0.6)
CE = make_eye("CoreEye", RE_C, ceye_mat, lid_m, open_up=34, open_lo=30, span_up=62, span_lo=60,
              lid_gap=0.08, lid_thick=0.10, segs=64, margin_mat=lash_m)
CE['root'].parent = root
CE['root'].location = (0, 0, 0.22)
# a gold almond setting around the core eye
setting = lathe("CoreSetting", [(RE_C * 1.05, -0.02), (RE_C * 1.22, 0.02), (RE_C * 1.34, 0.045), (RE_C * 1.45, 0.03),
                                (RE_C * 1.50, -0.01)], segments=96, mat=gold_b)
setting.parent = root
setting.location = (0, 0, 0.22)
flame_m, flame_em = glow_material("Flame", 12.0, 0.0, 1.0, (1.0, 0.58, 0.20), 1.0, axis='X')
FLAMES = []
fl_rng = random.Random(5)
for k in range(14):
    ang = 90 + 360.0 * k / 14
    fp = empty("FlameP%d" % k); fp.parent = root; fp.location = (0, 0, 0.17)
    fp.rotation_euler = (0, 0, math.radians(ang))
    L = 0.25 if k % 2 == 0 else 0.18
    bm = bmesh.new()
    pts = []
    for i in range(13):
        uu = i / 12
        hw = 0.045 * math.sin(math.pi * uu ** 0.6) * (1 - 0.3 * uu)
        pts.append((uu, hw))
    vs_top = [bm.verts.new((uu, hw / L, 0)) for uu, hw in pts]
    vs_bot = [bm.verts.new((uu, -hw / L, 0)) for uu, hw in pts]
    for i in range(12):
        try:
            bm.faces.new((vs_bot[i], vs_bot[i + 1], vs_top[i + 1], vs_top[i]))
        except ValueError:
            pass
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-7)
    fo = mesh_object("Flame%d" % k, bm, flame_m, smooth=False)
    fo.parent = fp
    fo.location = (0.10, 0, 0)
    fo.scale = (L, L, 1)
    no_shadow(fo)
    FLAMES.append((fp, fo, L, ang, fl_rng.choice([2, 3, 4, 5]), fl_rng.random() * TAU, fl_rng.choice([1, 2, 3])))
halo_m, halo_em = glow_material("CoreHalo", 2.2, 0.0, 0.36, (1.0, 0.70, 0.36), 2.4)
hbm = bmesh.new(); bmesh.ops.create_circle(hbm, cap_ends=True, segments=64, radius=0.42)
halo = mesh_object("CoreHalo", hbm, halo_m, smooth=False); halo.parent = root; halo.location = (0, 0, 0.12)
no_shadow(halo)
bg_m, bg_em = glow_material("BackHalo", 0.8, 0.0, 1.05, (1.0, 0.72, 0.40), 2.2)
hbm = bmesh.new(); bmesh.ops.create_circle(hbm, cap_ends=True, segments=96, radius=1.05)
bgh = mesh_object("BackHalo", hbm, bg_m, smooth=False); bgh.parent = root; bgh.location = (0, 0, -0.9)
no_shadow(bgh)

CORE_PROFILE = [0.5, 1.0, 0.8, 0.4, 0.1]          # core-eye blink, frames 23-27 of 36
def blink_at(t, start36, profile):
    """Lid closure at loop time t for a blink that starts at frame `start36` of a 36-frame loop; the
    profile is given per 36-loop frame and interpolated, so any frame count gives the same motion."""
    k = t * 36.0 - start36
    pts = [0.0] + list(profile) + [0.0]
    x = k + 1.0
    if x <= 0.0 or x >= len(pts) - 1:
        return 0.0
    i = int(math.floor(x))
    f = x - i
    return pts[i] * (1 - f) + pts[i + 1] * f


CL = [0.5, 1.0, 0.75, 0.35, 0.08]
cam_dir = Vector((0, -1, 0))
for fr in FR:
    t = fr / NF
    # wings: sweep in the picture plane and fold toward the viewer, one beat per loop
    for pivot, beat, dir_deg, mirror, ph in WINGS:
        w = TAU * (t - ph)
        sweep = 9.0 * math.sin(w)
        fold = 24.0 * math.sin(w + 0.9)
        pivot.rotation_euler = (0, 0, math.radians(dir_deg + sweep * mirror))
        beat.rotation_euler = (0, math.radians(-fold), 0)
    for fp, ang, row, ph in FEATHERS:
        spread = 1.0 + 0.14 * math.sin(TAU * (t - ph) + 1.6) * (1.0 if row == 0 else 0.6)
        fp.rotation_euler = (0, 0, math.radians(ang * spread))
    met.rotation_euler = (0, 0, math.radians(60.0 * t))
    flick = 1.0 + 0.07 * math.sin(TAU * 3 * t) + 0.05 * math.sin(TAU * 7 * t + 1.3) + 0.03 * math.sin(TAU * 11 * t + 0.4)
    flame_em.inputs['Strength'].default_value = 12.0 * flick
    halo_em.inputs['Strength'].default_value = 2.2 * flick
    for fp, fo, L, ang, k1, p1, k2 in FLAMES:
        s = 1.0 + 0.16 * math.sin(TAU * k1 * t + p1) + 0.06 * math.sin(TAU * 7 * t + p1 * 2)
        fo.scale = (L * s, L * (0.9 + 0.1 * s), 1)
        fp.rotation_euler = (0, 0, math.radians(ang + 4.0 * math.sin(TAU * k2 * t + p1)))
    c_rot.outputs[0].default_value = 0.0
    c_pupil.outputs[0].default_value = 0.17 + 0.03 * math.sin(TAU * t)
    for pn, ph in W_PUPILS:
        pn.outputs[0].default_value = 0.22 + 0.03 * math.sin(TAU * t + ph)
    CE['close'](blink_at(t, 23, CORE_PROFILE))
    bpy.context.view_layer.update()
    for E in ALL_EYES:
        c = 0.0
        if E['blink'] is not None:
            c = blink_at(t, E['blink'], CL)
        E['close'](c)
        aim_ball(E, cam_dir, 32.0)
    render_to(os.path.join(OUT, "f_%04d.exr" % fr))
