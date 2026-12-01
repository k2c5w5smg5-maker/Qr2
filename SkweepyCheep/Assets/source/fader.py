"""fader_cap.png: gold fader cap seen from the front, 72x40. blender -b --factory-startup -P fader.py -- <outdir>"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh, math
from mathutils import Vector
from common import *

a = args()
OUT = a[0]
SAMPLES = int(a[1]) if len(a) > 1 else 256
os.makedirs(OUT, exist_ok=True)
reset()
setup_render(72, 40, samples=SAMPLES)
studio_world(1.0)
standard_lights(1.0, key=1.0, rim=1.0, fill=0.9)
TILT = math.radians(14)
add_camera((0, -20 * math.cos(TILT), 20 * math.sin(TILT) - 0.03), (0, 0, -0.03), ortho_scale=1.0 * 72 / 66)   # centre line on row 20

gold_m = gold("Gold", GOLD, rough=0.13)
dark = principled("Groove", (0.05, 0.03, 0.015), metallic=0.0, rough=0.4)
enamel = principled("WhiteEnamel", (0.92, 0.90, 0.85), rough=0.2, Coat_Weight=1.0, Coat_Roughness=0.05)
enamel.node_tree.nodes["Principled BSDF"].inputs['Emission Color'].default_value = (1.0, 0.97, 0.90, 1)
enamel.node_tree.nodes["Principled BSDF"].inputs['Emission Strength'].default_value = 0.25

# cap body: rounded block, front face gently convex (barrel) so it catches a highlight band
W, Hh, Dp = 1.0, 0.45, 0.30
bm = bmesh.new()
bmesh.ops.create_cube(bm, size=1.0)
for v in bm.verts:
    v.co.x *= W; v.co.z *= Hh; v.co.y *= Dp
cap = mesh_object("Cap", bm, [gold_m, dark, enamel], smooth=False)
bv = cap.modifiers.new("Bevel", 'BEVEL'); bv.width = 0.07; bv.segments = 6; bv.limit_method = 'NONE'
sub = cap.modifiers.new("Sub", 'SUBSURF'); sub.levels = 2; sub.render_levels = 2
for p in cap.data.polygons:
    p.use_smooth = True
# grip grooves + centre line as boolean cutters
cut = bmesh.new()
def bar(z, h, mat_index, depth=0.035):
    r = bmesh.ops.create_cube(cut, size=1.0)
    for v in r['verts']:
        v.co.x *= W * 0.86; v.co.z = v.co.z * h + z; v.co.y = v.co.y * 0.2 - Dp / 2 - 0.1 + depth
    return r
bar(0.0, 0.045, 2, 0.03)
for z in (0.135, -0.135):
    bar(z, 0.026, 1, 0.018)
cutter = mesh_object("Cutter", cut, None, smooth=False)
# material per cutter: centre line enamel, grooves dark
cutter.data.materials.append(dark)
cutter.data.materials.append(enamel)
for p in cutter.data.polygons:
    p.material_index = 1 if abs(p.center.z) < 0.03 else 0
cutter.hide_render = True
bo = cap.modifiers.new("Cut", 'BOOLEAN'); bo.operation = 'DIFFERENCE'; bo.solver = 'EXACT'; bo.object = cutter
bo.material_mode = 'TRANSFER'
# fill the centre groove with white enamel
fill = bmesh.new()
r = bmesh.ops.create_cube(fill, size=1.0)
for v in r['verts']:
    v.co.x *= W * 0.859; v.co.z *= 0.0449; v.co.y = v.co.y * 0.1 - Dp / 2 + 0.058
f = mesh_object("Fill", fill, enamel, smooth=False)
render_to(os.path.join(OUT, "f_0000.exr"))
