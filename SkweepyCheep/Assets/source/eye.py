"""eye.png: the All-Seeing Eye (36-frame loop). blender -b --factory-startup -P eye.py -- <outdir> [frames] [samples]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh, math
from mathutils import Vector, Matrix
from common import *
from eyes import *

a = args()
OUT = a[0]
NF = 36
FR = list(range(NF)) if len(a) < 2 or a[1] == 'all' else [int(x) for x in a[1].split(',')]
SAMPLES = int(a[2]) if len(a) > 2 else 128
RES = int(a[3]) if len(a) > 3 else 512
os.makedirs(OUT, exist_ok=True)

reset()
setup_render(RES, RES, samples=SAMPLES)
studio_world(0.8)
standard_lights(1.0, key=1.0, rim=1.2, fill=0.8)
add_area("Catch", (-1.6, -6.0, 2.2), (0, 0, 0), size=0.5, energy=120, color=(1.0, 0.97, 0.92))
FILL = 0.955                               # the outer ring (radius 1.0) reaches 95.5 % of the half frame
add_camera((0, -30, 0), (0, 0, 0), ortho_scale=2.0 * 1.005 / FILL)

root = empty("Root")
root.rotation_euler = (math.radians(90), 0, 0)    # build in panel space: +Z toward the viewer

def P(ob):
    ob.parent = root
    return ob

gold_m = gold("Gold", GOLD, rough=0.14)
gold_b = gold("GoldBright", (1.0, 0.80, 0.45), rough=0.10)
engrave = principled("Engrave", (0.03, 0.02, 0.012), rough=0.4)

# ------------------------------------------------------------------ outer ring
ring_prof = [(0.876, -0.02), (0.876, 0.004), (0.879, 0.012), (0.885, 0.016), (0.891, 0.014), (0.895, 0.010)]
for _i in range(1, 12):
    _r = 0.895 + (0.981 - 0.895) * _i / 12
    ring_prof.append((_r, 0.010 + 0.024 * math.sin(math.pi * _i / 12) ** 0.8))
ring_prof += [(0.981, 0.010), (0.985, 0.014), (0.991, 0.016), (0.997, 0.012), (1.0, 0.004), (1.0, -0.02)]
ring = P(lathe("Ring", ring_prof, segments=360, mat=gold_m, loop=True))
ring.data.use_auto_smooth = True
ring.data.auto_smooth_angle = math.radians(40)


def prism(bm, pts, z0, z1):
    bot = [bm.verts.new((p[0], p[1], z0)) for p in pts]
    top = [bm.verts.new((p[0], p[1], z1)) for p in pts]
    bm.faces.new(bot[::-1]); bm.faces.new(top)
    n = len(pts)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((bot[i], bot[j], top[j], top[i]))


def circle_pts(c, r, n=24, a0=0, a1=2 * math.pi):
    return [(c[0] + r * math.cos(a0 + (a1 - a0) * i / n), c[1] + r * math.sin(a0 + (a1 - a0) * i / n)) for i in range(n)]


def symbol(bm, kind, ang, rad=0.9375, size=0.036):
    """engraving cutters; local frame: u = radial, v = tangential"""
    c = Vector((rad * math.cos(ang), rad * math.sin(ang)))
    ur = Vector((math.cos(ang), math.sin(ang))); vt = Vector((-ur.y, ur.x))
    def T(p):
        q = c + ur * p[1] + vt * p[0]
        return (q.x, q.y)
    z0, z1 = 0.006, 0.08
    if kind == 'sun':
        outer = circle_pts((0, 0), size * 0.95, 28)
        inner = circle_pts((0, 0), size * 0.62, 28)
        # ring as many small quads (annulus)
        for i in range(28):
            j = (i + 1) % 28
            prism(bm, [T(outer[i]), T(outer[j]), T(inner[j]), T(inner[i])], z0, z1)
        prism(bm, [T(p) for p in circle_pts((0, 0), size * 0.28, 16)], z0, z1)
    elif kind == 'star':
        pts = []
        for i in range(8):
            r = size * (1.05 if i % 2 == 0 else 0.30)
            t = math.pi / 2 + i * math.pi / 4
            pts.append((r * math.cos(t), r * math.sin(t)))
        prism(bm, [T(p) for p in pts], z0, z1)
    elif kind == 'moon':
        r1, r2, d = size * 0.95, size * 0.80, size * 0.45
        # crescent opening outward (+u): outer arc of circle 1, inner arc of circle 2 shifted toward +u
        # intersection angle
        xa = (r1 * r1 - r2 * r2 + d * d) / (2 * d)
        ya = math.sqrt(max(r1 * r1 - xa * xa, 0))
        a1 = math.atan2(ya, xa)
        a2 = math.atan2(ya, xa - d)
        n = 20
        pts = []
        for i in range(n + 1):        # circle 1, from a1 to 2pi - a1 through the back (-u)
            t = a1 + (2 * math.pi - 2 * a1) * i / n
            pts.append((r1 * math.sin(t), r1 * math.cos(t)))
        for i in range(1, n):          # circle 2 back
            t = (2 * math.pi - a2) - (2 * math.pi - 2 * a2) * i / n
            pts.append((r2 * math.sin(t), d + r2 * math.cos(t)))
        # decompose into a fan of quads between the arcs to keep prisms convex-ish
        outer = pts[:n + 1]
        inner = [outer[0]] + pts[n + 1:] + [outer[-1]]
        for i in range(n):
            prism(bm, [T(outer[i]), T(outer[i + 1]), T(inner[i + 1]), T(inner[i])], z0, z1)


cut = bmesh.new()
kinds = ['sun', 'star', 'moon', 'star']
for k in range(24):
    symbol(cut, kinds[k % 4], math.radians(90 + 15 * k))
bmesh.ops.remove_doubles(cut, verts=cut.verts, dist=1e-7)
cutter = mesh_object("RingCut", cut, engrave, smooth=False)
cutter.parent = ring
cutter.hide_render = True
bm_ = ring.modifiers.new("Engrave", 'BOOLEAN')
bm_.operation = 'DIFFERENCE'; bm_.solver = 'EXACT'; bm_.object = cutter; bm_.material_mode = 'TRANSFER'

# ------------------------------------------------------------------ rays (light)
def ray_material(name, strength=6.0, r0=0.40, r1=0.95, color=(1.0, 0.78, 0.42)):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear()
    b = NB(nt)
    o = b.n('ShaderNodeOutputMaterial')
    tc = b.n('ShaderNodeTexCoord')
    r = b.vmath('LENGTH', b.comb(b.sep(tc.outputs['Object'])[0], b.sep(tc.outputs['Object'])[1], 0.0))
    fade = b.maprange(r, r1, r0, 0.0, 1.0)
    fade = b.math('POWER', fade, 1.6)
    em = b.n('ShaderNodeEmission')
    em.inputs['Color'].default_value = (*color, 1)
    b._in(em.inputs['Strength'], strength)
    tr = b.n('ShaderNodeBsdfTransparent')
    mx = b.n('ShaderNodeMixShader')
    b._in(mx.inputs[0], fade)
    nt.links.new(tr.outputs[0], mx.inputs[1])
    nt.links.new(em.outputs[0], mx.inputs[2])
    nt.links.new(mx.outputs[0], o.inputs[0])
    return m, em

rays_root = P(empty("Rays"))
rm, ray_em = ray_material("RayLight", 4.0, 0.30, 0.90, (1.0, 0.66, 0.28))
rbm = bmesh.new()
for k in range(24):
    ang = math.radians(90 + 15 * k + 7.5)
    long_ = k % 2 == 0
    r0, r1 = 0.30, (0.875 if long_ else 0.74)
    w0 = 0.085 if long_ else 0.060
    d = Vector((math.cos(ang), math.sin(ang), 0)); n = Vector((-d.y, d.x, 0))
    pts = [d * r0 + n * w0 / 2, d * r1, d * r0 - n * w0 / 2]
    vs = [rbm.verts.new((p.x, p.y, -0.14)) for p in pts]
    rbm.faces.new(vs)
rays = mesh_object("RayMesh", rbm, rm, smooth=False)
rays.parent = rays_root

# soft halo disc behind everything
hm, halo_em = ray_material("Halo", 1.6, 0.0, 0.92, (1.0, 0.70, 0.36))
hbm = bmesh.new()
bmesh.ops.create_circle(hbm, cap_ends=True, segments=96, radius=0.95)
for v in hbm.verts:
    v.co.z = -0.75
halo = P(mesh_object("HaloDisc", hbm, hm, smooth=False))

# ------------------------------------------------------------------ triangle frame
RT = 0.935           # outer circumradius
FW = 0.068           # frame width (inradius offset)
def tri(circ, z):
    return [Vector((circ * math.cos(math.radians(90 + 120 * i)), circ * math.sin(math.radians(90 + 120 * i)), z)) for i in range(3)]

loops = [(0.0, -0.03), (0.0, 0.004), (0.010, 0.030), (0.030, 0.052), (0.050, 0.034), (FW, 0.012), (FW + 0.004, -0.03)]
tbm = bmesh.new()
vl = []
for d, z in loops:
    vl.append([tbm.verts.new(v) for v in tri(RT - 2 * d, z)])
for i in range(len(vl) - 1):
    for j in range(3):
        k = (j + 1) % 3
        tbm.faces.new((vl[i][j], vl[i][k], vl[i + 1][k], vl[i + 1][j]))
frame = P(mesh_object("TriFrame", tbm, gold_b))
frame.data.use_auto_smooth = True
frame.data.auto_smooth_angle = math.radians(25)

# ------------------------------------------------------------------ eye
R = 0.32
YE = -0.075
ZP = -0.012                     # panel plane
ZE = ZP - 1.0 * R               # eyeball centre depth
eye_mat, pupil_node, iris_rot = eye_material("EyeMat", R, ri=0.42, rp=0.17, fibres=True, M=6)
lid_m = gold("LidGold", (1.0, 0.76, 0.40), rough=0.13)
lash_m = principled("Lash", (0.02, 0.012, 0.008), rough=0.4)
E = make_eye("Eye", R, eye_mat, lid_m, open_up=36, open_lo=30, cornea=True, segs=96, margin_mat=lash_m)
E['root'].parent = root
E['root'].location = (0, YE, ZE)

def almond(W, Hu, Hl, n=160):
    pts = []
    for i in range(n):
        t = 2 * math.pi * i / n
        s = math.sin(t)
        H = Hu if s >= 0 else Hl
        pts.append((W * math.cos(t), H * s * abs(s)))
    return pts

RS = 1.23 * R
NA = 160
hole = (0.93 * R, 0.56 * R, 0.44 * R)
mound = (1.44 * R, 0.98 * R, 0.80 * R)
mbm = bmesh.new()
rows = []
K = 14
for i in range(K + 1):
    s = i / K
    W = hole[0] + (mound[0] - hole[0]) * s
    Hu = hole[1] + (mound[1] - hole[1]) * s
    Hl = hole[2] + (mound[2] - hole[2]) * s
    row = []
    for (x, y) in almond(W, Hu, Hl, NA):
        rr2 = x * x + y * y
        zs = math.sqrt(max(RS * RS - rr2, 0.0))
        zrel = max(zs, ZP - ZE)
        bump = 0.075 * R * (math.sin(math.pi * min(s * 1.25, 1.0)) ** 0.7)
        if i == 0:
            zrel = math.sqrt(max((1.205 * R) ** 2 - rr2, 0.0)) + 0.01 * R
        row.append(mbm.verts.new((x, y + YE, ZE + zrel + bump)))
    rows.append(row)
for i in range(K):
    for j in range(NA):
        k = (j + 1) % NA
        mbm.faces.new((rows[i][j], rows[i][k], rows[i + 1][k], rows[i + 1][j]))
moundob = P(mesh_object("Mound", mbm, gold_m))
sub = moundob.modifiers.new("Sub", 'SUBSURF'); sub.levels = 1; sub.render_levels = 2

# panel: flat dark triangle with an almond hole hidden under the mound
panel_m = principled("Obsidian", (0.008, 0.006, 0.005), rough=0.3, Specular_IOR_Level=0.15)
_nt = panel_m.node_tree; _P = _nt.nodes["Principled BSDF"]; _b = NB(_nt)
_tc = _b.n('ShaderNodeTexCoord')
_o = _tc.outputs['Object']
_vor = _b.n('ShaderNodeTexVoronoi'); _vor.inputs['Scale'].default_value = 26.0
_b._in(_vor.inputs['Vector'], _o)
_star = _b.maprange(_vor.outputs['Distance'], 0.10, 0.0, 0.0, 1.0)
_sel = _b.maprange(_b.sep(_vor.outputs['Color'])[0], 0.55, 0.75, 0.0, 1.0)
_star = _b.math('MULTIPLY', _b.math('MULTIPLY', _star, _sel), 14.0)
_ox, _oy, _oz = _b.sep(_o)
_d = _b.vmath('LENGTH', _b.comb(_ox, _b.math('SUBTRACT', _oy, -0.075), 0.0))
_aura = _b.math('MULTIPLY', _b.math('POWER', _b.maprange(_d, 0.50, 0.0, 0.0, 1.0, smooth=False), 2.6), 1.4)
_b._in(_P.inputs['Emission Color'], (1.0, 0.58, 0.22, 1))
_b._in(_P.inputs['Emission Strength'], _b.math('ADD', _star, _aura))
pbm = bmesh.new()
pv = [pbm.verts.new(v) for v in tri(RT - 2 * FW + 0.02, ZP)]
pbm.faces.new(pv)
panel = P(mesh_object("Panel", pbm, panel_m, smooth=False))
sol = panel.modifiers.new("Sol", 'SOLIDIFY'); sol.thickness = 0.02; sol.offset = -1
hbm2 = bmesh.new()
ha = almond(1.30 * R, 0.86 * R, 0.70 * R, 96)
prism(hbm2, [(x, y + YE) for x, y in ha], ZP - 0.2, ZP + 0.2)
holecut = P(mesh_object("HoleCut", hbm2, panel_m, smooth=False))
holecut.hide_render = True
bo = panel.modifiers.new("Hole", 'BOOLEAN'); bo.operation = 'DIFFERENCE'; bo.solver = 'EXACT'; bo.object = holecut

BLINK = {15: 0.40, 16: 0.92, 17: 1.0, 18: 0.62, 19: 0.22, 20: 0.04}
bpy.context.view_layer.update()
bake_modifiers(ring)
bake_modifiers(panel)
for f in FR:
    t = f / NF
    ring.rotation_euler = (0, 0, math.radians(-60.0 * t))
    rays_root.rotation_euler = (0, 0, math.radians(30.0 * t))
    iris_rot.outputs[0].default_value = math.radians(60.0 * t)
    pupil_node.outputs[0].default_value = 0.165 + 0.04 * math.sin(2 * math.pi * t)
    E['close'](BLINK.get(f, 0.0))
    ray_em.inputs['Strength'].default_value = 4.0 * (1.0 + 0.12 * math.sin(2 * math.pi * t))
    render_to(os.path.join(OUT, "f_%04d.exr" % f))
