// Settings that hold a matrix were text before. A saved flow's text variable that only such settings read, its text a
// matrix, is a matrix variable as the flow opens, and the next save writes it so (flow/replaced.ts, as the engine
// reads it).
import assert from "node:assert/strict";
import { test } from "node:test";
import { ordinaryDocument } from "../src/flow/liveGraph.ts";
import { asMatrices, matrixNames, withMatrices } from "../src/flow/replaced.ts";
import type { BlockDef, Graph, ObjectDef, ParamDef, ParamValue, StationFlow, Variables } from "../src/protocol.ts";

const block = (type: string, ...params: ParamDef[]): BlockDef => ({
  type,
  label: type,
  kind: "function",
  inputs: [],
  outputs: [],
  params,
});
const setting = (id: string, type: "matrix" | "text" | "variable"): ParamDef => ({ id, type, default: "" });
const blocks = [
  block("control/lqr", setting("A", "matrix"), setting("Q", "matrix")),
  block("label", setting("value", "text")),
  block("variable", setting("name", "variable")),
];
const objects: ObjectDef[] = [
  { type: "sign", label: "Sign", role: "body", props: [setting("caption", "text")], links: [] },
];

const node = (id: string, type: string, params: Record<string, ParamValue>) => ({ id, type, params });
const bound = (id: string, name: string, type = "control/lqr") => node(id, type, { A: { var: name } });
const text = (name: string, value = "1 2; 3 4") => ({ name, type: "text" as const, value });
const names = (graph: Graph, variables: Variables, station = { objects: [] as never[] }) =>
  matrixNames(variables, graph, station, blocks, objects);

test("a text variable a matrix setting reads is a matrix, if its text is one and nothing else reads it", () => {
  const variables = [
    text("A"),
    text("rows", "[[1, 2], [3, 4]]"),
    text("word", "fast"),
    text("ragged", "1 2; 3"),
    text("shown"),
    text("named"),
    text("sign"),
    text("free"),
    { name: "M", type: "matrix" as const, value: "1" },
  ];
  const graph: Graph = {
    nodes: [
      ...["A", "rows", "word", "ragged", "shown", "named", "sign", "M"].map((n) => bound(`lqr-${n}`, n)),
      node("l", "label", { value: { var: "shown" } }),
      node("v", "variable", { name: "named" }),
    ],
    edges: [],
  };
  const station = { objects: [{ id: "s", type: "sign", props: { caption: { var: "sign" } } }] as never[] };
  assert.deepEqual(names(graph, variables, station), ["A", "rows"]);
  const read = asMatrices(variables, ["A", "rows"]);
  assert.deepEqual(
    read.slice(0, 3).map((v) => [v.name, v.type, v.value]),
    [
      ["A", "matrix", "1 2; 3 4"],
      ["rows", "matrix", "[[1, 2], [3, 4]]"],
      ["word", "text", "fast"],
    ],
  );
  assert.equal(asMatrices(variables, []), variables);
});

test("a variable a group hands to a matrix setting is read through the group", () => {
  const graph: Graph = {
    nodes: [bound("lqr-1", "model")],
    edges: [],
    groups: [
      {
        id: "g",
        label: "g",
        kind: "subsystem",
        nodes: ["lqr-1"],
        mask: [{ name: "model", type: "text", value: "" }],
        values: { model: { var: "A" } },
      },
    ],
  };
  assert.deepEqual(names(graph, [text("A")]), ["A"]);
});

test("the next save writes it as a matrix, the flow's own variable and the station's", () => {
  const flow: Graph = { nodes: [bound("lqr-1", "A"), node("lqr-2", "control/lqr", { Q: { var: "S" } })], edges: [] };
  const file = {
    paperboat: 1,
    station: { name: "scratchpad" },
    flow,
    variables: [text("A")],
    overrides: { variables: { S: "5 6" } },
  } as StationFlow;
  const read = withMatrices(file, ["A", "S"]);
  assert.deepEqual(read.variables, [{ name: "A", type: "matrix", value: "1 2; 3 4" }]);
  assert.deepEqual(read.overrides, { variables: { S: { value: "5 6", type: "matrix" } } });
  const moved = {
    ...read,
    flow: { ...flow, nodes: flow.nodes.map((n) => ({ ...n, pos: [40, 0] as [number, number] })) },
  };
  const saved = ordinaryDocument(read, read, moved);
  assert.deepEqual(saved.variables, read.variables);
  assert.deepEqual(saved.overrides, read.overrides);
  assert.equal(withMatrices(file, []), file);
  // a station's variable the file doesn't change yet
  assert.deepEqual(withMatrices({ ...file, overrides: undefined }, ["S"]).overrides, {
    variables: { S: { type: "matrix" } },
  });
});
