"""ophan.png: Angel One, an Ophan - three nested tumbling golden wheels around a core of light, with a
swarm of free-floating eyes, every one with a different iris colour.
blender -b --factory-startup -P ophan.py -- <outdir> [frames] [samples] [res]

Seamless loop (36 frames):
* every wheel tumbles exactly 180 degrees about an axis lying in its own plane (a wheel is symmetric
  under that half turn), the three wheels 60 degrees out of phase;
* every eye runs a whole number of turns (+-1 or +-2) around its own small orbit circle per loop; the
  bobbing / wobbling terms are sines with whole numbers of cycles per loop; blinks never straddle the
  loop boundary - so frame 36 == frame 0.
No eye ever touches a wheel: eyes either ride on spheres that lie in the radial gaps between the
wheels (a wheel only occupies its own radial band whatever its orientation), or orbit in front of /
behind the whole wheel assembly (distance from the centre > outer wheel radius). Eye-eye clearance and
the frame margin are verified over 360 time steps before anything is built."""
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
RES = int(a[3]) if len(a) > 3 else 448
os.makedirs(OUT, exist_ok=True)
TAU = 2 * math.pi

reset()
setup_render(RES, RES, samples=SAMPLES)
studio_world(0.8)
standard_lights(1.0, key=1.0, rim=1.3, fill=0.9)
FILL = 0.955                               # solid content reaches 95.5 % of the half frame (~4.5 % margin)
CONTENT_R = 1.03                           # largest projected radius of wheels + eyes (measured)
ORTHO = 2.0 * CONTENT_R / FILL
add_camera((0, -30, 0), (0, 0, 0), ortho_scale=ORTHO)
UNIT_PX = RES / ORTHO                      # pixels per scene unit
FRAME_R = 1.04                             # max projected radius of anything solid (about 13 px margin)

root = empty("Root")
root.rotation_euler = (math.radians(90), 0, 0)     # local +Z toward the viewer, +Y up

gold_m = gold("Gold", GOLD, rough=0.14)
lid_m = gold("LidGold", (1.0, 0.74, 0.36), rough=0.14)
lash_m = principled("Lash", (0.03, 0.018, 0.01), rough=0.45)

# ------------------------------------------------------------------ wheels (no eyes; engraved bands)
WHW, WTH = 0.045, 0.034                    # radial half-width, axial half-thickness


def wheel_profile(rmid, hw=WHW, th=WTH, n=96):
    """Rounded band cross-section with an engraved groove along the middle of both faces and the rims."""
    pts = []
    for i in range(n):
        t = TAU * i / n
        c, s = math.cos(t), math.sin(t)
        r = rmid + hw * math.copysign(abs(c) ** 0.45, c)
        z = th * math.copysign(abs(s) ** 0.45, s)
        g = math.exp(-((r - rmid) / 0.0075) ** 2) * abs(s) ** 4          # face groove
        z -= math.copysign(0.0065 * g, z)
        g2 = math.exp(-(z / 0.0060) ** 2) * abs(c) ** 4                   # rim groove
        r -= math.copysign(0.0055 * g2, c)
        pts.append((r, z))
    return pts


# (r_mid, tumble-axis orientation (wheel-local X in panel space), phase, direction)
WHEELS = [(0.300, Euler((0, 0, math.radians(45)), 'XYZ'), 120.0, +1),
          (0.615, Euler((0, 0, 0), 'XYZ'), 60.0, +1),
          (0.940, Euler((0, 0, math.radians(90)), 'XYZ'), 0.0, +1)]
TUMBLE = []
for i, (rm, fix, ph, dr) in enumerate(WHEELS):
    holder = empty("Fix%d" % i); holder.parent = root; holder.rotation_euler = fix
    tum = empty("Tumble%d" % i); tum.parent = holder
    w = lathe("Wheel%d" % i, wheel_profile(rm), segments=256, mat=gold_m, loop=True)
    w.data.use_auto_smooth = True; w.data.auto_smooth_angle = math.radians(50)
    w.parent = tum
    TUMBLE.append((tum, ph, dr))
WB = [(rm - WHW - 0.004, rm + WHW + 0.004) for rm, _, _, _ in WHEELS]   # radial bands occupied by wheels
CORE_R = 0.10                                                            # keep clear of the core sphere (r 0.085)

# ------------------------------------------------------------------ floating-eye orbits
LID_K = 1.16                    # lid shell outer radius / eyeball radius
rng = random.Random(4242)


def unit(v):
    return v / v.length


def basis(axis):
    a_ = unit(axis)
    h = Vector((1, 0, 0)) if abs(a_.x) < 0.9 else Vector((0, 1, 0))
    u = unit(a_.cross(h))
    return a_, u, a_.cross(u)


class Orbit:
    """kind 'shell': small circle on a sphere of radius d (constant distance from the centre).
    kind 'layer': tilted circle in front of / behind the wheels."""

    def __init__(self, kind, **k):
        self.kind = kind
        self.__dict__.update(k)

    def pos(self, t):
        th = self.theta0 + TAU * self.k * t
        if self.kind == 'shell':
            al = self.alpha + self.alpha_amp * math.sin(TAU * self.m * t + self.psi)
            return self.d * (math.cos(al) * self.ax + math.sin(al) * (math.cos(th) * self.u + math.sin(th) * self.v))
        p = Vector((self.rho * math.cos(th), self.rho * math.sin(th), self.bob * math.sin(TAU * self.m * t + self.psi)))
        return self.c + self.tilt @ p


def make_orbit(kind, r_e):
    if kind in ('core', 'inner', 'outer'):
        lo, hi = {'core': (CORE_R, WB[0][0]), 'inner': (WB[0][1], WB[1][0]), 'outer': (WB[1][1], WB[2][0])}[kind]
        d = 0.5 * (lo + hi)
        ax = unit(Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-0.2, 1.0))))
        ax_, u, v = basis(ax)
        span = {'core': (40, 70), 'inner': (22, 42), 'outer': (14, 28)}[kind]
        return Orbit('shell', d=d, ax=ax_, u=u, v=v, alpha=math.radians(rng.uniform(*span)),
                     alpha_amp=math.radians(rng.uniform(2, 5)), m=rng.choice([1, 2, 3]), psi=rng.uniform(0, TAU),
                     theta0=rng.uniform(0, TAU), k=rng.choice([-2, 2]) if kind == 'core' else rng.choice([-1, 1]))
    front = kind == 'front'
    z0 = rng.uniform(1.12, 1.30) * (1 if front else -1)
    ang = rng.uniform(0, TAU)
    cr = rng.uniform(0.35, 0.72) if front else rng.uniform(0.2, 0.6)
    tilt = Euler((math.radians(rng.uniform(-25, 25)), math.radians(rng.uniform(-25, 25)), 0), 'XYZ').to_matrix()
    return Orbit('layer', c=Vector((cr * math.cos(ang), cr * math.sin(ang), z0)), rho=rng.uniform(0.10, 0.26),
                 tilt=tilt, bob=rng.uniform(0.03, 0.06), m=rng.choice([1, 2]), psi=rng.uniform(0, TAU),
                 theta0=rng.uniform(0, TAU), k=rng.choice([-1, 1]))


TS = [i / 360.0 for i in range(360)]


def ok_alone(o, kind, r_e):
    re_ = LID_K * r_e
    for t in TS[::3]:
        p = o.pos(t)
        dxy = math.hypot(p.x, p.y)
        if dxy + re_ > FRAME_R:
            return False
        dd = p.length
        if kind == 'shell_check':
            pass
        if o.kind == 'shell':
            lo, hi = {'core': (CORE_R, WB[0][0]), 'inner': (WB[0][1], WB[1][0]), 'outer': (WB[1][1], WB[2][0])}[kind]
            if dd - re_ < lo + 0.006 or dd + re_ > hi - 0.006:
                return False
        else:
            if dd - re_ < WB[2][1] + 0.03:
                return False
            if kind == 'front' and dxy < 0.30:          # keep the core visible
                return False
    return True


PLAN = ([('front', rng.uniform(0.090, 0.110)) for _ in range(7)] + [('back', rng.uniform(0.085, 0.098)) for _ in range(3)]
        + [('outer', rng.uniform(0.078, 0.088)) for _ in range(6)] + [('inner', rng.uniform(0.074, 0.083)) for _ in range(5)]
        + [('core', 0.052) for _ in range(3)])
placed = []                     # (kind, r_e, orbit, precomputed positions)
for kind, r_e in PLAN:
    for attempt in range(4000):
        o = make_orbit(kind, r_e)
        if not ok_alone(o, kind, r_e):
            continue
        P = [o.pos(t) for t in TS]
        good = True
        for k2, r2, o2, P2 in placed:
            need = LID_K * (r_e + r2) + 0.02
            if any((P[i] - P2[i]).length < need for i in range(len(TS))):
                good = False
                break
        if good:
            placed.append((kind, r_e, o, P))
            break
    else:
        raise RuntimeError("could not place a %s eye" % kind)
print("placed %d eyes" % len(placed))

# ------------------------------------------------------------------ iris colours (one per eye)
NAMED = [("sapphire", (0.08, 0.28, 0.88)), ("emerald", (0.02, 0.66, 0.28)), ("amber", (1.00, 0.60, 0.04)),
         ("violet", (0.55, 0.18, 0.92)), ("crimson", (0.86, 0.04, 0.14)), ("teal", (0.00, 0.60, 0.62)),
         ("gold", (1.00, 0.80, 0.12)), ("hazel", (0.58, 0.46, 0.14)), ("ice blue", (0.55, 0.86, 1.00)),
         ("rose", (1.00, 0.42, 0.64)), ("jade", (0.30, 0.78, 0.48)), ("magenta", (0.92, 0.10, 0.78)),
         ("copper", (0.86, 0.38, 0.14)), ("cobalt", (0.12, 0.22, 0.72)), ("chartreuse", (0.62, 0.92, 0.08)),
         ("turquoise", (0.12, 0.86, 0.80)), ("lilac", (0.76, 0.58, 0.98)), ("orange", (1.00, 0.42, 0.00)),
         ("ruby", (0.66, 0.00, 0.26)), ("aquamarine", (0.42, 0.96, 0.76)), ("indigo", (0.30, 0.12, 0.68)),
         ("honey", (0.74, 0.48, 0.12)), ("silver", (0.66, 0.72, 0.78)), ("scarlet", (1.00, 0.18, 0.08))]
assert len(NAMED) >= len(placed)


def s2l(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def lab(c):
    # rough perceptual coordinates (linear RGB -> XYZ -> Lab)
    r, g, b = s2l(c)
    X = 0.4124 * r + 0.3576 * g + 0.1805 * b
    Y = 0.2126 * r + 0.7152 * g + 0.0722 * b
    Z = 0.0193 * r + 0.1192 * g + 0.9505 * b
    f = lambda q: q ** (1 / 3) if q > 0.008856 else 7.787 * q + 16 / 116
    fx, fy, fz = f(X / 0.9505), f(Y), f(Z / 1.089)
    return (116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz))


LABS = [lab(c) for _, c in NAMED]
# neighbour pairs: eyes whose projections come close at some time (weighted by how close)
pairs = []
for i in range(len(placed)):
    for j in range(i + 1, len(placed)):
        dmin = min(math.hypot(placed[i][3][s].x - placed[j][3][s].x, placed[i][3][s].y - placed[j][3][s].y)
                   for s in range(0, 360, 6))
        if dmin < 0.6:
            pairs.append((i, j, 0.6 - dmin))
crng = random.Random(99)
best, best_score = None, -1
for trial in range(3000):
    perm = crng.sample(range(len(NAMED)), len(placed))
    score = min(math.dist(LABS[perm[i]], LABS[perm[j]]) + 200 * (0.6 - w) for i, j, w in pairs)
    if score > best_score:
        best, best_score = perm, score
print("colour assignment score %.1f" % best_score)


def iris_stops(c):
    c = s2l(c)
    return [(0.00, tuple(0.03 * x for x in c)), (0.10, tuple(0.35 * x for x in c)), (0.30, c),
            (0.55, tuple(0.80 * x for x in c)), (0.80, tuple(0.35 * x for x in c)), (0.92, tuple(0.08 * x for x in c)),
            (1.00, (0.010, 0.008, 0.008))]


# ------------------------------------------------------------------ eyes
RP_ = 0.08                       # prototype eyeball radius (clones are scaled to their own size)
proto_mat, _, _ = eye_material("ProtoEye", RP_, ri=0.56, rp=0.22, fibres=True, M=6, veins=False, glow=1.0,
                               sclera=(0.84, 0.81, 0.76))
proto = make_eye("EyeProto", RP_, proto_mat, lid_m, open_up=38, open_lo=37, span_up=56, span_lo=56,
                 lid_gap=0.07, lid_thick=0.075, segs=48, margin_mat=lash_m)
proto['root'].location = (50, 0, 0)
for ob in [proto['root']] + list(proto['root'].children_recursive):
    ob.hide_render = True

EYES = []
PUPILS = []
brng = random.Random(17)
for n, (kind, r_e, orbit, P) in enumerate(placed):
    name_c, col = NAMED[best[n]]
    m_, pn, _ = eye_material("Iris_%s" % name_c, RP_, ri=0.56, rp=0.22, fibres=True, M=6, veins=False, glow=1.6,
                             sclera=(0.84, 0.81, 0.76), iris_stops=iris_stops(col))
    PUPILS.append((pn, brng.uniform(0, TAU)))
    E = clone_eye(proto, "Eye%02d_%s" % (n, name_c.replace(' ', '_')))
    for ch in E['ball'].children:
        ch.material_slots[0].link = 'OBJECT'
        ch.material_slots[0].material = m_
    E['root'].parent = root
    s = r_e / RP_
    E['root'].scale = (s, s, s)
    E.update(orbit=orbit, kind=kind, r_e=r_e, colour=name_c,
             blink=brng.randint(2, 29) if brng.random() < 0.5 else None,
             wob=(brng.uniform(6, 14), brng.uniform(6, 14), brng.uniform(-12, 12), brng.uniform(0, TAU),
                  brng.uniform(0, TAU), brng.choice([1, 2])))
    EYES.append(E)
    print("eye %02d %-6s r=%.3f (%4.1f px) %-11s" % (n, kind, r_e, r_e * UNIT_PX, name_c))

# ---------------------------------------------------------------- core of light (unchanged)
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
cor.visible_shadow = False
cor.visible_diffuse = False
cor.visible_glossy = False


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
    d = Vector((math.cos(ang), math.sin(ang), 0)); nrm = Vector((-d.y, d.x, 0))
    vs = [bbm.verts.new(p) for p in (d * 0.06 + nrm * w / 2, d * L, d * 0.06 - nrm * w / 2)]
    bbm.faces.new(vs)
burst_root = empty("BurstRoot"); burst_root.parent = root
burst = mesh_object("Burst", bbm, burst_m, smooth=False); burst.parent = burst_root
burst.visible_shadow = False; burst.visible_diffuse = False; burst.visible_glossy = False
halo_m, halo_em = glow_material("Halo", 0.9, 0.0, 1.12, (1.0, 0.72, 0.40), 2.2)
hbm = bmesh.new(); bmesh.ops.create_circle(hbm, cap_ends=True, segments=96, radius=1.12)
for v in hbm.verts:
    v.co.z = -1.8                         # behind the rear eyes
halo = mesh_object("Halo", hbm, halo_m, smooth=False); halo.parent = root
halo.visible_shadow = False; halo.visible_diffuse = False; halo.visible_glossy = False

CL = [0.5, 1.0, 0.75, 0.35, 0.08]
cam_dir = Vector((0, -1, 0))
for fr in FR:
    t = fr / NF
    for tum, ph, dr in TUMBLE:
        tum.rotation_euler = (math.radians(ph + dr * 180.0 * t), 0, 0)
    pulse = 1.0 + 0.10 * math.sin(TAU * t) + 0.04 * math.sin(3 * TAU * t)
    core_m.node_tree.nodes['Emission'].inputs['Strength'].default_value = 30.0 * pulse
    em.inputs['Strength'].default_value = 7.0 * pulse
    burst_root.rotation_euler = (0, 0, math.radians(-45.0 * t))
    burst_em.inputs['Strength'].default_value = 6.0 * pulse
    for pn, ph in PUPILS:
        pn.outputs[0].default_value = 0.22 + 0.035 * math.sin(TAU * t + ph)
    for E in EYES:
        E['root'].location = E['orbit'].pos(t)
        ax_, ay_, rz, p1, p2, mm = E['wob']
        E['root'].rotation_euler = (math.radians(ax_ * math.sin(TAU * t + p1)),
                                    math.radians(ay_ * math.sin(TAU * mm * t + p2)),
                                    math.radians(rz + 6.0 * math.sin(TAU * t + p2)))
        c = 0.0
        if E['blink'] is not None and 0 <= fr - E['blink'] < len(CL):
            c = CL[fr - E['blink']]
        E['close'](c)
    bpy.context.view_layer.update()
    for E in EYES:
        aim_ball(E, cam_dir, 40.0)
    render_to(os.path.join(OUT, "f_%04d.exr" % fr))
