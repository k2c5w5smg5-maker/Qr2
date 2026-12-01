"""Shared Blender helpers for the Skweepy Cheep celestial art set.

Imported by the per-asset render scripts (run with
`blender -b --factory-startup -P <script>.py -- <outdir>`).
Everything renders with Cycles on the CPU, without denoising, to linear
multilayer OpenEXR (Combined + Emit passes); tone mapping, bloom and sprite
sheet assembly happen afterwards in post.py (numpy).
"""
import bpy, bmesh, math, os, sys
from mathutils import Vector, Matrix, Euler, Quaternion

GOLD = (1.0, 0.70, 0.30)          # polished yellow gold (linear F0)
WHITE_GOLD = (1.0, 0.86, 0.62)    # pale warm white gold
DARK_GOLD = (0.55, 0.33, 0.10)    # oxidised gold for engravings
IVORY = (0.80, 0.74, 0.62)


def args():
    """Arguments after the '--' separator."""
    a = sys.argv
    return a[a.index('--') + 1:] if '--' in a else []


def reset():
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    for coll in (bpy.data.meshes, bpy.data.materials, bpy.data.lights,
                 bpy.data.cameras, bpy.data.curves, bpy.data.worlds):
        for d in list(coll):
            coll.remove(d)


def setup_render(w, h, samples=96, transparent=True, filter_size=1.2, seed=0):
    s = bpy.context.scene
    s.render.engine = 'CYCLES'
    s.cycles.device = 'CPU'
    s.cycles.samples = samples
    s.cycles.use_adaptive_sampling = False
    s.cycles.use_denoising = False           # no OpenImageDenoise in this build
    s.cycles.seed = seed
    s.cycles.use_animated_seed = False        # same noise pattern every frame
    s.cycles.sample_clamp_direct = 0.0
    s.cycles.sample_clamp_indirect = 6.0
    s.cycles.max_bounces = 10
    s.cycles.diffuse_bounces = 3
    s.cycles.glossy_bounces = 6
    s.cycles.transmission_bounces = 10
    s.cycles.transparent_max_bounces = 10
    s.cycles.caustics_reflective = True
    s.cycles.caustics_refractive = True
    s.cycles.blur_glossy = 0.5
    s.render.film_transparent = transparent
    s.cycles.film_transparent_glass = False
    s.render.resolution_x = w
    s.render.resolution_y = h
    s.render.resolution_percentage = 100
    s.render.filter_size = filter_size
    s.render.use_persistent_data = True
    s.view_settings.view_transform = 'Standard'
    s.view_settings.look = 'None'
    s.view_settings.exposure = 0.0
    im = s.render.image_settings
    im.file_format = 'OPEN_EXR_MULTILAYER'
    im.color_depth = '16'
    im.exr_codec = 'ZIP'
    vl = s.view_layers[0]
    vl.use_pass_combined = True
    vl.use_pass_emit = True
    return s


def render_to(path):
    s = bpy.context.scene
    s.render.filepath = path
    bpy.ops.render.render(write_still=True)


# ----------------------------------------------------------------- world/lights
def _node(nt, kind, loc=(0, 0), **inputs):
    n = nt.nodes.new(kind)
    n.location = loc
    for k, v in inputs.items():
        n.inputs[k].default_value = v
    return n


def studio_world(strength=1.0, boxes=None, top=(0.55, 0.50, 0.44), horizon=(0.30, 0.22, 0.14),
                 bottom=(0.03, 0.02, 0.015)):
    """Gradient 'HDRI' with soft boxes, so polished gold has something to reflect.
    boxes: list of (direction, radius_deg, strength, color)."""
    if boxes is None:
        boxes = [((-0.6, -0.7, 0.75), 18, 9.0, (1.0, 0.93, 0.80)),   # key, upper left front
                 ((0.8, 0.5, 0.45), 14, 6.0, (1.0, 0.85, 0.65)),     # rim, back right
                 ((0.9, -0.5, -0.1), 25, 1.8, (1.0, 0.70, 0.40)),    # warm fill, right low
                 ((-0.2, 0.9, 0.9), 30, 2.0, (0.85, 0.88, 1.0)),     # top back soft
                 ((0.0, -1.0, 0.1), 40, 0.6, (1.0, 0.85, 0.7))]      # front bounce
    w = bpy.data.worlds.new("Studio")
    bpy.context.scene.world = w
    w.use_nodes = True
    nt = w.node_tree
    nt.nodes.clear()
    out = _node(nt, 'ShaderNodeOutputWorld', (900, 0))
    bg = _node(nt, 'ShaderNodeBackground', (700, 0))
    bg.inputs['Strength'].default_value = strength
    nt.links.new(bg.outputs[0], out.inputs[0])
    tc = _node(nt, 'ShaderNodeTexCoord', (-900, 0))
    nrm = nt.nodes.new('ShaderNodeVectorMath'); nrm.operation = 'NORMALIZE'; nrm.location = (-700, 0)
    nt.links.new(tc.outputs['Generated'], nrm.inputs[0])
    sep = _node(nt, 'ShaderNodeSeparateXYZ', (-500, 200))
    nt.links.new(nrm.outputs[0], sep.inputs[0])
    mr = _node(nt, 'ShaderNodeMapRange', (-300, 200))
    mr.inputs['From Min'].default_value = -1.0
    mr.inputs['From Max'].default_value = 1.0
    nt.links.new(sep.outputs['Z'], mr.inputs['Value'])
    ramp = nt.nodes.new('ShaderNodeValToRGB'); ramp.location = (-100, 200)
    cr = ramp.color_ramp
    cr.elements[0].position = 0.0; cr.elements[0].color = (*bottom, 1)
    cr.elements[1].position = 1.0; cr.elements[1].color = (*top, 1)
    e = cr.elements.new(0.5); e.color = (*horizon, 1)
    e = cr.elements.new(0.42); e.color = (bottom[0] * 2, bottom[1] * 2, bottom[2] * 2, 1)
    nt.links.new(mr.outputs[0], ramp.inputs[0])
    acc = ramp.outputs[0]
    y = -200
    for d, rad, st, col in boxes:
        dv = Vector(d).normalized()
        dot = nt.nodes.new('ShaderNodeVectorMath'); dot.operation = 'DOT_PRODUCT'; dot.location = (-500, y)
        dot.inputs[1].default_value = dv
        nt.links.new(nrm.outputs[0], dot.inputs[0])
        m = _node(nt, 'ShaderNodeMapRange', (-300, y))
        m.interpolation_type = 'SMOOTHSTEP'
        m.inputs['From Min'].default_value = math.cos(math.radians(rad))
        m.inputs['From Max'].default_value = math.cos(math.radians(rad * 0.45))
        nt.links.new(dot.outputs['Value'], m.inputs['Value'])
        mul = nt.nodes.new('ShaderNodeMix'); mul.data_type = 'RGBA'; mul.blend_type = 'ADD'; mul.location = (-100, y)
        mul.clamp_result = False
        mul.inputs['Factor'].default_value = 1.0
        nt.links.new(acc, mul.inputs[6])
        sc = nt.nodes.new('ShaderNodeVectorMath'); sc.operation = 'SCALE'; sc.location = (-300, y - 100)
        sc.inputs[0].default_value = col
        nt.links.new(m.outputs[0], sc.inputs['Scale'])
        # scale factor = st * mapped
        mm = nt.nodes.new('ShaderNodeMath'); mm.operation = 'MULTIPLY'; mm.location = (-400, y - 100)
        mm.inputs[1].default_value = st
        nt.links.new(m.outputs[0], mm.inputs[0])
        nt.links.new(mm.outputs[0], sc.inputs['Scale'])
        nt.links.new(sc.outputs[0], mul.inputs[7])
        acc = mul.outputs[2]
        y -= 250
    nt.links.new(acc, bg.inputs['Color'])
    return w


def look_rot(loc, target, up='Y'):
    d = Vector(target) - Vector(loc)
    return d.to_track_quat('-Z', up).to_euler()


def add_area(name, loc, target, size=1.0, energy=100.0, color=(1, 1, 1), shape='DISK', size_y=None,
             spread=180.0):
    ld = bpy.data.lights.new(name, 'AREA')
    ld.energy = energy
    ld.color = color
    ld.shape = shape
    ld.size = size
    if size_y is not None:
        ld.size_y = size_y
    ld.spread = math.radians(spread)
    ob = bpy.data.objects.new(name, ld)
    bpy.context.scene.collection.objects.link(ob)
    ob.location = loc
    ob.rotation_euler = look_rot(loc, target)
    return ob


def standard_lights(scale=1.0, key=1.0, rim=1.0, fill=1.0, center=(0, 0, 0)):
    """Soft key from upper left, rim from behind right, warm fill from the right/below.
    Camera convention: camera on -Y looking +Y, Z up."""
    c = Vector(center)
    k = add_area("Key", c + Vector((-3.0, -3.5, 3.5)) * scale, c, size=2.5 * scale,
                 energy=900 * key * scale * scale, color=(1.0, 0.95, 0.86))
    r = add_area("Rim", c + Vector((3.0, 3.5, 2.5)) * scale, c, size=1.5 * scale,
                 energy=700 * rim * scale * scale, color=(1.0, 0.88, 0.70))
    f = add_area("Fill", c + Vector((4.0, -2.5, -1.0)) * scale, c, size=3.0 * scale,
                 energy=250 * fill * scale * scale, color=(1.0, 0.72, 0.45))
    return k, r, f


def add_camera(loc, target, ortho_scale=None, lens=50.0, up='Y', clip=(0.01, 200)):
    cd = bpy.data.cameras.new("Cam")
    if ortho_scale:
        cd.type = 'ORTHO'
        cd.ortho_scale = ortho_scale
    else:
        cd.lens = lens
    cd.clip_start, cd.clip_end = clip
    cd.sensor_fit = 'AUTO'
    ob = bpy.data.objects.new("Cam", cd)
    bpy.context.scene.collection.objects.link(ob)
    ob.location = loc
    ob.rotation_euler = look_rot(loc, target, up)
    bpy.context.scene.camera = ob
    return ob


# ------------------------------------------------------------------- materials
def new_mat(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    return m, m.node_tree, m.node_tree.nodes["Principled BSDF"]


def principled(name, base=(0.8, 0.8, 0.8), metallic=0.0, rough=0.5, **kw):
    m, nt, p = new_mat(name)
    p.inputs['Base Color'].default_value = (*base, 1)
    p.inputs['Metallic'].default_value = metallic
    p.inputs['Roughness'].default_value = rough
    for k, v in kw.items():
        key = k.replace('_', ' ')
        val = v
        if isinstance(v, tuple) and len(v) == 3 and 'Radius' not in key:
            val = (*v, 1)
        p.inputs[key].default_value = val
    return m


def gold(name="Gold", color=GOLD, rough=0.16, aniso=0.0):
    m = principled(name, color, metallic=1.0, rough=rough)
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs['Specular Tint'].default_value = (1.0, 0.92, 0.75, 1)
    if aniso:
        p.inputs['Anisotropic'].default_value = aniso
    return m


def emission(name, color=(1.0, 0.85, 0.6), strength=10.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    o = nt.nodes.new('ShaderNodeOutputMaterial')
    e = nt.nodes.new('ShaderNodeEmission')
    e.inputs['Color'].default_value = (*color, 1)
    e.inputs['Strength'].default_value = strength
    nt.links.new(e.outputs[0], o.inputs[0])
    return m


def link(ob, coll=None):
    (coll or bpy.context.scene.collection).objects.link(ob)
    return ob


def mesh_object(name, bm, mat=None, smooth=True):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    link(ob)
    if mat is not None:
        if isinstance(mat, (list, tuple)):
            for mm in mat:
                me.materials.append(mm)
        else:
            me.materials.append(mat)
    if smooth:
        for p in me.polygons:
            p.use_smooth = True
    return ob


def lathe(name, profile, segments=128, mat=None, smooth=True, close=False, loop=False):
    """Revolve a (r, z) profile polyline around Z (loop=True: closed cross-section -> solid ring)."""
    bm = bmesh.new()
    rings = []
    for i in range(segments):
        a = 2 * math.pi * i / segments
        ca, sa = math.cos(a), math.sin(a)
        rings.append([bm.verts.new((r * ca, r * sa, z)) for r, z in profile])
    for i in range(segments):
        r0, r1 = rings[i], rings[(i + 1) % segments]
        for j in range(len(profile) - (0 if loop else 1)):
            k = (j + 1) % len(profile)
            bm.faces.new((r0[j], r1[j], r1[k], r0[k]))
    if close:
        for idx in (0, len(profile) - 1):
            if profile[idx][0] > 1e-6:
                vs = [rings[i][idx] for i in range(segments)]
                if idx == 0:
                    vs = vs[::-1]
                bm.faces.new(vs)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mesh_object(name, bm, mat, smooth)


def uv_sphere(name, radius=1.0, segs=64, rings=32, mat=None, loc=(0, 0, 0)):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=rings, radius=radius)
    ob = mesh_object(name, bm, mat)
    ob.location = loc
    return ob


def add_modifier_subsurf(ob, levels=2):
    m = ob.modifiers.new("Sub", 'SUBSURF')
    m.levels = levels
    m.render_levels = levels
    return m


def bevel(ob, width=0.01, segments=3, limit='ANGLE'):
    m = ob.modifiers.new("Bevel", 'BEVEL')
    m.width = width
    m.segments = segments
    m.limit_method = limit
    m.harden_normals = False
    return m


def apply_all(ob):
    bpy.context.view_layer.objects.active = ob
    for m in list(ob.modifiers):
        with bpy.context.temp_override(object=ob, active_object=ob):
            bpy.ops.object.modifier_apply(modifier=m.name)


def empty(name, loc=(0, 0, 0)):
    ob = bpy.data.objects.new(name, None)
    link(ob)
    ob.location = loc
    return ob


def bake_modifiers(ob):
    """Freeze an object's modifier stack into a new mesh (exact booleans are then evaluated only once,
    so they cannot flicker when the object is animated)."""
    dg = bpy.context.evaluated_depsgraph_get()
    eo = ob.evaluated_get(dg)
    me = bpy.data.meshes.new_from_object(eo)
    ob.modifiers.clear()
    ob.data = me
    return ob
