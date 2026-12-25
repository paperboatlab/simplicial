// The PID's switch external_gains on the page: the inputs it adds, and a flow that doesn't use it saved as before.
import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph, toFlow } from "../src/flow/flowGraph.ts";
import { isBlock, portsOf, withoutLooseWires } from "../src/flow/flowModel.ts";
import type { BlockDef, Graph } from "../src/protocol.ts";

const gain = (id: string) => ({ id, type: "signal", if: "external_gains" });
const pid: BlockDef = {
  type: "pid",
  label: "PID",
  kind: "function",
  inputs: [{ id: "e", type: "signal" }, gain("kp"), gain("ki"), gain("kd")],
  outputs: [{ id: "u", type: "signal" }],
  params: [
    { id: "kp", type: "number", default: 1 },
    { id: "external_gains", type: "boolean", default: false },
  ],
  view: { compact: true, icon: { w: 1, h: 1, wide_if: "external_gains", g: [] } },
};
const one: BlockDef = { type: "one", label: "One", kind: "source", inputs: [], outputs: pid.outputs, params: [] };
const flow = (params: Graph["nodes"][number]["params"]): Graph => ({
  nodes: [
    { id: "a", type: "one", params: {}, pos: [0, 0] },
    { id: "c", type: "pid", params, pos: [200, 0] },
  ],
  edges: [
    { from: ["a", "u"], to: ["c", "e"] },
    { from: ["a", "u"], to: ["c", "kp"] },
  ],
});
const open = (params: Graph["nodes"][number]["params"]) => {
  const { nodes, edges } = fromGraph(flow(params), [pid, one]);
  const block = nodes.filter(isBlock).find((n) => n.id === "c")!;
  return { nodes, edges, inputs: portsOf(block).inputs.map((p) => p.id), wide: portsOf(block).view?.icon?.w };
};

test("a PID has its gains' inputs, and the wide plate for them, only with external_gains on", () => {
  const off = open({ kp: 2 });
  assert.deepEqual([off.inputs, off.wide], [["e"], 1]);
  const on = open({ kp: 2, external_gains: true });
  assert.deepEqual([on.inputs, on.wide], [["e", "kp", "ki", "kd"], 2]);
  // turned off, the wires to them go, and the error's stays
  assert.equal(withoutLooseWires(on.nodes, on.edges).length, 2);
  assert.deepEqual(
    withoutLooseWires(off.nodes, off.edges).map((e) => e.targetHandle),
    ["e"],
  );
});

test("a flow whose PID doesn't use the switch is saved without it, as before the PID had one", () => {
  const saved = (params: Graph["nodes"][number]["params"]) => {
    const { nodes, edges } = open(params);
    return toFlow(nodes, edges).nodes.find((n) => n.id === "c")!.params;
  };
  assert.deepEqual(saved({ kp: 2 }), { kp: 2 });
  assert.deepEqual(saved({ kp: 2, external_gains: false }), { kp: 2 });
  assert.deepEqual(saved({ kp: 2, external_gains: true }), { kp: 2, external_gains: true });
});

test("a switch that is on by default is saved when it is turned off", () => {
  const onByDefault: BlockDef = { ...pid, params: [{ id: "external_gains", type: "boolean", default: true }] };
  const { nodes, edges } = fromGraph(flow({ external_gains: false }), [onByDefault, one]);
  assert.deepEqual(toFlow(nodes, edges).nodes.find((n) => n.id === "c")!.params, { external_gains: false });
});
