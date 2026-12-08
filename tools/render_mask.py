"""
Renderiza en Blender la mascara 3D (modelo de pixelAlp, CC BY 4.0) girando, con fondo transparente.
Genera tools/mask/frames/0000.png ... que luego usa make_intro.py.

Uso (lo llama make_intro.py automaticamente si faltan los cuadros):
  blender -b -P tools/render_mask.py -- --frames 240 --size 640 [--test]
"""
import math
import os
import sys

import bpy
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
def arg(name, default):
    return type(default)(argv[argv.index(name) + 1]) if name in argv else default

FRAMES = arg("--frames", 240)
SIZE = arg("--size", 640)
TURNS = arg("--turns", 2.0)
FACE_OFFSET = math.radians(arg("--face", 270.0))    # giro para que el cuadro 0 mire a la camara
TEST = "--test" in argv

HERE = os.path.dirname(os.path.abspath(__file__))
MODEL = os.path.join(HERE, "mask", "model", "scene.gltf")
OUT = os.path.join(HERE, "mask", "test" if TEST else "frames")
os.makedirs(OUT, exist_ok=True)

# --- Escena limpia ---------------------------------------------------------
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
bpy.ops.import_scene.gltf(filepath=MODEL)
meshes = [o for o in scene.objects if o.type == "MESH"]

# Normaliza: centra en el origen y escala a 2 unidades de alto
pivot = bpy.data.objects.new("pivot", None)
scene.collection.objects.link(pivot)
roots = [o for o in scene.objects if o.parent is None and o is not pivot]
for o in roots:
    o.parent = pivot
bpy.context.view_layer.update()
pts = [o.matrix_world @ Vector(c) for o in meshes for c in o.bound_box]
mn = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
mx = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
center = (mn + mx) / 2
height = mx.z - mn.z
holder = bpy.data.objects.new("holder", None)            # el que gira
scene.collection.objects.link(holder)
pivot.parent = holder
pivot.location = -center
pivot.scale = (1, 1, 1)
holder.scale = (2.0 / height,) * 3

# --- Camara y luces --------------------------------------------------------
cam_data = bpy.data.cameras.new("cam")
cam_data.lens = 85
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
cam.location = (0, -6.2, 0.0)
cam.rotation_euler = (math.radians(90), 0, 0)
scene.camera = cam

def light(name, kind, energy, loc, size=1.0, color=(1, 1, 1)):
    d = bpy.data.lights.new(name, kind)
    d.energy = energy
    d.color = color
    if kind == "AREA":
        d.size = size
    o = bpy.data.objects.new(name, d)
    o.location = loc
    scene.collection.objects.link(o)
    direction = Vector((0, 0, 0)) - Vector(loc)
    o.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()

light("key", "AREA", 650, (-4, -5, 3), size=4)
light("fill", "AREA", 250, (5, -4, -1), size=5, color=(0.85, 0.95, 1.0))
light("rim", "AREA", 700, (0, 5, 3), size=3, color=(0.6, 1.0, 0.7))   # contraluz verdoso (Matrix)

world = bpy.data.worlds.new("w")
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[1].default_value = 0.15
scene.world = world

# --- Render ----------------------------------------------------------------
scene.render.engine = "BLENDER_EEVEE"
scene.eevee.taa_render_samples = 32
scene.render.film_transparent = True
scene.render.resolution_x = SIZE
scene.render.resolution_y = SIZE
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.view_settings.view_transform = "Standard"

angles = [0, 90, 180, 270] if TEST else [360.0 * TURNS * i / FRAMES for i in range(FRAMES)]
for i, a in enumerate(angles):
    holder.rotation_euler = (0, 0, FACE_OFFSET + math.radians(a))
    scene.render.filepath = os.path.join(OUT, f"{int(a) if TEST else i:04d}.png")
    bpy.ops.render.render(write_still=True)
    print(f"mascara {i + 1}/{len(angles)}", flush=True)
