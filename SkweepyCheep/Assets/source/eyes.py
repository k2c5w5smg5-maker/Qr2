"""Realistic eye building blocks (eyeball shader, cornea, rotating eyelid shells).

Eye convention: an eye looks along its local +Z axis, local +Y is 'up'.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix, Quaternion
from common import *


class NB:
    """Tiny node-graph builder for shader math."""
    def __init__(self, nt):
        self.nt = nt
        self.x = -2000

    def n(self, kind, **props):
        nd = self.nt.nodes.new(kind)
        nd.location = (self.x, 0)
        self.x += 40
        for k, v in props.items():
            setattr(nd, k, v)
        return nd

    def _in(self, sock, v):
        if hasattr(v, 'is_output') or hasattr(v, 'links'):
            self.nt.links.new(v, sock)
        else:
            sock.default_value = v

    def math(self, op, a, b=0.0, clamp=False):
        nd = self.n('ShaderNodeMath', operation=op, use_clamp=clamp)
        self._in(nd.inputs[0], a)
        self._in(nd.inputs[1], b)
        return nd.outputs[0]

    def vmath(self, op, a, b=None, scale=None):
        nd = self.n('ShaderNodeVectorMath', operation=op)
        self._in(nd.inputs[0], a)
        if b is not None:
            self._in(nd.inputs[1], b)
        if scale is not None:
            self._in(nd.inputs['Scale'], scale)
        out = nd.outputs['Value'] if op in ('LENGTH', 'DOT_PRODUCT', 'DISTANCE') else nd.outputs['Vector']
        return out

    def maprange(self, v, a, b, c=0.0, d=1.0, smooth=True, clamp=True):
        nd = self.n('ShaderNodeMapRange', interpolation_type='SMOOTHSTEP' if smooth else 'LINEAR', clamp=clamp)
        self._in(nd.inputs['Value'], v)
        self._in(nd.inputs['From Min'], a)
        self._in(nd.inputs['From Max'], b)
        self._in(nd.inputs['To Min'], c)
        self._in(nd.inputs['To Max'], d)
        return nd.outputs['Result']

    def sep(self, v):
        nd = self.n('ShaderNodeSeparateXYZ')
        self._in(nd.inputs[0], v)
        return nd.outputs

    def comb(self, x, y, z):
        nd = self.n('ShaderNodeCombineXYZ')
        self._in(nd.inputs[0], x)
        self._in(nd.inputs[1], y)
        self._in(nd.inputs[2], z)
        return nd.outputs[0]

    def mix(self, f, a, b, blend='MIX'):
        nd = self.n('ShaderNodeMix', data_type='RGBA', blend_type=blend, clamp_result=False)
        self._in(nd.inputs['Factor'], f)
        self._in(nd.inputs[6], a if not isinstance(a, tuple) else (*a, 1) if len(a) == 3 else a)
        self._in(nd.inputs[7], b if not isinstance(b, tuple) else (*b, 1) if len(b) == 3 else b)
        return nd.outputs[2]

    def ramp(self, v, stops):
        nd = self.n('ShaderNodeValToRGB')
        cr = nd.color_ramp
        cr.interpolation = 'B_SPLINE' if len(stops) > 2 else 'LINEAR'
        cr.elements[0].position = stops[0][0]; cr.elements[0].color = (*stops[0][1], 1)
        cr.elements[1].position = stops[-1][0]; cr.elements[1].color = (*stops[-1][1], 1)
        for p, c in stops[1:-1]:
            e = cr.elements.new(p); e.color = (*c, 1)
        self._in(nd.inputs[0], v)
        return nd.outputs[0]

    def value(self, v=0.0):
        nd = self.n('ShaderNodeValue')
        nd.outputs[0].default_value = v
        return nd


IRIS_STOPS = [(0.00, (0.06, 0.03, 0.012)), (0.06, (0.42, 0.24, 0.07)), (0.20, (0.95, 0.70, 0.30)),
              (0.34, (0.82, 0.55, 0.20)), (0.62, (0.48, 0.28, 0.085)), (0.86, (0.26, 0.14, 0.04)),
              (1.00, (0.05, 0.03, 0.012))]


SMALL_IRIS = [(0.00, (0.05, 0.02, 0.005)), (0.10, (0.55, 0.28, 0.05)), (0.35, (0.80, 0.48, 0.10)),
              (0.70, (0.45, 0.22, 0.04)), (0.88, (0.16, 0.07, 0.015)), (1.00, (0.03, 0.015, 0.005))]


def eye_material(name, R, ri=0.42, rp=0.17, fibres=True, M=6, sclera=(0.80, 0.77, 0.72), veins=True,
                 coat=1.0, iris_stops=IRIS_STOPS, glow=0.0):
    """Material for the eyeball sphere and/or the iris disc. Object-space coordinates scaled by 1/R,
    r = distance from the optical axis. Returns (material, pupil_value_node, iris_rot_value_node)."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    P = nt.nodes["Principled BSDF"]
    b = NB(nt)
    tc = b.n('ShaderNodeTexCoord')
    u = b.vmath('SCALE', tc.outputs['Object'], scale=1.0 / R)
    x, y, z = b.sep(u)
    r = b.vmath('LENGTH', b.comb(x, y, 0.0))
    back = b.math('LESS_THAN', z, 0.0)
    r = b.math('ADD', r, b.math('MULTIPLY', back, 3.0))
    pupil = b.value(rp)
    rot = b.value(0.0)
    s = b.math('DIVIDE', b.math('SUBTRACT', r, pupil.outputs[0]), b.math('SUBTRACT', ri, pupil.outputs[0]))
    s = b.math('MAXIMUM', b.math('MINIMUM', s, 1.0), 0.0)
    if fibres:
        th = b.math('ADD', b.math('ARCTAN2', y, x), rot.outputs[0])
        mth = b.math('MULTIPLY', th, float(M))
        A1, A2 = 1.1, 3.0
        v1 = b.comb(b.math('MULTIPLY', b.math('COSINE', mth), A1), b.math('MULTIPLY', b.math('SINE', mth), A1),
                    b.math('MULTIPLY', s, 1.6))
        n1 = b.n('ShaderNodeTexNoise')
        n1.inputs['Scale'].default_value = 2.2; n1.inputs['Detail'].default_value = 4.0
        n1.inputs['Roughness'].default_value = 0.55
        b._in(n1.inputs['Vector'], v1)
        v2 = b.comb(b.math('MULTIPLY', b.math('COSINE', mth), A2), b.math('MULTIPLY', b.math('SINE', mth), A2),
                    b.math('MULTIPLY', s, 0.7))
        n2 = b.n('ShaderNodeTexNoise')
        n2.inputs['Scale'].default_value = 4.0; n2.inputs['Detail'].default_value = 3.0
        n2.inputs['Roughness'].default_value = 0.5
        b._in(n2.inputs['Vector'], v2)
        f1 = b.math('SUBTRACT', n1.outputs['Fac'], 0.5)
        f2 = b.math('SUBTRACT', n2.outputs['Fac'], 0.5)
        sv = b.math('ADD', s, b.math('MULTIPLY', f1, 0.35))
        col = b.ramp(sv, iris_stops)
        bright = b.math('ADD', 1.0, b.math('ADD', b.math('MULTIPLY', f2, 2.2), b.math('MULTIPLY', f1, 1.0)))
        bright = b.math('MAXIMUM', bright, 0.25)
        col = b.mix(1.0, col, b.comb(bright, bright, bright), 'MULTIPLY')
        # crypts / darker ring near the collarette
        crypt = b.maprange(n2.outputs['Fac'], 0.30, 0.18, 0.0, 0.6)
        crypt = b.math('MULTIPLY', crypt, b.maprange(s, 0.15, 0.45, 0.0, 1.0))
        col = b.mix(crypt, col, (0.10, 0.05, 0.015))
        bumpv = b.math('ADD', b.math('MULTIPLY', f2, 1.0), b.math('MULTIPLY', f1, 0.5))
    else:
        col = b.ramp(s, iris_stops)
        bumpv = None
    iris_mask = b.maprange(r, ri + 0.018, ri - 0.018)          # 1 inside iris
    pupil_mask = b.maprange(r, b.math('ADD', pupil.outputs[0], 0.012), b.math('SUBTRACT', pupil.outputs[0], 0.012))
    scl = sclera
    if veins:
        vn = b.n('ShaderNodeTexNoise')
        vn.inputs['Scale'].default_value = 5.0; vn.inputs['Detail'].default_value = 6.0
        vn.inputs['Distortion'].default_value = 1.5
        b._in(vn.inputs['Vector'], u)
        vein = b.maprange(b.math('ABSOLUTE', b.math('SUBTRACT', vn.outputs['Fac'], 0.5)), 0.03, 0.0, 0.0, 1.0)
        vein = b.math('MULTIPLY', vein, b.maprange(r, 0.55, 0.95, 0.0, 0.55))
        scl_col = b.mix(vein, sclera, (0.62, 0.36, 0.30))
        edge = b.maprange(r, 0.5, 1.0, 0.0, 0.35)
        scl_col = b.mix(edge, scl_col, (0.60, 0.52, 0.45))
    else:
        scl_col = sclera
    base = b.mix(iris_mask, scl_col, col)
    base = b.mix(pupil_mask, base, (0.004, 0.003, 0.003))
    b._in(P.inputs['Base Color'], base)
    rough = b.mix(iris_mask, (0.35, 0.35, 0.35), (0.45, 0.45, 0.45))
    b._in(P.inputs['Roughness'], b.sep(rough)[0])
    P.inputs['Subsurface Weight'].default_value = 0.0
    P.inputs['Coat Weight'].default_value = coat
    P.inputs['Coat Roughness'].default_value = 0.015
    P.inputs['Coat IOR'].default_value = 1.38
    if glow > 0:
        # faint inner light in the iris (for the celestial beings)
        b._in(P.inputs['Emission Color'], col)
        b._in(P.inputs['Emission Strength'], b.math('MULTIPLY', b.math('MULTIPLY', iris_mask, b.math('SUBTRACT', 1.0, pupil_mask)), glow))
    if bumpv is not None:
        bump = b.n('ShaderNodeBump')
        bump.inputs['Strength'].default_value = 0.25
        bump.inputs['Distance'].default_value = 0.01 * R
        b._in(bump.inputs['Height'], b.math('MULTIPLY', bumpv, iris_mask))
        b._in(P.inputs['Normal'], bump.outputs['Normal'])
    return m, pupil, rot


def lid_shell(name, Ri, Ro, psi_far, psi_margin, chi_max=89.0, n_psi=24, n_chi=48, n_cap=8, mat=None, margin_mat=None):
    """Upper eyelid: a thick spherical shell between psi_far (< psi_margin, negative = up) and the margin,
    rounded at the margin. Rotating it about local +X by +a moves the margin down by a."""
    bm = bmesh.new()
    loop = []                     # (psi, rho, is_margin) closed cross-section
    for i in range(n_psi + 1):
        loop.append((psi_far + (psi_margin - psi_far) * i / n_psi, Ro))
    first_cap = len(loop) - 1
    mid = 0.5 * (Ri + Ro); hr = 0.5 * (Ro - Ri)
    eps = hr / mid
    for i in range(1, n_cap):
        t = math.pi * i / n_cap
        loop.append((psi_margin + eps * math.sin(t), mid + hr * math.cos(t)))
    last_cap = len(loop)
    for i in range(n_psi + 1):
        loop.append((psi_margin - (psi_margin - psi_far) * i / n_psi, Ri))
    for i in range(1, n_cap):
        t = math.pi * i / n_cap
        loop.append((psi_far - eps * math.sin(t), mid - hr * math.cos(t)))
    grid = []
    for psi, rho in loop:
        row = []
        for j in range(n_chi + 1):
            chi = math.radians(-chi_max + 2 * chi_max * j / n_chi)
            v = Vector((math.sin(chi), 0.0, math.cos(chi))) * rho
            v = Matrix.Rotation(psi, 3, 'X') @ v
            row.append(bm.verts.new(v))
        grid.append(row)
    L = len(grid)
    for i in range(L):
        a, c = grid[i], grid[(i + 1) % L]
        for j in range(n_chi):
            f = bm.faces.new((a[j], a[j + 1], c[j + 1], c[j]))
            if margin_mat is not None and first_cap - 1 <= i <= last_cap:
                f.material_index = 1
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mesh_object(name, bm, [mat, margin_mat or mat])


def make_eye(name, R, mat_eye, lid_mat, open_up=36.0, open_lo=30.0, lid_gap=0.10, lid_thick=0.08,
             span_up=62.0, span_lo=58.0, cornea=False, chi_max=89.0, lids=True, segs=64, margin_mat=None):
    """Builds an eye: root empty (looks along +Z) > ball empty (gaze) > eyeball meshes; lids on root.
    Returns dict(root, ball, upper, lower, close(c)). """
    root = empty(name)
    ball = empty(name + "_ball")
    ball.parent = root
    if cornea:
        # eyeball with the corneal opening + recessed iris disc + glass cornea
        ri = 0.42
        phi_i = math.asin(ri + 0.02)
        prof = []
        n = 40
        for i in range(n + 1):
            ph = phi_i + (math.pi - phi_i) * i / n
            prof.append((R * math.sin(ph), R * math.cos(ph)))
        prof[-1] = (0.0, -R)
        eb = lathe(name + "_sclera", prof, segments=segs, mat=mat_eye)
        eb.parent = ball
        zi = R * math.cos(phi_i)
        dprof = [(0.0, zi - 0.03 * R), (R * (ri + 0.025), zi - 0.005 * R), (R * (ri + 0.03), zi - 0.06 * R)]
        disc = lathe(name + "_iris", [(0.0, zi - 0.035 * R)] + [((ri + 0.025) * R * k / 12, zi - 0.035 * R + 0.03 * R * (k / 12) ** 2) for k in range(1, 13)]
                     + [(R * (ri + 0.03), zi - 0.06 * R)], segments=segs, mat=mat_eye)
        disc.parent = ball
        # cornea: spherical cap from the limbus bulging forward by ~0.09R
        rl = R * (ri + 0.035)
        zl = math.sqrt(R * R - rl * rl)
        h = 0.16 * R
        rc = (rl * rl + h * h) / (2 * h)
        cz = zl + h - rc
        cprof = []
        for i in range(17):
            rr = rl * i / 16
            cprof.append((rr, cz + math.sqrt(rc * rc - rr * rr)))
        cprof.append((rl * 1.02, zl - 0.02 * R))
        glass = principled(name + "_cornea", (1, 1, 1), rough=0.0, Transmission_Weight=1.0, IOR=1.376)
        # shadow rays pass straight through the cornea, so the iris is lit cleanly (no caustic noise)
        gnt = glass.node_tree
        gp = gnt.nodes["Principled BSDF"]; go = gnt.nodes["Material Output"]
        lp = gnt.nodes.new('ShaderNodeLightPath'); tr = gnt.nodes.new('ShaderNodeBsdfTransparent')
        mx = gnt.nodes.new('ShaderNodeMixShader')
        gnt.links.new(lp.outputs['Is Shadow Ray'], mx.inputs[0])
        gnt.links.new(gp.outputs[0], mx.inputs[1])
        gnt.links.new(tr.outputs[0], mx.inputs[2])
        gnt.links.new(mx.outputs[0], go.inputs['Surface'])
        co = lathe(name + "_cornea", cprof, segments=segs, mat=glass)
        co.parent = ball
    else:
        eb = uv_sphere(name + "_globe", R, segs, segs // 2, mat_eye)
        eb.parent = ball
    out = dict(root=root, ball=ball)
    if lids:
        Ri = R * (1.0 + lid_gap)
        up = lid_shell(name + "_lidU", Ri + 0.012 * R, Ri + 0.012 * R + lid_thick * R,
                       math.radians(-open_up - span_up), math.radians(-open_up), chi_max=chi_max, mat=lid_mat, margin_mat=margin_mat)
        lo = lid_shell(name + "_lidL", Ri, Ri + lid_thick * R,
                       math.radians(-open_lo - span_lo), math.radians(-open_lo), chi_max=chi_max, mat=lid_mat, margin_mat=margin_mat)
        lo.scale = (1, -1, 1)          # mirror to the bottom
        # apply the mirror so normals are right
        lo.data.transform(Matrix.Scale(-1, 4, Vector((0, 1, 0))))
        lo.data.flip_normals()
        lo.scale = (1, 1, 1)
        up.parent = root
        lo.parent = root
        out.update(upper=up, lower=lo)
        cu = math.radians(open_up + 10.0)      # upper lid travels past the centre line
        cl = math.radians(open_lo - 8.0)

        def close(c, up=up, lo=lo, cu=cu, cl=cl):
            up.rotation_euler = (cu * c, 0, 0)
            lo.rotation_euler = (-cl * c, 0, 0)
        out['close'] = close
        out['cu'] = cu
        out['cl'] = cl
    return out


def clone_eye(E, name):
    """Linked duplicate of an eye built by make_eye (meshes and materials are shared)."""
    root = empty(name)
    ball = empty(name + "_ball")
    ball.parent = root
    for ch in E['ball'].children:
        c = ch.copy(); link(c); c.parent = ball; c.hide_render = False
    out = dict(root=root, ball=ball)
    if 'upper' in E:
        up = E['upper'].copy(); link(up); up.parent = root; up.hide_render = False
        lo = E['lower'].copy(); link(lo); lo.parent = root; lo.hide_render = False
        cu, cl = E['cu'], E['cl']

        def close(c, up=up, lo=lo, cu=cu, cl=cl):
            up.rotation_euler = (cu * c, 0, 0)
            lo.rotation_euler = (-cl * c, 0, 0)
        out.update(upper=up, lower=lo, close=close, cu=cu, cl=cl)
    return out


def aim_ball(E, cam_dir_world, max_deg=38.0):
    """Rotate the eyeball (inside its fixed lids) toward a world direction, clamped to max_deg."""
    root = E['root']
    m = root.matrix_world.to_3x3().normalized().inverted()
    d = (m @ Vector(cam_dir_world)).normalized()
    z = Vector((0, 0, 1))
    ang = z.angle(d) if d.length > 0 else 0.0
    lim = math.radians(max_deg)
    if ang > lim:
        axis = z.cross(d)
        if axis.length < 1e-6:
            axis = Vector((1, 0, 0))
        q = Quaternion(axis.normalized(), lim)
    else:
        q = z.rotation_difference(d)
    E['ball'].rotation_mode = 'QUATERNION'
    E['ball'].rotation_quaternion = q
