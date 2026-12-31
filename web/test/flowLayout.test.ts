// Arrange on the Flow canvas (flow/flowLayout.ts): what a level shows, read for the kit's Arrange, and its answer put
// back on the nodes. The canvas's measuring is stood in for by the kit's own port places.
import assert from "node:assert/strict";
import { test } from "node:test";
import { arrangeFlow, PLATE_BORDER, placePorts, portOffset, sideLength, type Side } from "@paperboatlab/ui/canvas";
import {
  arranged,
  canArrangeFlow,
  clearWireBends,
  drawingOf,
  makeRoom,
  type Measured,
} from "../src/flow/flowLayout.ts";
import type { BlockData, FlowNode, Wire } from "../src/flow/flowModel.ts";
import { display, FRAME_W, HEAD, type GroupNode } from "../src/flow/groups.ts";

function block(
  id: string,
  inputs: string[] = ["in"],
  outputs: string[] = ["out"],
  at = { x: 900, y: 900 },
  data: Partial<BlockData> & { type?: string; parentId?: string } = {},
): FlowNode {
  const { type = "gain", parentId, ...rest } = data;
  const port = (name: string) => ({ id: name, type: "signal" });
  return {
    id,
    type: "block",
    ...(parentId ? { parentId } : {}),
    position: at,
    data: {
      def: {
        type,
        label: id,
        kind: "function",
        inputs: inputs.map(port),
        outputs: outputs.map(port),
        params: [],
        view: { compact: "k" },
      },
      params: {},
      ...rest,
    },
  } as FlowNode;
}
const sum = (id: string, inputs: string[], at = { x: 0, y: 0 }) => block(id, inputs, ["out"], at, { type: "sum" });

function group(id: string, kind: GroupNode["data"]["kind"], at = { x: 800, y: 700 }): GroupNode {
  return {
    id,
    type: "frame",
    position: at,
    data: { kind, label: id, collapsed: false, seconds: 0, reset: true, size: { w: 300, h: 200 } },
  } as GroupNode;
}

/** `source.port>target.port`. */
const wires = (...list: string[]): Wire[] =>
  list.map((text) => {
    const [[source, sourceHandle], [target, targetHandle]] = text.split(">").map((end) => end.split("."));
    return { id: text, source, sourceHandle, target, targetHandle, type: "wire", data: { type: "signal" } } as Wire;
  });

/** A plate as CompactBlock draws it: 64 wide, a port's wire at its edge, the name under it. A closed group as well. */
const measure =
  (nodes: readonly FlowNode[]): Measured =>
  (id) => {
    const n = nodes.find((n) => n.id === id);
    if (!n) return;
    const def = n.type === "block" ? n.data.def : (n.data as GroupNode["data"]).ports;
    if (!def) return;
    const sides = placePorts(def as BlockData["def"], n.type === "block" ? n.data.ports : undefined);
    const height = sideLength(Math.max(sides.left.length, sides.right.length), 54) + 2;
    const ports = (["left", "right", "top", "bottom"] as Side[]).flatMap((side) =>
      sides[side].map(({ port, dir }, i) => {
        const sideways = side === "left" || side === "right";
        const along = PLATE_BORDER + portOffset(sides[side].length, i, (sideways ? height : 64) - 2 * PLATE_BORDER);
        const x = sideways ? (side === "left" ? PLATE_BORDER : 64 - PLATE_BORDER) : along;
        const y = sideways ? along : side === "top" ? PLATE_BORDER : height - PLATE_BORDER;
        return { id: port.id, dir, side, x, y };
      }),
    );
    return { width: 64, height: height + 21, ports };
  };

const shown = (nodes: FlowNode[], edges: Wire[], level: string | null = null) =>
  display(nodes, edges, () => "signal", level);
const read = (nodes: FlowNode[], edges: Wire[], level: string | null = null) => {
  const at = shown(nodes, edges, level);
  return drawingOf(at, measure(at.nodes as FlowNode[]));
};
/** One press: the nodes after it. */
const press = (nodes: FlowNode[], edges: Wire[], level: string | null = null) => {
  const answer = arrangeFlow(read(nodes, edges, level));
  return answer ? arranged(nodes, answer) : nodes;
};
const by = (nodes: FlowNode[], id: string) => nodes.find((n) => n.id === id)!;
const data = (nodes: FlowNode[], id: string) => by(nodes, id).data as BlockData;

/** A control loop with what it measures fed back, drawn in no order. */
const loop = () => [
  block("set", [], ["out"], { x: 400, y: 260 }),
  sum("error", ["a", "b"], { x: 40, y: 0 }),
  block("control", ["in"], ["out"], { x: 640, y: 80 }),
  block("motor", ["in"], ["out"], { x: 40, y: 300 }),
  block("scope", ["in"], [], { x: 200, y: 40 }),
  block("sensor", ["in"], ["out"], { x: 700, y: 340 }),
];
const fed = () =>
  wires(
    "set.out>error.a",
    "error.out>control.in",
    "control.out>motor.in",
    "motor.out>scope.in",
    "motor.out>sensor.in",
    "sensor.out>error.b",
  );

test("a loop is saved on one line with its way back turned underneath, and a second press changes nothing", () => {
  const nodes = loop();
  const edges = fed();
  const before = structuredClone(nodes);
  const next = press(nodes, edges);
  assert.deepEqual(nodes, before, "the input was not mutated");
  const x = (id: string) => by(next, id).position.x;
  assert.ok(x("set") < x("error") && x("error") < x("control") && x("control") < x("motor") && x("motor") < x("scope"));
  assert.ok(by(next, "sensor").position.y > by(next, "motor").position.y);
  assert.equal(data(next, "sensor").mirror, true);
  assert.deepEqual(data(next, "sensor").ports, { left: ["out"], right: ["in"] });
  assert.deepEqual(data(next, "error").ports?.bottom, ["b"], "what is fed back enters its sum from below");
  assert.equal(data(next, "set").ports, undefined, "a block that was not turned keeps no sides of its own");
  assert.equal(press(next, edges), next);
  // only the drawing changes: what code is made from, the blocks and their settings, is as it was
  const made = (all: FlowNode[]) =>
    all.map(({ position: _, data, ...node }) => {
      const { ports: __, mirror: ___, ...rest } = data as BlockData;
      return { ...node, data: rest };
    });
  assert.deepEqual(made(next), made(before));
  assert.deepEqual(edges, fed());
});

test("a port a person moved stays, and a turned block's sides are its own", () => {
  const nodes = loop().map((n) =>
    n.id === "error" ? { ...n, data: { ...n.data, ports: { left: ["a"], top: ["b"], right: ["out"] } } } : n,
  ) as FlowNode[];
  const at = read(nodes, fed()).blocks;
  const error = at.find((b) => b.id === "error")!;
  assert.deepEqual([error.turns, error.movable], [false, []]);
  const next = press(nodes, fed());
  assert.deepEqual(data(next, "error").ports, { left: ["a"], top: ["b"], right: ["out"] });
});

test("a Note is told to Arrange as a note, and stays on its side of the flow; a block without ports is not a note", () => {
  const nodes = [
    block("set", [], ["out"], { x: 0, y: 0 }),
    block("motor", ["in"], ["out"], { x: 300, y: 400 }),
    block("note", [], [], { x: 0, y: -100 }, { type: "comment", params: { text: "Why" } }),
    block("told", [], [], { x: 300, y: 600 }, { type: "comment", params: { text: { var: "why" } } }),
    block("view", [], [], { x: 0, y: 500 }, { type: "view3d" }),
  ];
  const edges = wires("set.out>motor.in");
  assert.deepEqual(
    read(nodes, edges).blocks.map((b) => [b.id, b.note ?? false]),
    [
      ["set", false],
      ["motor", false],
      ["note", true],
      ["told", false],
      ["view", false],
    ],
  );
  const next = press(nodes, edges);
  const top = Math.min(...next.filter((n) => n.id === "set" || n.id === "motor").map((n) => n.position.y));
  assert.ok(by(next, "note").position.y + 77 <= top - 32, "a row gap over the flow");
  assert.equal(press(next, edges), next);
});

test("a frame's blocks are placed in it, under its head, and it stays as wide as its name needs", () => {
  const inside = { parentId: "frame" };
  const nodes = [
    group("frame", "visual", { x: 500, y: 0 }),
    block("a", ["in"], ["out"], { x: 100, y: 120 }, inside),
    block("b", ["in"], ["out"], { x: 10, y: 40 }, inside),
    block("c", ["in"], [], { x: 0, y: 500 }),
  ];
  const edges = wires("a.out>b.in", "b.out>c.in");
  const next = press(nodes, edges);
  const frame = by(next, "frame") as GroupNode;
  assert.ok(frame.data.size.w >= FRAME_W);
  for (const id of ["a", "b"]) {
    const { x, y } = by(next, id).position;
    assert.ok(x >= 24 && y >= HEAD && x + 64 <= frame.data.size.w && y + 77 <= frame.data.size.h, `${id} inside`);
  }
  assert.ok(by(next, "a").position.x < by(next, "b").position.x);
  assert.ok(by(next, "c").position.x >= frame.position.x + frame.data.size.w);
  assert.equal(press(next, edges), next);
});

test("only the level on screen is arranged: a closed group is one block, what is in it stays", () => {
  const nodes = [
    block("before", [], ["out"], { x: 600, y: 0 }),
    group("one", "subsystem", { x: 0, y: 0 }),
    block("a", ["in"], ["out"], { x: 300, y: 0 }, { parentId: "one" }),
    block("b", ["in"], ["out"], { x: 0, y: 200 }, { parentId: "one" }),
    block("after", ["in"], [], { x: 300, y: 300 }),
  ];
  const edges = wires("before.out>a.in", "a.out>b.in", "b.out>after.in");
  const top = press(nodes, edges);
  assert.ok(by(top, "before").position.x < by(top, "one").position.x);
  assert.ok(by(top, "one").position.x < by(top, "after").position.x);
  for (const id of ["a", "b"]) assert.equal(by(top, id), by(nodes, id));

  // inside: the In and Out drawn for the wires from outside aren't read, and nothing outside moves
  const drawing = read(nodes, edges, "one");
  assert.deepEqual(drawing.blocks.map((b) => b.id).sort(), ["a", "b"]);
  const inner = press(nodes, edges, "one");
  assert.ok(by(inner, "a").position.x < by(inner, "b").position.x);
  for (const id of ["before", "one", "after"]) assert.equal(by(inner, id), by(nodes, id));
  assert.equal(press(inner, edges, "one"), inner);
});

test("empty levels are no-ops", () => {
  const nodes = [group("empty", "subsystem")];
  assert.equal(canArrangeFlow(nodes, "empty"), false);
  assert.equal(press(nodes, [], "empty"), nodes);
});

test("arranging drops the bends of the wires on screen, for they were dragged for the blocks' old places", () => {
  const points: [number, number][] = [
    [10, 10],
    [20, 20],
  ];
  const edges = wires("a.out>b.in", "b.out>c.in").map((e) => ({ ...e, data: { type: "signal", points } }));
  const next = clearWireBends(edges, new Set(["b.out>c.in"]));
  assert.notEqual(next, edges, "a changed list is a new array");
  assert.deepEqual(next[1].data, { type: "signal" }, "the wire routes itself again");
  assert.equal(next[0], edges[0], "a wire that is not on screen keeps its bends");
  assert.deepEqual(edges[1].data.points, points, "the input was not mutated");
  const plain = wires("a.out>b.in");
  assert.equal(clearWireBends(plain, new Set(["a.out>b.in"])), plain, "nothing to drop returns the same list");
});

const sized = (id: string, at: { x: number; y: number }, width = 120, height = 80): FlowNode => ({
  ...block(id, ["in"], ["out"], at),
  measured: { width, height },
});

test("makeRoom: a block unfolded in place pushes what it grew over, keeps the rest", () => {
  const nodes = [
    sized("self", { x: 100, y: 100 }, 64, 56),
    sized("right", { x: 200, y: 100 }), // in its rows: moves right
    sized("far", { x: 400, y: 120 }), // also in its rows: moves with it
    sized("below", { x: 120, y: 200 }), // in its columns: moves down
    sized("above", { x: 100, y: 20 }), // in its columns, above: moves up
    sized("away", { x: 600, y: 600 }), // nowhere near: stays
  ];
  const out = makeRoom(nodes, "self", { x: 100, y: 100, w: 64, h: 56 }, { x: 100, y: 72, w: 176, h: 140 });
  const at = (id: string) => out.find((n) => n.id === id)!.position;
  assert.deepEqual(at("right"), { x: 312, y: 100 });
  assert.deepEqual(at("far"), { x: 512, y: 120 });
  assert.deepEqual(at("below"), { x: 120, y: 256 });
  assert.deepEqual(at("above"), { x: 100, y: -8 });
  assert.deepEqual(at("away"), { x: 600, y: 600 });
  assert.equal(makeRoom(nodes, "self", { x: 0, y: 0, w: 9, h: 9 }, { x: 0, y: 0, w: 9, h: 9 }), nodes);
});
