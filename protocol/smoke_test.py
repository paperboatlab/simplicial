"""Protocol smoke test for any Paperboat station.

Connects to a running station, checks the handshake, then runs the station's own starter
graph (from graph.load), a graph with an algebraic loop, one with a block the station doesn't have,
and a cancelled run. Every message either way is checked against the protocol's JSON
Schema (schema/paperboat-0.schema.json). Knows no domain, so every station (simulation or
not, any language, the C++ engine) must pass it. Exits non-zero on failure.

    python3 protocol/smoke_test.py --port <port>
    python3 protocol/smoke_test.py --self-test   # its own test, on stations made up here
"""

from __future__ import annotations  # macOS's own python3 is 3.9: `X | None` in a hint stays a string

import argparse
import asyncio
import contextlib
import io
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))  # beside us, even under -I or PYTHONSAFEPATH
import mesh_check
from conformance import Validator, WebSocket as ClientConnection, connect

SCHEMA = json.loads((Path(__file__).parent / "schema" / "paperboat-0.schema.json").read_text())
TO_UI = Validator({**SCHEMA, "$ref": "#/$defs/toUI"})
TO_BACKEND = Validator({**SCHEMA, "$ref": "#/$defs/toStation"})

RUN_LIMIT = 60.0  # s, for one run at full speed: `simplicial check` gives this whole test 2 minutes

def check(cond: bool, what: str) -> None:
    if not cond:
        print(f"FAIL: {what}")
        sys.exit(1)


def conforms(validator: Validator, msg: dict, way: str) -> None:
    errors = list(validator.iter_errors(msg))
    check(not errors, f"{way} {msg.get('type')} breaks the schema: " + "; ".join(
        f"{'/'.join(map(str, e.path)) or '(message)'}: {e.message[:120]}" for e in errors[:3]))


async def recv(ws: ClientConnection) -> dict:
    try:
        data = await asyncio.wait_for(ws.recv(), timeout=20)
    except asyncio.TimeoutError:
        check(False, "the station said nothing for 20 s")
    if isinstance(data, bytes):  # a piece of a file: its message, and how many bytes came with it
        head = 4 + int.from_bytes(data[:4], "little")
        msg = json.loads(data[4:head])
        check(msg.get("type") == "file" and "error" not in msg, f"a binary message that is no piece of a file: {msg}")
        conforms(TO_UI, msg, "station sent")
        return {**msg, "bytes": len(data) - head, "piece": data[head:]}
    msg = json.loads(data)
    conforms(TO_UI, msg, "station sent")
    return msg


async def send(ws: ClientConnection, msg: dict, check_schema: bool = True) -> None:
    if check_schema:  # off only to send a deliberately bad message
        conforms(TO_BACKEND, msg, "test would send")
    await ws.send(json.dumps(msg))


def cycle_graph(blocks: list[dict]) -> dict:
    """Two copies of any block with a signal input and output, wired into a loop.

    Step ports are skipped: a loop of steps is a Repeat; a loop of signals is an algebraic loop.
    """
    def signal_ports(ports: list[dict]) -> list[str]:
        return [p["id"] for p in ports if p.get("type", "signal") != "step"]

    # Linked blocks belong to station objects, so they can't be copied freely, and whether one
    # has feedthrough is its object's to say (a Model's feedthrough()), not the catalog's: skip
    # them. Step blocks (even with signal ports) read their inputs after the pass, so they never
    # loop: skip them too. A block without feedthrough (an integrator, a delay) may close a loop
    # without being algebraic: skip it as well.
    def plain(b: dict) -> bool:
        return (not b.get("linked") and b.get("feedthrough", True)
                and all(p.get("type", "signal") != "step" for p in b["inputs"] + b["outputs"]))
    b = next((b for b in blocks if plain(b) and signal_ports(b["inputs"]) and signal_ports(b["outputs"])), None)
    if b is None:
        print("FAIL: catalog has no block with both a signal input and output")
        sys.exit(1)
    i, o = signal_ports(b["inputs"])[0], signal_ports(b["outputs"])[0]
    return {
        "nodes": [{"id": "c1", "type": b["type"], "params": {}}, {"id": "c2", "type": b["type"], "params": {}}],
        "edges": [{"from": ["c1", o], "to": ["c2", i]}, {"from": ["c2", o], "to": ["c1", i]}],
    }


def in_short(text: str) -> str:
    """An error's text without the WebAssembly backtrace in the middle of it: what happened, and its cause."""
    what, _, rest = text.partition("error while executing at wasm backtrace:")
    _, _, cause = rest.partition("Caused by:")
    return what + " ".join(cause.split()) if cause.strip() else text


async def handshake(ws: ClientConnection) -> dict[str, dict]:
    """The handshake's messages by type, up to graph.load: hello and catalog first, then the scene; a station
    with variables also sends variables.load and variables.values, in among them, and one with a starter
    station its station.load: graph.load comes last."""
    first = {}
    while "graph.load" not in first:
        msg = await recv(ws)
        # The station host still serves a module whose main threw or exited, and says why to each page.
        check(msg["type"] != "log" or msg["level"] != "error", in_short(msg.get("text", "")))
        check(msg["type"] not in first or msg["type"] == "variables.values", f"{msg['type']} twice in the handshake")
        first[msg["type"]] = msg
    check(list(first)[:2] == ["hello", "catalog"], "hello, then catalog, come first")
    check(set(first) <= {"hello", "catalog", "scene", "variables.load", "variables.values", "station.load", "graph.load"},
          f"unexpected handshake messages: {sorted(set(first))}")
    return first


async def run_until_finished(ws: ClientConnection, graph: dict, cancel_after: float | None = None,
                             settings: dict | None = None, check_schema: bool = True) -> list[dict]:
    """A run's messages, up to its run.finished. One that isn't to be cancelled goes at full speed."""
    began = asyncio.get_running_loop().time()
    await send(ws, {"type": "graph.run", "graph": graph, **({"settings": settings} if settings else {})}, check_schema)
    cancelling = None
    if cancel_after is not None:
        async def cancel() -> None:
            await asyncio.sleep(cancel_after)
            await send(ws, {"type": "run.cancel"})
        cancelling = asyncio.create_task(cancel())
    msgs = []
    while True:
        msg = await recv(ws)
        msgs.append(msg)
        if msg["type"] == "run.finished":
            break
        # one with a Switch, a Key or a tunable variable goes at the clock's speed until it is told otherwise
        if msg["type"] == "run.started" and cancel_after is None:
            await send(ws, {"type": "run.speed", "speed": 0})
        if asyncio.get_running_loop().time() - began > RUN_LIMIT:
            at = max((m["fraction"] for m in msgs if m["type"] == "run.progress"), default=0)
            check(False, f"a run at full speed didn't end in {RUN_LIMIT:g} s: it was at {at:.0%} of its length. "
                         f"Its blocks: {', '.join(n['id'] for n in graph['nodes'][:8])}")
    if cancelling:  # a run over before its cancel: the cancel isn't sent, or it would end the next run (#598)
        cancelling.cancel()
        await asyncio.gather(cancelling, return_exceptions=True)
    return msgs


async def station_file(ws: ClientConnection, name: str) -> tuple[bytes, str | None]:
    """The file `name` of the station's folder, whole, or why the station doesn't send it."""
    whole, size = bytearray(), 1
    while len(whole) < size:
        at = len(whole)
        await send(ws, {"type": "file.get", "name": name, "at": at})
        while (msg := await recv(ws))["type"] != "file":
            pass
        if "error" in msg:
            return b"", msg["error"]
        piece, size = msg.get("piece", b""), msg["size"]
        check(msg["name"] == name and msg["at"] == at and bool(piece or not size), f"a wrong piece of {name}, at byte {at}")
        whole += piece
    return bytes(whole), None


async def mesh_files(ws: ClientConnection, hello: dict, messages: list[dict], read: set[str]) -> None:
    """The file of every mesh in these scenes is in the station's folder, comes whole, and can be read. `read`: the
    files that already have been."""
    named = {e["src"]: e["id"] for m in messages if m["type"] in ("scene", "scene.patch")
             for e in m["entities"] if "src" in e and e.get("shape", "mesh") == "mesh"}
    named = {name: mesh for name, mesh in named.items()
             if name not in read and not name.startswith(("data:", "http:", "https:"))}
    check(not named or hello.get("files", False),
          f"the meshes of this station are in files ({', '.join(named)}), and what runs it can't send them: update Paperboat")
    for name, mesh in named.items():
        data, why = await station_file(ws, name)
        check(why is None, f"the file of the mesh {mesh}, {name}: {why}")
        beside = {}
        for side in mesh_check.needed(name, data):
            piece, why = await station_file(ws, side)
            if why is None:
                beside[side] = piece
        why = mesh_check.fault(name, data, beside)
        check(why is None, f"the file of the mesh {mesh}, {name}: {why}")
        read.add(name)
    if named:
        print(f"ok  mesh files: {', '.join(named)}")


async def main() -> None:
    parser = argparse.ArgumentParser(description="Paperboat protocol smoke test")
    parser.add_argument("--port", type=int, default=51301)
    parser.add_argument("--self-test", action="store_true", help="test the smoke test itself")
    args = parser.parse_args()
    if args.self_test:
        return await self_test()

    async with connect("127.0.0.1", args.port) as ws:  # where a station listens, and `check` saw it listen
        first = await handshake(ws)
        hello, catalog, loaded = first["hello"], first["catalog"], first["graph.load"]
        scene = first.get("scene", {"type": "missing", "entities": []})
        check(hello["protocol"] == "paperboat/0", "hello")
        check(catalog["type"] == "catalog" and len(catalog["blocks"]) > 0, "catalog")
        # A built-in scene must show something; a graph or web station may have no entities.
        view = hello.get("station", {}).get("view", "scene")
        check(scene["type"] == "scene" and (len(scene["entities"]) > 0 or view != "scene"), "scene")
        check(loaded["type"] == "graph.load" and "nodes" in loaded["graph"], "graph.load")
        blocks = {b["type"]: b for b in catalog["blocks"]}
        starter = loaded["graph"]
        for n in starter["nodes"]:
            check(n["type"] in blocks, f"starter graph uses unknown block {n['type']}")
        monitors = {n["id"] for n in starter["nodes"] if blocks[n["type"]]["kind"] == "monitor"}
        # A descriptor may have no starter graph: then only the handshake and cycle checks run.
        empty = not starter["nodes"]
        if not empty:
            check(len(monitors) > 0, "starter graph has no monitor node")
        print(f"ok  handshake: {hello['engine']}, {len(blocks)} blocks, {len(scene['entities'])} entities, "
              f"starter graph of {len(starter['nodes'])} nodes")

        meshes: set[str] = set()
        await mesh_files(ws, hello, [scene], meshes)

        if catalog.get("objects"):
            station = first.get("station.load", {"type": "missing"})
            check(station["type"] == "station.load", "station.load before graph.load (catalog has objects)")
            ids = {o["id"] for o in station["station"]["objects"]}
            linked = [n["id"] for n in starter["nodes"] if blocks[n["type"]].get("linked")]
            check(all(i in ids for i in linked), "a linked block in the starter graph has no station object")
            print(f"ok  station: {len(ids)} objects, {len(linked)} linked blocks")

        if empty:
            print("--  starter graph is empty: starter run and cancel skipped")
        else:
            msgs = await starter_and_cancel(ws, starter, monitors, hello["run"].get("duration", 10.0))
            await mesh_files(ws, hello, msgs, meshes)

        # An algebraic loop is solved, or (a block with state in it, no single solution)
        # fails naming one of its blocks; either way the run ends.
        msgs = await run_until_finished(ws, cycle_graph(catalog["blocks"]), settings={"duration": 0.5, "speed": 0})
        status = msgs[-1]["status"]
        check(status in ("done", "failed"), f"cycle run status {status}")
        if status == "failed":
            check(any(m["type"] == "node.state" and m["node"] in ("c1", "c2") and m["state"] == "failed" for m in msgs),
                  "failed algebraic loop names none of its blocks")
        print(f"ok  algebraic loop {'solved' if status == 'done' else 'rejected, block named'}")

        # A block the station doesn't have (an old graph, another station's): the run fails
        # and names it, so the UI can mark it.
        lost = {"nodes": [{"id": "lost-1", "type": "no-such-block-type", "params": {"k": 2}}], "edges": []}
        msgs = await run_until_finished(ws, lost)
        check(msgs[-1]["status"] == "failed", f"unknown block run status {msgs[-1]['status']}")
        check(any(m["type"] == "node.state" and m["node"] == "lost-1" and m["state"] == "failed" for m in msgs),
              "unknown block not reported as node.state failed")
        print("ok  unknown block named")

    print("PASS")


async def starter_and_cancel(ws: ClientConnection, starter: dict, monitors: set[str],
                             duration: float = 10.0) -> list[dict]:
    """Run the starter graph to the end, then again with a cancel. Returns the first run's messages."""
    infinite = duration <= 0
    run_settings = {"duration": 0.5, "speed": 0} if infinite else None
    msgs = first = await run_until_finished(ws, starter, settings=run_settings)
    # Samples come one per message, or several in one `signals` batch when they come faster than every 30 ms.
    samples = [s for m in msgs for s in (m["list"] if m["type"] == "signals" else [m] if m["type"] == "signal" else [])]
    signals = [s for s in samples if s["node"] in monitors]
    scene_updates = [m for m in msgs if m["type"] in ("scene", "scene.patch")]
    progress = max((m["fraction"] for m in msgs if m["type"] == "run.progress"), default=0)
    errors = [m for m in msgs if "error" in m["type"] or m.get("level") == "error" or m.get("error")]
    check(msgs[-1]["status"] == "done",
          f"starter run status {msgs[-1]['status']}: " + "; ".join(json.dumps(m)[:300] for m in (errors or msgs[-1:])))
    check({m["node"] for m in signals} == monitors, "not every monitor node got signals")
    check(len(scene_updates) >= 1, "run never updated the scene")
    if not infinite:
        check(progress >= 0.99, f"progress only reached {progress}")
    print(f"ok  starter run: {len(signals)} signals, {len(scene_updates)} scene updates, progress {progress:.2f}")
    # What that run warned, a line each, which `check` says too: that the station's pins took the place of a wire, say.
    for text in dict.fromkeys(m["text"] for m in msgs if m["type"] == "log" and m["level"] == "warn"):
        print("warn  " + text.replace("\n", " "))

    msgs = await run_until_finished(ws, starter, cancel_after=0.5)
    # A one-shot station may finish before the cancel arrives; that is fine.
    status = msgs[-1]["status"]
    check(status in ("cancelled", "done"), f"cancel run status {status}")
    print("ok  cancel" if status == "cancelled" else "ok  cancel (run finished first)")

    # The UI may change a run's length and speed; a bad value fails the run, not the station.
    msgs = await run_until_finished(ws, starter, settings={"duration": 0.1, "speed": 0})
    check(msgs[-1]["status"] == "done", f"run with settings: status {msgs[-1]['status']}")
    msgs = await run_until_finished(ws, starter, settings={"dt": 0}, check_schema=False)
    check(msgs[-1]["status"] == "failed", "a run with dt = 0 did not fail")
    print("ok  run settings")
    return first


class FakeStation:
    """A healthy station, as a WebSocket to it: a run whose settings ask for 0.1 s takes 0.8 s, so a cancel meant for the
    run before it would end it; the run before that one takes `cancelled_run` s; the first one `paced` s, until it is
    asked for full speed (`stuck`: even then); the rest end at once."""

    def __init__(self, cancelled_run: float, paced: float = 0, stuck: bool = False, files: dict[str, bytes] | None = None,
                 warns: list[str] | None = None):
        self.cancelled_run, self.paced, self.stuck, self.runs, self.cancels = cancelled_run, paced, stuck, 0, 0
        self.warns = warns or []  # what each of its runs warns
        self.files = files or {}  # its folder's, sent 64 bytes a piece
        self.sent: asyncio.Queue[str] = asyncio.Queue()
        self.stop: asyncio.Event | None = None  # the run under way's
        self.running: asyncio.Task | None = None

    async def recv(self) -> str:
        return await self.sent.get()

    async def send(self, text: str) -> None:
        msg = json.loads(text)
        if msg["type"] == "file.get":
            head, data = {"type": "file", "name": msg["name"]}, self.files.get(msg["name"])
            if data is None:
                self.sent.put_nowait(json.dumps({**head, "error": "it isn't in the station's folder"}))
            else:
                at = msg.get("at", 0)
                body = json.dumps({**head, "at": at, "size": len(data)}).encode()
                self.sent.put_nowait(len(body).to_bytes(4, "little") + body + data[at:at + 64])
        elif msg["type"] == "graph.run":
            self.runs += 1
            settings = msg.get("settings", {})
            seconds = (self.paced if self.runs == 1 else self.cancelled_run if self.runs == 2
                       else 0.8 if settings.get("duration") == 0.1 else 0)
            self.running = asyncio.create_task(self.run(f"run-{self.runs}", seconds, "failed" if settings.get("dt") == 0 else "done"))
        elif msg["type"] == "run.speed" and self.runs == 1 and self.stop and not self.stuck:
            self.full_speed = True
            self.stop.set()
        elif msg["type"] == "run.cancel":
            self.cancels += 1
            if self.stop:
                self.stop.set()

    async def run(self, run: str, seconds: float, status: str) -> None:
        self.stop, self.full_speed = asyncio.Event(), False
        for msg in ({"type": "run.started", "run": run}, *({"type": "log", "level": "warn", "text": w} for w in self.warns),
                    {"type": "signal", "node": "scope", "t": 0, "v": 1},
                    {"type": "scene.patch", "entities": []}, {"type": "run.progress", "run": run, "fraction": 1}):
            self.sent.put_nowait(json.dumps(msg))
        if seconds:
            try:
                await asyncio.wait_for(self.stop.wait(), seconds)
                status = status if self.full_speed else "cancelled"
            except asyncio.TimeoutError:
                pass
        self.stop = None
        self.sent.put_nowait(json.dumps({"type": "run.finished", "run": run, "status": status}))


async def handshake_failure(log: str) -> str:
    """What the smoke test says of a station that sends this error, as a `log`, in its handshake."""
    station = FakeStation(0)
    for msg in ({"type": "hello", "protocol": "paperboat/0", "engine": "fake"}, {"type": "catalog", "blocks": []},
                {"type": "log", "level": "error", "text": log}, {"type": "graph.load", "graph": {"nodes": [], "edges": []}}):
        station.sent.put_nowait(json.dumps(msg))
    said = io.StringIO()
    with contextlib.redirect_stdout(said), contextlib.suppress(SystemExit):
        await handshake(station)
    return said.getvalue().strip()


def mesh_cases() -> list[tuple[str, dict[str, bytes], str | None]]:
    """Mesh files as a station may have them: the name, the folder's files, and why the window couldn't show it."""
    damaged, empty = mesh_check.DAMAGED, mesh_check.EMPTY
    corners = (0, 0, 0, 1, 0, 0, 0, 1, 0)
    stl = bytes(80) + struct.pack("<I", 1) + struct.pack("<12x9f2x", *corners)
    facet = b"facet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\n"
    text = b"solid s\n" + facet + b"endsolid s\n"
    obj = b"mtllib gone.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n"
    header = (b"ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\n"
              b"element face 1\nproperty list uchar int vertex_indices\nend_header\n")
    ply = header + b"0 0 0\n1 0 0\n0 1 0\n3 0 1 2\n"
    points = struct.pack("<9f", *corners)
    doc = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}],
           "meshes": [{"primitives": [{"attributes": {"POSITION": 0}}]}],
           "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"}],
           "bufferViews": [{"buffer": 0, "byteLength": 36}], "buffers": [{"byteLength": 36, "uri": "my%20points.bin"}]}
    gltf = json.dumps(doc).encode()
    del doc["buffers"][0]["uri"]
    body = json.dumps(doc).encode().ljust((len(json.dumps(doc)) + 3) // 4 * 4)
    glb = (struct.pack("<4sII I4s", b"glTF", 2, 28 + len(body) + 36, len(body), b"JSON") + body
           + struct.pack("<I4s", 36, b"BIN\0") + points)
    one = lambda name, data, why=None, **beside: (f"meshes/{name}", {f"meshes/{name}": data, **{
        f"meshes/{n.replace('_', ' ')}.bin": b for n, b in beside.items()}}, why)
    return [
        one("a.stl", stl), one("a.stl", text), one("a.stl", stl[:-7], damaged), one("a.stl", text[:60], damaged),
        one("a.stl", text.replace(b"vertex 1 0 0", b"vertex 1 0 x"), damaged), one("a.stl", b"nothing", damaged),
        one("a.stl", bytes(84), empty), one("a.stl", b"", "it is empty"),
        one("a.obj", obj), one("a.obj", obj.replace(b"v 0 1 0\n", b""), damaged), one("a.obj", obj[:-9], empty),
        one("a.obj", obj.replace(b"f 1 2 3", b"f -3//1 -2//1 -1//1")),
        one("a.ply", ply), one("a.ply", ply[:-12], damaged), one("a.ply", header[:40], damaged),
        one("a.ply", ply.replace(b"3 0 1 2", b"3 0 1 7"), damaged),
        one("a.gltf", gltf, my_points=points), one("a.gltf", gltf, "it needs my points.bin, which isn't there"),
        one("a.gltf", gltf, damaged, my_points=points[:-4]), one("a.gltf", gltf[:-40], damaged),
        one("a.glb", glb), one("a.glb", glb[:-8], damaged),
    ]


async def mesh_self_test() -> None:
    hello = {"files": True}
    for name, files, why in mesh_cases():
        scene = {"type": "scene", "entities": [{"id": "arm", "shape": "mesh", "src": name}]}
        said = io.StringIO()
        with contextlib.redirect_stdout(said), contextlib.suppress(SystemExit):
            await mesh_files(FakeStation(0, files=files), hello, [scene], set())
        expected = f"ok  mesh files: {name}" if why is None else f"FAIL: the file of the mesh arm, {name}: {why}"
        check(said.getvalue().strip() == expected, f"a mesh file should say {expected!r}, not {said.getvalue()!r}")


async def self_test() -> None:
    starter = {"nodes": [{"id": "scope", "type": "scope", "params": {}}], "edges": []}
    # a run over before its cancel: none is sent, so the next run ends on its own (#598)
    at_once = FakeStation(0)
    await starter_and_cancel(at_once, starter, {"scope"})
    check(at_once.cancels == 0, f"a run that had ended was cancelled {at_once.cancels} times")
    # one that is still going: cancelled, once
    going = FakeStation(5)
    await starter_and_cancel(going, starter, {"scope"})
    check(going.cancels == 1, f"a run under way was cancelled {going.cancels} times")
    # a starter that goes at the clock's speed (a Switch, a tunable variable) is asked for full speed: not waited for
    paced = FakeStation(0, paced=15)
    began = asyncio.get_running_loop().time()
    await starter_and_cancel(paced, starter, {"scope"})
    took = asyncio.get_running_loop().time() - began
    check(took < 10, f"a starter of 15 s at the clock's speed took {took:.0f} s")
    # and one that doesn't end says so, and how far it was
    global RUN_LIMIT
    limit, RUN_LIMIT, said = RUN_LIMIT, 0.0, io.StringIO()
    with contextlib.redirect_stdout(said), contextlib.suppress(SystemExit):
        await starter_and_cancel(FakeStation(0, paced=15, stuck=True), starter, {"scope"})
    RUN_LIMIT = limit
    check("didn't end in 0 s: it was at" in said.getvalue(), f"a starter that doesn't end: {said.getvalue()}")
    # what the first run warned is printed for `check` to say, each line once
    said = io.StringIO()
    with contextlib.redirect_stdout(said):
        await starter_and_cancel(FakeStation(0, warns=["D2 is open"] * 2), starter, {"scope"})
    check(said.getvalue().count("warn  D2 is open\n") == 1, f"a run that warns: {said.getvalue()}")
    # one whose main threw, or exited: the station's own words, without a backtrace (#607)
    said = await handshake_failure("the station didn't open: no calibration file")
    check(said == "FAIL: the station didn't open: no calibration file", f"a station whose main threw: {said}")
    said = await handshake_failure("the station's module stopped as it opened: error while executing at wasm backtrace:\n"
                                   "    0: 0x1f2 - main\n\nCaused by:\n    Exited with i32 exit status 3")
    check(said == "FAIL: the station's module stopped as it opened: Exited with i32 exit status 3",
          f"a station whose main exited: {said}")
    await mesh_self_test()
    print("self-test: ok")


if __name__ == "__main__":
    asyncio.run(main())
