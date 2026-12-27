"""Download a Poly Haven glTF model and convert it to the Lab 6 YAML/OBJ format.

The converter keeps base color, tangent-space normal and ARM textures. ARM uses
the common Poly Haven packing of occlusion, roughness and metallic channels.
It intentionally supports the static mesh subset used by the gallery assets.
"""

from __future__ import annotations

import argparse
import base64
import json
import math
import struct
import urllib.request
from pathlib import Path


def download(url: str, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists():
        return
    print(f"download {url}")
    urllib.request.urlretrieve(url, path)


def read_uri(root: Path, uri: str) -> bytes:
    if uri.startswith("data:"):
        return base64.b64decode(uri.split(",", 1)[1])
    return (root / uri).read_bytes()


def mat4_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def transform_point(m, p):
    x, y, z = p
    return (
        m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3],
        m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3],
        m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3],
    )


def transform_vector(m, p):
    x, y, z = p
    return (
        m[0][0] * x + m[0][1] * y + m[0][2] * z,
        m[1][0] * x + m[1][1] * y + m[1][2] * z,
        m[2][0] * x + m[2][1] * y + m[2][2] * z,
    )


def node_matrix(node):
    if "matrix" in node:
        x = node["matrix"]
        return [[x[c * 4 + r] for c in range(4)] for r in range(4)]
    t = node.get("translation", [0, 0, 0])
    s = node.get("scale", [1, 1, 1])
    q = node.get("rotation", [0, 0, 0, 1])
    x, y, z, w = q
    return [
        [s[0] * (1 - 2 * y * y - 2 * z * z), s[1] * (2 * x * y - 2 * z * w), s[2] * (2 * x * z + 2 * y * w), t[0]],
        [s[0] * (2 * x * y + 2 * z * w), s[1] * (1 - 2 * x * x - 2 * z * z), s[2] * (2 * y * z - 2 * x * w), t[1]],
        [s[0] * (2 * x * z - 2 * y * w), s[1] * (2 * y * z + 2 * x * w), s[2] * (1 - 2 * x * x - 2 * y * y), t[2]],
        [0, 0, 0, 1],
    ]


def accessor_values(doc, buffers, index):
    acc = doc["accessors"][index]
    view = doc["bufferViews"][acc["bufferView"]]
    raw = buffers[view["buffer"]]
    component = {5121: ("B", 1), 5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}[acc["componentType"]]
    width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[acc["type"]]
    stride = view.get("byteStride", component[1] * width)
    offset = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
    fmt = "<" + component[0] * width
    out = []
    for i in range(acc["count"]):
        value = struct.unpack_from(fmt, raw, offset + i * stride)
        out.append(value if width > 1 else value[0])
    return out


def copy_texture(doc, root: Path, out: Path, image_index: int, name: str) -> str:
    image = doc["images"][image_index]
    src = image.get("uri")
    if not src:
        raise RuntimeError("bufferView images are not supported by this importer")
    suffix = Path(src).suffix or ".jpg"
    target = out / f"{name}{suffix}"
    target.write_bytes(read_uri(root, src))
    return target.name


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("gltf", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--name", default="asset")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    doc = json.loads(args.gltf.read_text(encoding="utf-8"))
    buffers = [read_uri(args.gltf.parent, b["uri"]) for b in doc["buffers"]]

    materials = []
    for i, material in enumerate(doc.get("materials", [])):
        pbr = material.get("pbrMetallicRoughness", {})
        base = pbr.get("baseColorTexture", {}).get("index")
        normal = material.get("normalTexture", {}).get("index")
        orm = material.get("occlusionTexture", {}).get("index")
        if orm is None and "metallicRoughnessTexture" in pbr:
            orm = pbr["metallicRoughnessTexture"]["index"]
        textures = {}
        for label, tex_index in (("base", base), ("normal", normal), ("orm", orm)):
            if tex_index is None:
                continue
            tex = doc["textures"][tex_index]
            textures[label] = copy_texture(doc, args.gltf.parent, args.out, tex["source"], f"{args.name}_{i}_{label}")
        materials.append((f"mat_{i}", textures))

    obj_path = args.out / f"{args.name}.obj"
    mtl_path = args.out / f"{args.name}.mtl"
    with mtl_path.open("w", encoding="utf-8") as mtl:
        for name, textures in materials:
            mtl.write(f"newmtl {name}\nKd 1 1 1\nKa 0 0 0\n")
            if "base" in textures:
                mtl.write(f"map_Kd {textures['base']}\n")
            if "normal" in textures:
                mtl.write(f"bump {textures['normal']}\n")
            mtl.write("\n")

    nodes = doc.get("nodes", [])
    scenes = doc.get("scenes", [])
    roots = scenes[doc.get("scene", 0)].get("nodes", []) if scenes else []
    entries = []
    def visit(node_index, parent):
        node = nodes[node_index]
        world = mat4_mul(parent, node_matrix(node))
        if "mesh" in node:
            entries.append((node["mesh"], world))
        for child in node.get("children", []):
            visit(child, world)
    for root_index in roots:
        visit(root_index, [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]])

    vertices, normals, uvs, faces = [], [], [], []
    for mesh_index, matrix in entries:
        for primitive in doc["meshes"][mesh_index]["primitives"]:
            attrs = primitive["attributes"]
            pos = accessor_values(doc, buffers, attrs["POSITION"])
            nor = accessor_values(doc, buffers, attrs["NORMAL"]) if "NORMAL" in attrs else [(0, 1, 0)] * len(pos)
            uv = accessor_values(doc, buffers, attrs["TEXCOORD_0"]) if "TEXCOORD_0" in attrs else [(0, 0)] * len(pos)
            base = len(vertices) + 1
            vertices.extend(transform_point(matrix, p) for p in pos)
            normals.extend(transform_vector(matrix, n) for n in nor)
            uvs.extend(uv)
            indices = accessor_values(doc, buffers, primitive["indices"]) if "indices" in primitive else list(range(len(pos)))
            for i in range(0, len(indices), 3):
                faces.append((base + indices[i], base + indices[i + 1], base + indices[i + 2], primitive.get("material", 0)))

    with obj_path.open("w", encoding="utf-8") as obj:
        obj.write(f"mtllib {mtl_path.name}\n")
        for v in vertices: obj.write("v %.7g %.7g %.7g\n" % v)
        for t in uvs: obj.write("vt %.7g %.7g\n" % t)
        for n in normals: obj.write("vn %.7g %.7g %.7g\n" % n)
        active = None
        for a, b, c, mat in faces:
            if mat != active:
                obj.write(f"usemtl mat_{mat}\n")
                active = mat
            obj.write(f"f {a}/{a}/{a} {b}/{b}/{b} {c}/{c}/{c}\n")

    (args.out / f"{args.name}.yaml").write_text(
        "Materials:\n" + "".join(
            f"  - Name: mat_{i}\n    AlbedoMap: {tex.get('base', '')}\n    NormalMap: {tex.get('normal', '')}\n    ORMMap: {tex.get('orm', '')}\n"
            for i, (_, tex) in enumerate(materials)
        ) + f"Models:\n  - Mesh: {obj_path.name}\n    Material: mat_0\n",
        encoding="utf-8",
    )
    print(f"wrote {obj_path} with {len(faces)} triangles")


if __name__ == "__main__":
    main()
