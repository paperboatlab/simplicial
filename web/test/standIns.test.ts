import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph } from "../src/flow/flowGraph.ts";
import { isStandIn, modelWires, onlySimulated } from "../src/flow/standIns.ts";
import type { BlockDef, Graph, PortDef } from "../src/protocol.ts";

const signal = (id: string, standIn = false): PortDef => ({ id, type: "signal", ...(standIn && { stand_in: true }) });
const block = (type: string, inputs: PortDef[], outputs: PortDef[]): BlockDef => ({
  type,
  label: type,
  kind: "function",
  inputs,
  outputs,
  params: [],
});
// a knob on a pin with a step for its stand-in, a motor driver whose stand-in gives the signal to a model of the motor,
// and the encoder on that motor, which takes the model's speed in a simulation
const DEFS = [
  block("step", [], [signal("y")]),
  block("knob", [signal("sim", true)], [signal("y")]),
  block("gain", [signal("u")], [signal("y")]),
  block("pwm", [signal("u")], [signal("sim", true)]),
  block("motor", [signal("u")], [signal("y")]),
  block("encoder", [signal("sim", true)], [signal("speed")]),
  block("scope", [signal("a"), signal("b")], []),
];
type Edge = Graph["edges"][number];
const wire = (from: string, to: string): Edge => {
  const [a, ap] = from.split("."),
    [b, bp] = to.split(".");
  return { from: [a, ap], to: [b, bp] };
};
const flow = (extra: Edge[] = [], nodes: Partial<Graph["nodes"][number]>[] = [], groups?: Graph["groups"]) => {
  const ids = ["step", "knob", "gain", "pwm", "motor", "encoder", "scope"];
  return fromGraph(
    {
      nodes: ids.map((id) => ({ id, type: id, ...nodes.find((n) => n.id === id) })),
      edges: [
        wire("step.y", "knob.sim"),
        wire("knob.y", "gain.u"),
        wire("gain.y", "pwm.u"),
        wire("pwm.sim", "motor.u"),
        wire("motor.y", "encoder.sim"),
        wire("gain.y", "scope.a"),
        wire("encoder.speed", "scope.b"),
        ...extra,
      ],
      ...(groups && { groups }),
    },
    DEFS,
  );
};
const left = ({ nodes, edges }: ReturnType<typeof flow>) => [...onlySimulated(nodes, edges)].sort();

test("the blocks that only feed stand-ins are left out, and no block for hardware", () => {
  assert.deepEqual(left(flow()), ["motor", "step"]);
});

test("a model that a Scope reads as well stays, and so does one nothing reads", () => {
  const { nodes, edges } = flow();
  const scoped = edges.map((e) => (e.source === "encoder" ? { ...e, source: "motor", sourceHandle: "y" } : e));
  assert.deepEqual([...onlySimulated(nodes, scoped)], ["step"]);
  assert.deepEqual(
    [
      ...onlySimulated(
        nodes,
        edges.filter((e) => e.source !== "motor"),
      ),
    ].sort(),
    ["step"],
    "a model with no wire from it",
  );
});

test("a flow with no wire into a stand-in input keeps everything", () => {
  const { nodes, edges } = flow();
  assert.deepEqual(
    [
      ...onlySimulated(
        nodes,
        edges.filter((e) => !["knob", "encoder"].includes(e.target)),
      ),
    ],
    [],
  );
});

test("a bypassed block passes on what stands in, and a commented out one passes nothing", () => {
  const through = fromGraph(
    {
      nodes: [
        { id: "step", type: "step" },
        { id: "g", type: "gain", commented: true, comment_mode: "through" },
        { id: "knob", type: "knob" },
        { id: "scope", type: "scope" },
      ],
      edges: [wire("step.y", "g.u"), wire("g.y", "knob.sim"), wire("knob.y", "scope.a")],
    },
    DEFS,
  );
  assert.deepEqual(left(through), ["step"]);
  const out = fromGraph(
    {
      nodes: [
        { id: "step", type: "step" },
        { id: "g", type: "gain", commented: true },
        { id: "knob", type: "knob" },
      ],
      edges: [wire("step.y", "g.u"), wire("g.y", "knob.sim")],
    },
    DEFS,
  );
  assert.deepEqual(left(out), []);
});

test("a closed subsystem with only such blocks inside is left out with them", () => {
  const grouped = flow([], [], [{ id: "plant", kind: "subsystem", nodes: ["motor"] }]);
  assert.deepEqual(left(grouped), ["motor", "plant", "step"]);
});

test("a wire at a stand-in, either way round, is one", () => {
  const { nodes, edges } = flow();
  const defOf = (id: string) => DEFS.find((d) => d.type === id && nodes.some((n) => n.id === id));
  assert.deepEqual(
    edges.filter((e) => isStandIn(e, defOf)).map((e) => `${e.source}>${e.target}`),
    ["step>knob", "pwm>motor", "motor>encoder"],
  );
});

const MONITOR: BlockDef = { ...block("scope", [signal("a"), signal("b"), signal("c")], []), kind: "monitor" };

test("a station's block with pins stays, and what only its model has is left out around it", () => {
  const rig: BlockDef = {
    ...block(
      "rig",
      [{ ...signal("D9"), pin: "pwm_out" }, signal("load")],
      [{ ...signal("A0"), pin: "analog_in" }, signal("speed")],
    ),
    linked: true,
  };
  const defs = [rig, MONITOR, ...DEFS.filter((d) => d.type === "step" || d.type === "gain")];
  const { nodes, edges } = fromGraph(
    {
      nodes: [
        { id: "rig", type: "rig" },
        { id: "want", type: "step" },
        { id: "control", type: "gain" },
        { id: "push", type: "step" },
        { id: "half", type: "gain" },
        { id: "scope", type: "scope" },
        { id: "shaft", type: "scope" },
      ],
      edges: [
        wire("want.y", "control.u"),
        wire("control.y", "rig.D9"),
        wire("push.y", "rig.load"),
        wire("rig.speed", "half.u"),
        wire("half.y", "scope.b"),
        wire("rig.A0", "scope.a"),
        wire("rig.speed", "scope.c"),
        wire("rig.speed", "shaft.a"),
        wire("half.y", "shaft.b"),
      ],
    },
    defs,
  );
  // the Scope that reads a pin too stays; the one that reads only the model is left out
  assert.deepEqual([...onlySimulated(nodes, edges)].sort(), ["half", "push", "shaft"]);
  const ends = (ids: ReadonlySet<string>) =>
    edges.filter((e) => ids.has(e.id)).map((e) => `${e.source}.${e.sourceHandle}>${e.target}.${e.targetHandle}`);
  assert.deepEqual(ends(modelWires(nodes, edges)), [
    "push.y>rig.load",
    "rig.speed>half.u",
    "rig.speed>scope.c",
    "rig.speed>shaft.a",
  ]);
});

test("a station's block with no pins is left out of a flow that has a block for hardware", () => {
  const motor: BlockDef = { ...block("motor", [signal("u")], [signal("y")]), linked: true };
  const { nodes, edges } = fromGraph(
    {
      nodes: ["pwm", "motor", "scope"].map((id) => ({ id, type: id })),
      edges: [wire("motor.y", "scope.a")],
    },
    [motor, MONITOR, ...DEFS.filter((d) => d.type === "pwm")],
  );
  // and with it the Scope that reads nothing else
  assert.deepEqual([...onlySimulated(nodes, edges)].sort(), ["motor", "scope"]);
  assert.deepEqual([...modelWires(nodes, edges)], []);
});
