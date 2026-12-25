"""Whether a station's mesh file can be read, for the smoke test: what the window's reader would refuse (the kit's
readMesh), found without drawing it. STL, OBJ, PLY, GLB and glTF, by the standard library alone.

    fault(name, data, files)  why the file `name` can't be read, to follow "<name>: ", or None
    needed(name, data)        the data files a glTF can't do without, to hand to fault() in `files`
"""

from __future__ import annotations

import base64
import json
import math
import posixpath
import re
import struct
from urllib.parse import unquote, unquote_to_bytes

DAMAGED = "it is damaged or cut off"
EMPTY = "it has no triangles to show"
NUMBER = re.compile(rb"[+-]?(\d+(\.\d*)?|\.\d+)([eE][+-]?\d+)?")
WHOLE = re.compile(rb"[+-]?\d+")


class Fault(Exception):
    pass


def item(rows: list, i: int):
    """`rows[i]` of a glTF, whose numbers point from the start: -1 is no row."""
    need(i >= 0)
    return rows[i]


def need(cond: bool, why: str = DAMAGED) -> None:
    if not cond:
        raise Fault(why)


def number(word: bytes) -> float:
    """As the window reads a number: what it starts with, or nan."""
    try:
        return float(word)
    except ValueError:
        start = NUMBER.match(word)
        return float(start[0]) if start else math.nan


def stl(data: bytes) -> int:
    said = struct.unpack_from("<I", data, 80)[0] if len(data) >= 84 else -1
    if len(data) != 84 + said * 50 and re.match(rb".{0,4}solid", data[:9], re.S):  # the text form
        facets = data.count(b"endfacet")
        need(b"endsolid" in data and data.count(b"vertex") == facets * 3)
        need(len(re.findall(rb"(?<!end)facet\s", data)) == facets)
        corners = 0
        for corner in re.finditer(rb"vertex\s+(\S+)\s+(\S+)\s+(\S+)", data):
            need(all(math.isfinite(float(w)) for w in corner.groups()))  # a word that is no number: ValueError
            corners += 1
        need(corners == facets * 3)
        return facets
    need(said >= 0 and len(data) >= 84 + said * 50)
    total = 0.0  # one that isn't finite makes the sum so
    for corner in struct.iter_unpack("<12x9f2x", memoryview(data)[84:84 + said * 50]):
        total += sum(corner)
    need(math.isfinite(total))
    return said


def obj(data: bytes) -> int:
    data = data.replace(b"\r\n", b"\n").replace(b"\\\n", b"")
    triangles, good = 0, []  # one entry a vertex: whether its three numbers are numbers
    for line in re.finditer(rb"^[ \t]*(v|f)[ \t]+([^\n]*)", data, re.M):
        words = line[2].split()
        if line[1] == b"v":
            good.append(len(words) >= 3 and all(math.isfinite(number(w)) for w in words[:3]))
        elif len(words) > 2:
            for word in words:
                at = WHOLE.match(word)
                i = int(at[0]) if at else 0
                need(0 < abs(i) <= len(good) and good[i - 1 if i > 0 else i])  # a face's corner that isn't there
            triangles += len(words) - 2
    return triangles


PLY = {"char": "b", "int8": "b", "uchar": "B", "uint8": "B", "short": "h", "int16": "h", "ushort": "H", "uint16": "H",
       "int": "i", "int32": "i", "uint": "I", "uint32": "I", "float": "f", "float32": "f", "double": "d", "float64": "d"}


def ply(data: bytes) -> int:
    head_end = rb"[\r\n]end_header(\r\n|$)" if data.startswith(b"ply\r\n") else rb"[\r\n]end_header([\r\n]|$)"
    end = re.search(head_end, data[:1 << 16])
    need(bool(re.match(rb"ply[\r\n]", data) and end))
    elements, form = [], ""  # (name, count, [(property, type, type of its count or None)])
    for line in re.split(r"[\r\n]+", data[:end.end()].decode("latin-1")):
        words = line.split() + [""] * 5
        if words[0] == "format":
            form = words[1]
        elif words[0] == "element":
            need(words[2].isdigit())
            elements.append((words[1], int(words[2]), []))
        elif words[0] == "property" and elements:
            listed = words[1] == "list"
            elements[-1][2].append((words[4] if listed else words[2], words[3] if listed else words[1],
                                    words[2] if listed else None))
    need(all(kind in PLY and (count is None or count in PLY) for _, _, props in elements for _, kind, count in props))

    ascii_words = re.compile(rb"\S+").finditer(data, end.end()) if form == "ascii" else None
    order = "<" if form == "binary_little_endian" else ">"
    at = end.end()

    def read(kind: str, n: int) -> tuple:
        nonlocal at
        if ascii_words is not None:
            values = []
            for _ in range(n):
                word = next(ascii_words, None)
                need(word is not None)
                values.append(number(word[0]))
            return tuple(values)
        layout = f"{order}{n}{PLY[kind]}"
        size = struct.calcsize(layout)
        need(at + size <= len(data))
        values = struct.unpack_from(layout, data, at)
        at += size
        return values

    vertices = next((count for name, count, _ in elements if name == "vertex"), 0)
    faces = 0
    for name, count, props in elements:
        for _ in range(count):
            for prop, kind, count_kind in props:
                if count_kind is None:
                    value = read(kind, 1)[0]
                    if name == "vertex" and prop in ("x", "y", "z"):
                        need(math.isfinite(value))
                    continue
                n = read(count_kind, 1)[0]
                need(0 <= n < 1 << 20)
                corners = read(kind, int(n))
                if name == "face" and prop in ("vertex_indices", "vertex_index"):
                    need(n <= 4, "it has faces with more than four corners: save it as triangles to show it")
                    need(all(0 <= i < vertices for i in corners))
                    faces += n >= 3
    return faces


def gltf_parts(data: bytes) -> tuple[dict, bytes | None]:
    """A glTF's JSON, and a GLB's binary piece."""
    binary = None
    if data[:4] == b"glTF":
        need(len(data) >= 20)
        declared, size = struct.unpack_from("<8xI I", data)
        need(declared <= len(data) and 20 + size <= declared)
        if 20 + size + 8 <= declared:
            length, kind = struct.unpack_from("<I4s", data, 20 + size)
            need(20 + size + 8 + length <= declared)
            if kind == b"BIN\0":
                binary = data[28 + size:28 + size + length]
        data = data[20:20 + size]
    try:
        doc = json.loads(data.decode("utf-8-sig", "replace"))
    except (ValueError, RecursionError):
        doc = None
    need(isinstance(doc, dict))
    return doc, binary


def side(name: str, uri: str) -> str | None:
    """The file beside the mesh file `name` that its `uri` means, or None: one the window would not ask for."""
    path = unquote(uri).strip().replace("\\", "/")
    if not path or path.startswith("/") or re.match(r"[A-Za-z][A-Za-z0-9+.-]*:", path):
        return None
    path = posixpath.normpath(posixpath.join(posixpath.dirname(name), path))
    return None if path == ".." or path.startswith("../") else path


def needed(name: str, data: bytes) -> list[str]:
    if not name.lower().endswith((".gltf", ".glb")):
        return []
    try:
        doc, _ = gltf_parts(data)
        uris = [b.get("uri", "") for b in doc.get("buffers", [])]
        return [path for uri in uris if uri and not uri.startswith("data:") and (path := side(name, uri))]
    except (Fault, AttributeError, TypeError):
        return []  # fault() says what is wrong with it


COMPONENT = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT2": 4, "MAT3": 9, "MAT4": 16}


def gltf(name: str, data: bytes, files: dict[str, bytes]) -> int:
    doc, binary = gltf_parts(data)
    need(str(doc["asset"]["version"])[:1] >= "2")
    primitives = [p for mesh in doc.get("meshes", []) for p in mesh["primitives"]]
    packed = set(doc.get("extensionsRequired", []))
    packed |= {e for p in primitives for e in p.get("extensions", {}) if e == "KHR_draco_mesh_compression"}
    for one in packed:
        how = "Draco" if one == "KHR_draco_mesh_compression" else "Meshopt" if one.endswith("_meshopt_compression") else ""
        need(not how, f"it is compressed with {how}: save it without compression to show it")

    views = doc.get("bufferViews", [])
    need(sum(v["byteLength"] for v in views) >= 0)

    def buffer(i: int) -> bytes:
        said = item(doc["buffers"], i)
        uri = said.get("uri")
        if uri is None:
            whole = binary
        elif uri.startswith("data:"):
            head, _, body = uri.partition(",")
            whole = unquote_to_bytes(body)
            if head.endswith(";base64"):
                packed_bytes = b"".join(whole.split())
                whole = base64.b64decode(packed_bytes + b"=" * (-len(packed_bytes) % 4), validate=True)
        else:
            whole = files.get(side(name, uri) or "")
            need(whole is not None, f"it needs {unquote(uri)}, which isn't there")
        need(whole is not None and len(whole) >= said["byteLength"])
        return whole[:said["byteLength"]]

    def values(i: int) -> list[tuple]:
        said = item(doc["accessors"], i)
        kind, width, count = COMPONENT[said["componentType"]], WIDTH[said["type"]], said["count"]
        if "bufferView" not in said:
            return []
        view = item(views, said["bufferView"])
        whole = buffer(view["buffer"])
        start = view.get("byteOffset", 0)
        need(start + view["byteLength"] <= len(whole))
        one = struct.calcsize(f"<{width}{kind}")
        stride, offset = view.get("byteStride", one), said.get("byteOffset", 0)
        need(count > 0 and offset + stride * (count - 1) + one <= view["byteLength"])
        return [struct.unpack_from(f"<{width}{kind}", whole, start + offset + stride * i) for i in range(count)]

    # the triangles of each mesh, its numbers read on the way
    made = []
    for mesh in doc.get("meshes", []):
        triangles = 0
        for p in mesh["primitives"]:
            mode = p.get("mode", 4)
            if mode < 4:
                continue  # points and lines aren't drawn
            read = {key: values(i) for key, i in p["attributes"].items()}
            need(all(math.isfinite(sum(c)) for c in read["POSITION"]))
            count = item(doc["accessors"], p["attributes"]["POSITION"])["count"]
            if "indices" in p:
                indices = values(p["indices"])
                need(all(i < count for (i,) in indices))
                count = item(doc["accessors"], p["indices"])["count"]
            triangles += count // 3 if mode == 4 else max(count - 2, 0)
        made.append(triangles)

    # what the scene that opens draws; a node inside itself is waited for without end
    nodes, scenes = doc.get("nodes", []), doc.get("scenes", [])
    drawn, done, open_ = 0, set(), set()
    todo = [(i, False) for i in (item(scenes, doc.get("scene", 0)).get("nodes", []) if scenes else [])]
    while todo:
        i, leaving = todo.pop()
        if leaving:
            open_.discard(i)
            done.add(i)
            continue
        need(i not in open_)
        if i in done:
            continue
        open_.add(i)
        node = item(nodes, i)
        drawn += item(made, node["mesh"]) if "mesh" in node else 0
        todo.append((i, True))
        todo.extend((child, False) for child in node.get("children", []))
    return drawn


def fault(name: str, data: bytes, files: dict[str, bytes]) -> str | None:
    kind = name.rsplit(".", 1)[-1].lower()
    if not data:
        return "it is empty"
    try:
        read = {"stl": stl, "obj": obj, "ply": ply}.get(kind)
        triangles = read(data) if read else gltf(name, data, files)
    except Fault as e:
        return str(e)
    except (KeyError, IndexError, TypeError, ValueError, AttributeError, OverflowError, struct.error, RecursionError):
        return DAMAGED  # numbers that point nowhere, a shape of JSON it doesn't have
    return None if triangles else EMPTY
