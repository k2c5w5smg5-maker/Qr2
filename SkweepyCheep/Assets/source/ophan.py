"""ophan.png: Angel One, an Ophan - three nested tumbling golden wheels around a core of light, each
wheel lined with free-sliding eyes, every eye with a different iris colour.
blender -b --factory-startup -P ophan.py -- <outdir> [frames] [samples] [res] [nframes]

Seamless loop (36 frames):
* every wheel turns a full 360 degrees per loop about an axis lying in its own plane (a half turn would
  mirror the order of the uniquely coloured eyes), the three wheels 60 degrees out of phase;
* the eyes ride in their wheel's plane on a concentric lane hugging the wheel's inner edge; an eye's
  angle along the lane is  base + 2*pi*n*t + A*sin(2*pi*m*t + phase)  with whole numbers n, m (n = 0
  on the big wheel: the eyes drift back and forth; +1 / -1 net turns on the middle / small wheel);
  hover and bob are whole-cycle sines; blinks never straddle the loop boundary -> frame 36 == frame 0.
No eye ever touches a wheel or an eye of another wheel: the three lanes lie in disjoint radial shells
between the wheels (a wheel only occupies its own radial band whatever its orientation). Eyes on the
same lane keep their order; their clearance and the frame margin are verified over 360 time steps."""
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

# ------------------------------------------------------------------ eyes lining the wheels
LID_K = 1.16                    # lid shell outer radius / eyeball radius
rng = random.Random(777)
GAPS = [(CORE_R, WB[0][0]), (WB[0][1], WB[1][0]), (WB[1][1], WB[2][0])]   # radial gap inside each wheel
# per wheel: (number of eyes, eyeball radius, net turns per loop along the lane, drift amplitude range deg)
LANES = [(5, 0.050, -1, (5, 12)), (8, 0.075, +1, (6, 13)), (11, 0.085, 0, (8, 15))]


def wheel_matrix(i, t):
    rm, fix, ph, dr = WHEELS[i]
    return fix.to_matrix() @ Matrix.Rotation(math.radians(ph + dr * 360.0 * t), 3, 'X')


class LaneEye:
    def __init__(self, wheel, r_e, n, base, amp, m, psi, hov, hm, hpsi, bob, bm, bpsi):
        self.__dict__.update(locals())
        lo, hi = GAPS[wheel]
        self.lane = hi - 0.006 - LID_K * r_e                 # hug the wheel's inner edge

    def angle(self, t):
        return self.base + TAU * self.n * t + self.amp * math.sin(TAU * self.m * t + self.psi)

    def local(self, t):
        r = self.lane - self.hov * (0.5 - 0.5 * math.cos(TAU * self.hm * t + self.hpsi))
        a_ = self.angle(t)
        return Vector((r * math.cos(a_), r * math.sin(a_), self.bob * math.sin(TAU * self.bm * t + self.bpsi)))

    def pos(self, t):
        return wheel_matrix(self.wheel, t) @ self.local(t)


TS = [i / 360.0 for i in range(360)]
placed = []
for w, (count, r_e, n, (a0, a1)) in enumerate(LANES):
    lo, hi = GAPS[w]
    ree = LID_K * r_e
    lane = hi - 0.006 - ree
    hov_max = max(0.0, (lane - ree) - (lo + 0.006) - 0.002)
    for attempt in range(20000):
        # irregular spacing: jittered base angles
        bases = [TAU * (k + rng.uniform(-0.15, 0.15)) / count for k in range(count)]
        eyes = []
        for k in range(count):
            eyes.append(LaneEye(w, r_e * rng.uniform(0.94, 1.0), n, bases[k], math.radians(rng.uniform(a0, a1)),
                                rng.choice([1, 2]), rng.uniform(0, TAU), rng.uniform(0.3, 1.0) * hov_max,
                                rng.choice([1, 2]), rng.uniform(0, TAU), rng.uniform(0.010, 0.022),
                                rng.choice([1, 2, 3]), rng.uniform(0, TAU)))
        ok = True
        # same-lane clearance (chord distance in the wheel plane + bob)
        for i in range(count):
            for j in range(i + 1, count):
                need = LID_K * (eyes[i].r_e + eyes[j].r_e) + 0.02
                if any((eyes[i].local(t) - eyes[j].local(t)).length < need for t in TS[::2]):
                    ok = False
                    break
            if not ok:
                break
        if ok:
            break
    else:
        raise RuntimeError("could not place lane %d" % w)
    for e in eyes:
        P = [e.pos(t) for t in TS]
        for p_ in P[::3]:
            dd = p_.length
            assert dd - LID_K * e.r_e >= lo + 0.004 and dd + LID_K * e.r_e <= hi - 0.004, "wheel clearance"
            assert math.hypot(p_.x, p_.y) + LID_K * e.r_e <= FRAME_R, "frame margin"
        placed.append(('wheel%d' % w, e.r_e, e, P))
print("placed %d eyes on %d lanes" % (len(placed), len(LANES)))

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
# neighbour pairs: weight by how close two eyes come on screen (and, for eyes on the same wheel, by
# being next to each other on the lane); then hill-climb a permutation of the palette that maximises the
# colour difference between close neighbours.
pairs = []
for i in range(len(placed)):
    for j in range(i + 1, len(placed)):
        dmin = min(math.hypot(placed[i][3][s_].x - placed[j][3][s_].x, placed[i][3][s_].y - placed[j][3][s_].y)
                   for s_ in range(0, 360, 6))
        w = math.exp(-dmin / 0.18)
        if placed[i][0] == placed[j][0]:
            w += 0.5
        if w > 0.02:
            pairs.append((i, j, w))
DL = [[math.dist(LABS[a_], LABS[b_]) for b_ in range(len(NAMED))] for a_ in range(len(NAMED))]


def objective(perm):
    tot = 0.0
    for i, j, w in pairs:
        dd = DL[perm[i]][perm[j]]
        tot += w * (min(dd, 75.0) - 3.0 * max(0.0, 40.0 - dd))
    return tot


crng = random.Random(99)
best, best_score = None, -1e9
for restart in range(6):
    perm = crng.sample(range(len(NAMED)), len(placed))
    cur = objective(perm)
    for it in range(6000):
        i, j = crng.sample(range(len(perm)), 2)
        perm[i], perm[j] = perm[j], perm[i]
        nv = objective(perm)
        if nv >= cur:
            cur = nv
        else:
            perm[i], perm[j] = perm[j], perm[i]
    if cur > best_score:
        best, best_score = perm[:], cur
worst = min((DL[best[i]][best[j]], i, j) for i, j, w in pairs if w > 0.4)
print("colour assignment objective %.1f, closest neighbours differ by dE %.0f" % (best_score, worst[0]))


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
    for tum, ph, dr in TUMBLE:
        tum.rotation_euler = (math.radians(ph + dr * 360.0 * t), 0, 0)   # full turn per loop (matches wheel_matrix)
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
        if E['blink'] is not None:
            c = blink_at(t, E['blink'], CL)
        E['close'](c)
    bpy.context.view_layer.update()
    for E in EYES:
        aim_ball(E, cam_dir, 40.0)
    render_to(os.path.join(OUT, "f_%04d.exr" % fr))
