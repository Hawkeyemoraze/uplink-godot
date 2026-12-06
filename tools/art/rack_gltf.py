#!/usr/bin/env python3
# Draws a small server-rack model from boxes and writes it as glTF 2.0 with an
# embedded buffer: godot/project/models/rack.gltf. Original geometry, no outside art.
# It is the prototype's test model for 3D inside the 2D desktop (docs/reimagined/GODOT.md).
#
#   python3 tools/art/rack_gltf.py [out.gltf]
import base64, json, struct, sys, os

def box(cx, cy, cz, sx, sy, sz):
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
        for c in corners:
            pos.append((cx + c[0], cy + c[1], cz + c[2]))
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

body = [(0, 1.0, 0, 0.9, 2.0, 0.8)]                        # cabinet
for k in range(6):                                          # server units
    body.append((0, 0.3 + k * 0.3, 0.41, 0.8, 0.22, 0.04))
lights = []
for k in range(6):                                          # status lights
    lights.append((0.3, 0.3 + k * 0.3, 0.44, 0.06, 0.04, 0.02))
    lights.append((0.2, 0.3 + k * 0.3, 0.44, 0.06, 0.04, 0.02))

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

for name, boxes, mat in (("rack", body, 0), ("lights", lights, 1)):
    p, n, i = merge(boxes)
    mn = [min(v[a] for v in p) for a in range(3)]
    mx = [max(v[a] for v in p) for a in range(3)]
    pa = add(p, "<3f", len(p), 34962, 5126, "VEC3", (mn, mx))
    na = add(n, "<3f", len(n), 34962, 5126, "VEC3")
    ia = add(i, "<I", len(i), 34963, 5125, "SCALAR")
    meshes.append({"name": name, "primitives": [{"attributes": {"POSITION": pa, "NORMAL": na}, "indices": ia, "material": mat}]})

gltf = {
    "asset": {"version": "2.0", "generator": "tools/art/rack_gltf.py"},
    "scene": 0,
    "scenes": [{"nodes": [0, 1]}],
    "nodes": [{"name": "Rack", "mesh": 0}, {"name": "Lights", "mesh": 1}],
    "meshes": meshes,
    "materials": [
        {"name": "Metal", "pbrMetallicRoughness": {"baseColorFactor": [0.16, 0.19, 0.24, 1], "metallicFactor": 0.7, "roughnessFactor": 0.4}},
        {"name": "Status", "pbrMetallicRoughness": {"baseColorFactor": [0.2, 0.9, 1.0, 1]}, "emissiveFactor": [0.2, 0.9, 1.0]},
    ],
    "buffers": [{"byteLength": len(buf), "uri": "data:application/octet-stream;base64," + base64.b64encode(bytes(buf)).decode()}],
    "bufferViews": views,
    "accessors": accessors,
}
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "../../godot/project/models/rack.gltf")
with open(out, "w") as f:
    json.dump(gltf, f, indent=1)
print("wrote", os.path.normpath(out), len(buf), "bytes of geometry")
