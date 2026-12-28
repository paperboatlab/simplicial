import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph } from "../src/flow/flowGraph.ts";
import { isStandIn, onlySimulated } from "../src/flow/standIns.ts";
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
