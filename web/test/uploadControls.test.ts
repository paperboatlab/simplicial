// What an Upload asks to confirm: a line for each control of the Board, at where it stands.
import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph } from "../src/flow/flowGraph.ts";
import { makeNode } from "../src/flow/flowModel.ts";
import type { BlockDef, ParamValue } from "../src/protocol.ts";
import { controlsOf, held } from "../src/uploadControls.ts";

const block = (type: string, params: BlockDef["params"]): BlockDef => ({
  type,
  label: type,
  kind: "monitor",
  instrument: type,
  inputs: [],
  outputs: [{ id: "y", type: "signal" }],
  params,
});
const slider = block("slider", [
  { id: "from", type: "number", default: 0 },
  { id: "to", type: "number", default: 10 },
  { id: "step", type: "text", default: "" },
  { id: "initial", type: "number", default: 0 },
  { id: "unit", type: "text", default: "" },
]);
const flip = block("switch", [
  { id: "mode", type: "enum", default: "toggle", options: ["toggle", "momentary"] },
  { id: "initial", type: "boolean", default: true },
]);
const choice = block("choice", [
  { id: "initial", type: "number", default: 0 },
  { id: "options", type: "text", default: "Negroni, Spritz" },
]);
const flow = { variables: [{ name: "top", value: 4 }], varValues: {} };
const at = (def: BlockDef, id: string, params: Record<string, ParamValue> = {}) => makeNode(def, id, 0, 0, params);

test("each control has a line at where the flow starts it; a momentary Switch has none", () => {
  const nodes = [
    at(slider, "speed", { to: { var: "top" }, step: "0.5", initial: 9, unit: "rad/s" }),
    at(flip, "valve"),
    at(flip, "horn", { mode: "momentary" }),
    at(choice, "gear", { initial: 7 }),
  ];
  assert.deepEqual(controlsOf(nodes, {}, flow), [
    { name: "speed", kind: "number", from: 0, to: 4, step: 0.5, unit: "rad/s", value: 4 },
    { name: "valve", kind: "switch", value: 1 },
    { name: "gear", kind: "choice", options: ["Negroni", "Spritz"], value: 1 },
  ]);
});

test("a control's line is at what a run sent for it, held to the range it has now", () => {
  const nodes = [at(slider, "speed"), at(flip, "valve"), at(choice, "gear")];
  const values = (shown: Record<string, number>, of = nodes) => controlsOf(of, shown, flow).map((c) => c.value);
  assert.deepEqual(values({ speed: 7, valve: 0, gear: 1 }), [7, 0, 1]);
  // the range edited since the run left 7
  assert.deepEqual(values({ speed: 7 }, [at(slider, "speed", { to: 5 })]), [5]);
});

test("a start the page can't read is left to the flow; a block commented out has no line", () => {
  const off = at(flip, "off");
  const nodes = [
    at(slider, "speed", { initial: { expr: "2 * pi" } }),
    { ...off, data: { ...off.data, commented: true } },
  ];
  const lines = controlsOf(nodes, {}, flow);
  assert.equal(lines.length, 1);
  assert.equal(lines[0].value, undefined);
});

test("a value is held to the range and the step, where the page knows the range", () => {
  assert.equal(held(7.3, 0, 10, 0.5), 7.5);
  assert.equal(held(99, 0, 10, undefined), 10);
  assert.equal(held(99, undefined, 10, 0.5), 99);
});

test("a control in a subsystem starts where its parameters say", () => {
  const { nodes } = fromGraph(
    {
      nodes: [{ id: "speed", type: "slider", params: { to: { var: "rated" }, initial: { var: "home" } }, pos: [0, 0] }],
      edges: [],
      groups: [
        {
          id: "motor",
          kind: "subsystem",
          nodes: ["speed"],
          mask: [
            { name: "rated", type: "number", value: 1500 },
            { name: "home", type: "number", value: 300 },
          ],
          values: { rated: 2000 },
        },
      ],
    },
    [slider],
  );
  assert.deepEqual(controlsOf(nodes, {}, flow), [
    { name: "speed", kind: "number", from: 0, to: 2000, step: undefined, unit: "", value: 300 },
  ]);
});
