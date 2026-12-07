#!/usr/bin/env python3
# ReImagined (Godot shell): draws a small desk terminal (base, keyboard, tilted screen with an
# emissive display) from boxes and writes it as glTF 2.0 with an embedded buffer:
# godot/project/models/terminal.gltf. Original geometry, no outside art. Modelled on
# tools/art/rack_gltf.py; registered as "terminal" in godot/project/assets/manifest.json
# (docs/reimagined/GODOT_SHELL.md, "Apps and assets").
#
#   python3 tools/art/terminal_gltf.py [out.gltf]
import base64, json, math, struct, sys, os

def box(cx, cy, cz, sx, sy, sz, tilt=0.0, pivot=(0, 0, 0)):
    """Axis-aligned box centred on (cx, cy, cz), then rotated by `tilt` radians about the X
    axis through `pivot` (positive tilts the top away from the viewer, towards -Z)."""
    hx, hy, hz = sx / 2, sy / 2, sz / 2
    faces = [  # normal, four corners (counter-clockwise seen from outside)
        ((1, 0, 0), [(hx, -hy, -hz), (hx, hy, -hz), (hx, hy, hz), (hx, -hy, hz)]),
        ((-1, 0, 0), [(-hx, -hy, hz), (-hx, hy, hz), (-hx, hy, -hz), (-hx, -hy, -hz)]),
        ((0, 1, 0), [(-hx, hy, -hz), (-hx, hy, hz), (hx, hy, hz), (hx, hy, -hz)]),
        ((0, -1, 0), [(-hx, -hy, hz), (-hx, -hy, -hz), (hx, -hy, -hz), (hx, -hy, hz)]),
        ((0, 0, 1), [(-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz)]),
        ((0, 0, -1), [(hx, -hy, -hz), (-hx, -hy, -hz), (-hx, hy, -hz), (hx, hy, -hz)]),
    ]
    c, s = math.cos(-tilt), math.sin(-tilt)

    def rot(v):  # rotation about X: y' = y c - z s, z' = y s + z c
        return (v[0], v[1] * c - v[2] * s, v[1] * s + v[2] * c)

    pos, nrm, idx = [], [], []
    for n, corners in faces:
        base = len(pos)
        for k in corners:
            p = rot((cx + k[0] - pivot[0], cy + k[1] - pivot[1], cz + k[2] - pivot[2]))
            pos.append((round(p[0] + pivot[0], 6), round(p[1] + pivot[1], 6), round(p[2] + pivot[2], 6)))
            nrm.append(tuple(round(a, 6) for a in rot(n)))
        idx += [base, base + 1, base + 2, base, base + 2, base + 3]
    return pos, nrm, idx

def merge(boxes):
    pos, nrm, idx = [], [], []
    for b in boxes:
        p, n, i = box(*b)
        off = len(pos)
        pos += p; nrm += n; idx += [off + k for k in i]
    return pos, nrm, idx

TILT = math.radians(12)          # screen leans back
PIVOT = (0, 0.40, -0.12)         # top of the neck
casing = [
    (0, 0.04, 0, 0.9, 0.08, 0.6),                               # desk base
    (0, 0.24, -0.12, 0.14, 0.32, 0.12),                         # neck
    (0, 0.68, -0.12, 0.84, 0.54, 0.07, TILT, PIVOT),            # screen housing
]
keyboard = [(0, 0.095, 0.17, 0.7, 0.03, 0.2)]
for row in range(3):                                            # key rows
    keyboard.append((0, 0.115, 0.11 + row * 0.055, 0.64, 0.012, 0.04))
display = [(0, 0.68, -0.08, 0.74, 0.44, 0.01, TILT, PIVOT)]     # glowing panel, in front of the housing

buf = bytearray()
accessors, views, meshes = [], [], []

def add(data, fmt, count, target, comp, typ, minmax=None):
    while len(buf) % 4: buf.append(0)
    off = len(buf)
    for d in data:
        buf.extend(struct.pack(fmt, *d) if isinstance(d, tuple) else struct.pack(fmt, d))
    views.append({"buffer": 0, "byteOffset": off, "byteLength": len(buf) - off, "target": target})
    acc = {"bufferView": len(views) - 1, "componentType": comp, "count": count, "type": typ}
    if minmax: acc["min"], acc["max"] = minmax
    accessors.append(acc)
    return len(accessors) - 1

for name, boxes, mat in (("casing", casing, 0), ("keyboard", keyboard, 1), ("display", display, 2)):
    p, n, i = merge(boxes)
    mn = [min(v[a] for v in p) for a in range(3)]
    mx = [max(v[a] for v in p) for a in range(3)]
    pa = add(p, "<3f", len(p), 34962, 5126, "VEC3", (mn, mx))
    na = add(n, "<3f", len(n), 34962, 5126, "VEC3")
    ia = add(i, "<I", len(i), 34963, 5125, "SCALAR")
    meshes.append({"name": name, "primitives": [{"attributes": {"POSITION": pa, "NORMAL": na}, "indices": ia, "material": mat}]})

gltf = {
    "asset": {"version": "2.0", "generator": "tools/art/terminal_gltf.py"},
    "scene": 0,
    "scenes": [{"nodes": [0, 1, 2]}],
    "nodes": [{"name": "Casing", "mesh": 0}, {"name": "Keyboard", "mesh": 1}, {"name": "Display", "mesh": 2}],
    "meshes": meshes,
    "materials": [
        {"name": "Casing", "pbrMetallicRoughness": {"baseColorFactor": [0.22, 0.26, 0.33, 1], "metallicFactor": 0.2, "roughnessFactor": 0.6}},
        {"name": "Keys", "pbrMetallicRoughness": {"baseColorFactor": [0.12, 0.14, 0.18, 1], "metallicFactor": 0.0, "roughnessFactor": 0.8}},
        {"name": "Screen", "pbrMetallicRoughness": {"baseColorFactor": [0.05, 0.25, 0.2, 1], "metallicFactor": 0.0, "roughnessFactor": 0.3},
         "emissiveFactor": [0.25, 1.0, 0.75]},
    ],
    "buffers": [{"byteLength": len(buf), "uri": "data:application/octet-stream;base64," + base64.b64encode(bytes(buf)).decode()}],
    "bufferViews": views,
    "accessors": accessors,
}
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "../../godot/project/models/terminal.gltf")
with open(out, "w") as f:
    json.dump(gltf, f, indent=1)
print("wrote", os.path.normpath(out), len(buf), "bytes of geometry")
