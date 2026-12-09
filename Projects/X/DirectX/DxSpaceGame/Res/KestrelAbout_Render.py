# Blender (4.5) background script: import a text .x file made by DxSpaceGame_Ships.py and render it
# with a transparent background, or save it as a .blend file (out ends with .blend; camera, lights
# and render settings included, materials named by the optional comma separated list).
# blender -b -P KestrelAbout_Render.py -- <in.x> <out.png|out.blend> <size> <azimuth deg> <elevation deg> [names]
import bpy, sys, math, re
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
src, out = argv[0], argv[1]
size = int(argv[2]) if len(argv) > 2 else 768
azim = float(argv[3]) if len(argv) > 3 else 215.0
elev = float(argv[4]) if len(argv) > 4 else 50.0
names = argv[5].split(",") if len(argv) > 5 else []
obname = src.replace("\\", "/").split("/")[-1].rsplit(".", 1)[0]

text = open(src).read()
text = re.sub(r"//[^\n]*", "", text)
tok = re.findall(r"[A-Za-z_][A-Za-z_0-9]*|-?\d+\.?\d*(?:[eE][-+]?\d+)?|[{}]", text)


class P:
    def __init__(self, t):
        self.t, self.i = t, 0

    def find(self, word):
        self.i = self.t.index(word, self.i) + 1

    def num(self):
        v = self.t[self.i]; self.i += 1
        return float(v)

    def skip_brace(self):
        while self.t[self.i] != "{":
            self.i += 1
        self.i += 1


p = P(tok)
p.find("Mesh"); p.skip_brace()
nv = int(p.num())
verts = [(p.num(), p.num(), p.num()) for _ in range(nv)]
nf = int(p.num())
faces = []
for _ in range(nf):
    n = int(p.num())
    faces.append([int(p.num()) for _ in range(n)])
p.find("MeshMaterialList"); p.skip_brace()
nm = int(p.num()); nfi = int(p.num())
fmat = [int(p.num()) for _ in range(nfi)]
mats = []
for _ in range(nm):
    p.find("Material"); p.skip_brace()
    d = [p.num() for _ in range(4)]
    power = p.num()
    spec = [p.num() for _ in range(3)]
    emis = [p.num() for _ in range(3)]
    mats.append((d, power, spec, emis))

# Scene
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene

# DirectX left handed (x right, y up, z forward) -> Blender (x right, y forward, z up)
bv = [(x, z, y) for (x, y, z) in verts]
bf = [list(reversed(f)) for f in faces]
me = bpy.data.meshes.new(obname)
me.from_pydata(bv, [], bf)
me.update()
ob = bpy.data.objects.new(obname, me)
sc.collection.objects.link(ob)
for k, (d, power, spec, emis) in enumerate(mats):
    m = bpy.data.materials.new(names[k] if k < len(names) else "M")
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (d[0], d[1], d[2], 1)
    if power >= 2.0 and max(emis) > 0:
        b.inputs["Emission Color"].default_value = (emis[0], emis[1], emis[2], 1)
        b.inputs["Emission Strength"].default_value = 3.0 if power >= 10 else 1.5
    b.inputs["Roughness"].default_value = 0.25 if power < 1.0 else 0.45
    b.inputs["Metallic"].default_value = 0.15
    me.materials.append(m)
for poly, mi in zip(me.polygons, fmat):
    poly.material_index = mi
    poly.use_smooth = False

# Fit the camera around the bounding sphere
pts = [Vector(v) for v in bv]
lo = Vector((min(v.x for v in pts), min(v.y for v in pts), min(v.z for v in pts)))
hi = Vector((max(v.x for v in pts), max(v.y for v in pts), max(v.z for v in pts)))
c = (lo + hi) / 2
r = max((v - c).length for v in pts)
cam_d = Vector((math.cos(math.radians(elev)) * math.sin(math.radians(azim)),
                math.cos(math.radians(elev)) * math.cos(math.radians(azim)),
                math.sin(math.radians(elev))))
cd = bpy.data.cameras.new("Cam")
cd.lens = 85
cam = bpy.data.objects.new("Cam", cd)
sc.collection.objects.link(cam)
dist = r / math.tan(math.atan(18.0 / cd.lens)) * 1.02
cam.location = c + cam_d * dist
cam.rotation_euler = (c - cam.location).to_track_quat("-Z", "Y").to_euler()
sc.camera = cam


def light(kind, energy, rot, size=1.0):
    ld = bpy.data.lights.new(kind, kind)
    ld.energy = energy
    if kind == "SUN":
        ld.angle = math.radians(size)
    lo_ = bpy.data.objects.new(kind, ld)
    lo_.rotation_euler = [math.radians(a) for a in rot]
    sc.collection.objects.link(lo_)


light("SUN", 2.6, (35, 0, 150), 3)        # key from above, front left
light("SUN", 1.2, (70, 0, -60), 10)       # fill
light("SUN", 2.0, (-120, 0, 20), 5)       # rim from below behind
w = bpy.data.worlds.new("W")
w.use_nodes = True
w.node_tree.nodes["Background"].inputs[0].default_value = (0.25, 0.27, 0.32, 1)
w.node_tree.nodes["Background"].inputs[1].default_value = 0.6
sc.world = w

sc.render.engine = "CYCLES"
sc.cycles.device = "CPU"
sc.cycles.samples = 256
sc.cycles.use_denoising = True
sc.render.film_transparent = True
sc.render.resolution_x = size
sc.render.resolution_y = size
sc.render.image_settings.file_format = "PNG"
sc.render.image_settings.color_mode = "RGBA"
sc.view_settings.view_transform = "Standard"
sc.view_settings.look = "None"
if out.lower().endswith(".blend"):
    sc.render.filepath = "//" + obname + ".png"
    bpy.ops.wm.save_as_mainfile(filepath=out)
    print("saved", out, nv, nf, nm)
else:
    sc.render.filepath = out
    bpy.ops.render.render(write_still=True)
    print("rendered", out, nv, nf, nm)
