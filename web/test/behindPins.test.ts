import assert from "node:assert/strict";
import { test } from "node:test";
import { onPins, realPinsNeed, runsOn, targetSays } from "../src/behindPins.ts";
import { fromGraph } from "../src/flow/flowGraph.ts";
import type { FlowNode } from "../src/flow/flowModel.ts";
import type { BlockDef, GraphNode, ObjectDef, ParamDef, Station, TargetDef } from "../src/protocol.ts";

const pin = (id: string, byDefault = ""): ParamDef => ({ id, type: "text", default: byDefault, pins: "digital" });
const block = (type: string, params: ParamDef[], ports: Pick<BlockDef, "inputs" | "outputs">): BlockDef => ({
  type,
  label: type,
  kind: "function",
  params,
  ...ports,
});
const PWM = block("pwm", [pin("pin", "D9")], {
  inputs: [{ id: "duty", type: "signal" }],
  outputs: [{ id: "out", type: "signal", stand_in: true }],
});
// a block of two pins joins by its first one
const ENCODER = block("encoder", [pin("a", "IN1"), pin("b", "IN2")], {
  inputs: [{ id: "speed", type: "signal", stand_in: true }],
  outputs: [{ id: "count", type: "signal" }],
});
const rig = (type: string, inputs: string[], outputs: string[]) =>
  block(type, [], {
    inputs: inputs.map((id) => ({ id, type: "signal" })),
    outputs: outputs.map((id) => ({ id, type: "signal" })),
  });
const RIGS = [
  rig("motor", ["D9"], ["A0"]),
  rig("plain", ["u"], ["y"]),
  rig("first", [], ["IN1"]),
  rig("second", [], ["IN2"]),
  block("stepped", [], { inputs: [{ id: "D9", type: "step" }], outputs: [] }),
];
const BLOCKS = [PWM, ENCODER, ...RIGS];
const OBJECTS = RIGS.map(
  (b): ObjectDef => ({ type: b.type, label: b.type, role: "body", props: [], links: [], block: b.type }),
);
const station = (...types: string[]): Station => ({ objects: types.map((type) => ({ id: type, type })) });
const flow = (...nodes: GraphNode[]) => fromGraph({ nodes, edges: [] }, BLOCKS).nodes;
const on = (nodes: FlowNode[], at: Station | null) => onPins(nodes, at, OBJECTS, BLOCKS);

test("there is a choice where a pin block stands on a station with a port of its pin, or called like a pin", () => {
  const pwm = flow({ id: "p", type: "pwm" });
  assert.equal(on(pwm, station("motor")), true);
  assert.equal(on(pwm, station("plain")), false);
  assert.equal(on(pwm, station()), false);
  assert.equal(on(pwm, null), false);
  assert.equal(on(pwm, station("stepped")), false, "a step port is no pin");
  // a flow without a pin block has nothing to do with pins
  assert.equal(on(flow(), station("motor")), false);
  assert.equal(on(flow({ id: "p", type: "pwm", commented: true }), station("motor")), false);
  // an object whose block is commented out is left alone, and so are its pins
  assert.equal(
    on(flow({ id: "p", type: "pwm" }, { id: "motor", type: "motor", commented: true }), station("motor")),
    false,
  );
  // a port of another name is a pin when a block is on it
  const encoder = flow({ id: "e", type: "encoder" });
  assert.equal(on(encoder, station("first")), true);
  assert.equal(on(encoder, station("second")), false);
});

test("the run controls say where the flow runs and what is behind its pins", () => {
  const uno = { id: "uno/r3", short: "Uno R3" } as TargetDef;
  assert.equal(targetSays({}, undefined), "Simulation");
  assert.equal(targetSays({ on: uno.id }, uno), "Uno R3 · Model");
  assert.equal(targetSays({ on: uno.id, behind: "real" }, uno), "Uno R3 · Real pins");
  assert.equal(targetSays({ on: "uno/r3", behind: "real" }, undefined), "uno/r3 · Real pins");
  assert.equal(realPinsNeed([uno]), "the Uno R3");
  assert.equal(realPinsNeed([uno, uno]), "a board");
});

test("another target starts with the model behind its pins and no port of the last one's", () => {
  const before = { on: "a", port: "/dev/x", behind: "real" as const, late: "stop" as const, keep: true, dt: 0.01 };
  assert.deepEqual(
    { ...before, ...runsOn("b") },
    { on: "b", port: undefined, behind: undefined, late: "stop", keep: true, dt: 0.01 },
  );
  assert.deepEqual(
    { ...before, ...runsOn("") },
    { on: undefined, port: undefined, behind: undefined, late: undefined, keep: undefined, dt: 0.01 },
  );
});
