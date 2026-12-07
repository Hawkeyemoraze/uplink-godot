#!/usr/bin/env python3
# ReImagined (Godot shell): draws a low-poly server room backdrop (dark floor with a glowing
# grid, two rows of racks with status LEDs, a rotating beacon in the aisle) from boxes and writes
# it as glTF 2.0 with an embedded buffer: godot/project/models/server_room.gltf. Original geometry,
# no outside art. Modelled on tools/art/terminal_gltf.py; registered as "server_room" under both
# "scenes" (the desktop's 3D backdrop) and "models" in godot/project/assets/manifest.json
# (docs/reimagined/GODOT_SHELL.md, "2D and 3D"). Two animations: "idle" (beacon turns) and
# "pulse" (beacon breathes), for the model viewer's play_animation().
#
#   python3 tools/art/server_room_gltf.py [out.gltf]
import base64, json, math, struct, sys, os

def box(cx, cy, cz, sx, sy, sz):
    """Axis-aligned box centred on (cx, cy, cz) with size (sx, sy, sz)."""
    hx, hy, hz = sx / 2, sy / 2, sz / 2
    faces = [  # normal, four corners (counter-clockwise seen from outside)
        ((1, 0, 0), [(hx, -hy, -hz), (hx, hy, -hz), (hx, hy, hz), (hx, -hy, hz)]),
        ((-1, 0, 0), [(-hx, -hy, hz), (-hx, hy, hz), (-hx, hy, -hz), (-hx, -hy, -hz)]),
        ((0, 1, 0), [(-hx, hy, -hz), (-hx, hy, hz), (hx, hy, hz), (hx, hy, -hz)]),
        ((0, -1, 0), [(-hx, -hy, hz), (-hx, -hy, -hz), (hx, -hy, -hz), (hx, -hy, hz)]),
        ((0, 0, 1), [(-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz)]),
        ((0, 0, -1), [(hx, -hy, -hz), (-hx, -hy, -hz), (-hx, hy, -hz), (hx, hy, -hz)]),
    ]
    pos, nrm, idx = [], [], []
    for n, corners in faces:
        base = len(pos)
        for k in corners:
            pos.append((round(cx + k[0], 6), round(cy + k[1], 6), round(cz + k[2], 6)))
            nrm.append(n)
        idx += [base, base + 1, base + 2, base, base + 2, base + 3]
    return pos, nrm, idx

def merge(boxes):
    pos, nrm, idx = [], [], []
    for b in boxes:
        p, n, i = box(*b)
        off = len(pos)
        pos += p; nrm += n; idx += [off + k for k in i]
    return pos, nrm, idx

HALF = 6.0                        # floor is 12 x 12 m, centred on the origin
floor = [(0, -0.05, 0, HALF * 2, 0.1, HALF * 2)]
grid = []
for k in range(-6, 7):            # 1 m grid lines, just above the floor
    grid.append((k, 0.005, 0, 0.03, 0.01, HALF * 2))
    grid.append((0, 0.005, k, HALF * 2, 0.01, 0.03))

RACK_W, RACK_H, RACK_D = 0.6, 2.0, 1.0
racks, leds = [], []
for side in (-1, 1):              # two rows facing the aisle along Z
    x = side * 1.6
    for r in range(6):
        z = -3.0 + r * 1.2
        racks.append((x, RACK_H / 2, z, RACK_D, RACK_H, RACK_W))
        face = x - side * (RACK_D / 2 + 0.01)   # front face towards the aisle
        for u in range(5):
            y = 0.35 + u * 0.32
            if (r + u) % 3 == 0:
                continue          # some empty slots, so the rows don't look stamped
            leds.append((face, y, z - 0.18, 0.02, 0.03, 0.08))
            leds.append((face, y, z + 0.12, 0.02, 0.03, 0.14))
beacon = [(0, 0.06, 0, 0.36, 0.12, 0.36), (0, 0.36, 0, 0.1, 0.5, 0.1), (0, 0.66, 0, 0.5, 0.08, 0.08)]

buf = bytearray()
accessors, views, meshes = [], [], []

def add(data, fmt, count, target, comp, typ, minmax=None):
    while len(buf) % 4: buf.append(0)
    off = len(buf)
    for d in data:
        buf.extend(struct.pack(fmt, *d) if isinstance(d, tuple) else struct.pack(fmt, d))
    view = {"buffer": 0, "byteOffset": off, "byteLength": len(buf) - off}
    if target: view["target"] = target
    views.append(view)
    acc = {"bufferView": len(views) - 1, "componentType": comp, "count": count, "type": typ}
    if minmax: acc["min"], acc["max"] = minmax
    accessors.append(acc)
    return len(accessors) - 1

parts = (("floor", floor, 0), ("grid", grid, 1), ("racks", racks, 2), ("leds", leds, 3), ("beacon", beacon, 4))
for name, boxes, mat in parts:
    p, n, i = merge(boxes)
    mn = [min(v[a] for v in p) for a in range(3)]
    mx = [max(v[a] for v in p) for a in range(3)]
    pa = add(p, "<3f", len(p), 34962, 5126, "VEC3", (mn, mx))
    na = add(n, "<3f", len(n), 34962, 5126, "VEC3")
    ia = add(i, "<I", len(i), 34963, 5125, "SCALAR")
    meshes.append({"name": name, "primitives": [{"attributes": {"POSITION": pa, "NORMAL": na}, "indices": ia, "material": mat}]})

# Animations on the Beacon node (index 4): "idle" turns it once in 4 s, "pulse" scales it.
times = [0.0, 1.0, 2.0, 3.0, 4.0]
t_acc = add(times, "<f", len(times), None, 5126, "SCALAR", ([0.0], [4.0]))
rot = []
for t in times:
    a = math.pi * 2 * t / 4.0 / 2     # half angle about +Y
    rot.append((0.0, round(math.sin(a), 6), 0.0, round(math.cos(a), 6)))
r_acc = add(rot, "<4f", len(rot), None, 5126, "VEC4")
p_times = [0.0, 0.5, 1.0]
pt_acc = add(p_times, "<f", len(p_times), None, 5126, "SCALAR", ([0.0], [1.0]))
s_acc = add([(1.0, 1.0, 1.0), (1.25, 1.25, 1.25), (1.0, 1.0, 1.0)], "<3f", 3, None, 5126, "VEC3")
animations = [
    {"name": "idle", "samplers": [{"input": t_acc, "output": r_acc, "interpolation": "LINEAR"}],
     "channels": [{"sampler": 0, "target": {"node": 4, "path": "rotation"}}]},
    {"name": "pulse", "samplers": [{"input": pt_acc, "output": s_acc, "interpolation": "LINEAR"}],
     "channels": [{"sampler": 0, "target": {"node": 4, "path": "scale"}}]},
]

gltf = {
    "asset": {"version": "2.0", "generator": "tools/art/server_room_gltf.py"},
    "scene": 0,
    "scenes": [{"nodes": [0, 1, 2, 3, 4]}],
    "nodes": [{"name": "Floor", "mesh": 0}, {"name": "Grid", "mesh": 1}, {"name": "Racks", "mesh": 2},
              {"name": "Leds", "mesh": 3}, {"name": "Beacon", "mesh": 4, "translation": [0, 0, 0]}],
    "meshes": meshes,
    "materials": [
        {"name": "Floor", "pbrMetallicRoughness": {"baseColorFactor": [0.03, 0.06, 0.1, 1], "metallicFactor": 0.1, "roughnessFactor": 0.9}},
        {"name": "Grid", "pbrMetallicRoughness": {"baseColorFactor": [0.1, 0.4, 0.55, 1], "metallicFactor": 0.0, "roughnessFactor": 0.5},
         "emissiveFactor": [0.12, 0.5, 0.7]},
        {"name": "Rack", "pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.15, 0.2, 1], "metallicFactor": 0.5, "roughnessFactor": 0.5}},
        {"name": "Led", "pbrMetallicRoughness": {"baseColorFactor": [0.2, 0.9, 0.6, 1], "metallicFactor": 0.0, "roughnessFactor": 0.4},
         "emissiveFactor": [0.3, 1.0, 0.7]},
        {"name": "Beacon", "pbrMetallicRoughness": {"baseColorFactor": [0.3, 0.75, 0.97, 1], "metallicFactor": 0.2, "roughnessFactor": 0.4},
         "emissiveFactor": [0.3, 0.75, 0.97]},
    ],
    "animations": animations,
    "buffers": [{"byteLength": len(buf), "uri": "data:application/octet-stream;base64," + base64.b64encode(bytes(buf)).decode()}],
    "bufferViews": views,
    "accessors": accessors,
}
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "../../godot/project/models/server_room.gltf")
with open(out, "w") as f:
    json.dump(gltf, f, indent=1)
print("wrote", os.path.normpath(out), len(buf), "bytes of geometry")
