// Constant, one block for a number, a matrix, a text and a boolean: what was saved with the blocks it took over is read
// as it (flow/replaced.ts), its Type changes with the value kept where it can be (flow/forms.ts), and quick add has the
// four names (searchItems.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import { indexRows, searchRows } from "@paperboatlab/ui";
import { fromGraph, toFlow, withBlock } from "../src/flow/flowGraph.ts";
import { isBlock, resolveBlocks } from "../src/flow/flowModel.ts";
import { hasOwnParams, raggedRow, toForm } from "../src/flow/forms.ts";
import { applyEdit, ordinaryDocument, type LiveDocument } from "../src/flow/liveGraph.ts";
import { readReplaced } from "../src/flow/replaced.ts";
import type { BlockDef, Graph, ParamDef, ParamValue, StationFlow, Variables } from "../src/protocol.ts";
import { blockItems, searchItems, withNumber } from "../src/searchItems.ts";

const y = [{ id: "y", type: "signal" }];
const form = (name: string, value: ParamDef) => ({ name, inputs: [], outputs: y, params: [value] });
const constant = {
  type: "constant",
  label: "Constant",
  kind: "source",
  group: "base",
  inputs: [],
  outputs: y,
  params: [{ id: "form", type: "enum", default: "number", options: ["number", "matrix", "text", "boolean"] }],
  forms: [
    form("number", { id: "value", type: "number", default: 1 }),
    form("matrix", { id: "value", type: "matrix", default: "1 0; 0 1" }),
    form("text", { id: "value", type: "text", default: "hello" }),
    form("boolean", { id: "value", type: "boolean", default: true }),
  ],
  replaces: [
    { type: "boolean", form: "boolean" },
    { type: "text", form: "text" },
    { type: "matrix_constant", form: "matrix", params: { values: "value" } },
  ],
} as BlockDef;
const plain = (type: string): BlockDef => ({
  type,
  label: type,
  kind: "function",
  inputs: [{ id: "in", type: "signal" }],
  outputs: [],
  params: [],
});
const blocks = [constant, plain("display")];

const node = (id: string, type: string, params?: Record<string, ParamValue>) => ({
  id,
  type,
  pos: [0, 0] as [number, number],
  ...(params ? { params } : {}),
});
const old: Graph = {
  nodes: [
    node("n", "constant", { value: 5 }),
    node("m", "matrix_constant", { values: "1 2; 3 4" }),
    node("bound", "matrix_constant", { values: { var: "A" } }),
    node("t", "text", { value: "ready" }),
    node("b", "boolean", { value: false }),
    node("bare", "matrix_constant"),
    node("d", "display"),
  ],
  edges: [{ from: ["m", "y"], to: ["d", "in"] }],
};
const paramsOf = (g: { nodes: { id: string; type: string; params?: Record<string, ParamValue> }[] }) =>
  Object.fromEntries(g.nodes.map((n) => [n.id, [n.type, n.params]]));

test("a flow saved with Boolean, Text and Matrix opens as Constants, with their values and wires", () => {
  const { nodes, edges } = fromGraph(old, blocks);
  assert.deepEqual(paramsOf(toFlow(nodes, edges)), {
    n: ["constant", { form: "number", value: 5 }],
    m: ["constant", { form: "matrix", value: "1 2; 3 4" }],
    bound: ["constant", { form: "matrix", value: { var: "A" } }],
    t: ["constant", { form: "text", value: "ready" }],
    b: ["constant", { form: "boolean", value: false }],
    bare: ["constant", { form: "matrix", value: "1 0; 0 1" }],
    d: ["display", {}],
  });
  assert.ok(nodes.every((n) => isBlock(n) && !n.data.missing));
  assert.equal(edges.length, 1);
});

test("a block a station has by an old name is that block; a graph with nothing old is left as it is", () => {
  const own = [...blocks, plain("text")];
  assert.deepEqual(paramsOf(readReplaced(old, own)).t, ["text", { value: "ready" }]);
  assert.equal(paramsOf(readReplaced(old, own)).b[0], "constant");
  const now: Graph = { nodes: [node("n", "constant", { form: "text", value: "x" }), node("z", "nowhere")], edges: [] };
  assert.equal(readReplaced(now, blocks), now);
});

test("old blocks on a canvas without their toolkit become Constants when the catalog has it", () => {
  const { nodes, edges } = fromGraph(old, [plain("display")]);
  assert.ok(isBlock(nodes[1]) && nodes[1].data.missing);
  const back = resolveBlocks(nodes, edges, blocks);
  assert.deepEqual(paramsOf(toFlow(back, edges)).m, ["constant", { form: "matrix", value: "1 2; 3 4" }]);
  assert.ok(back.every((n) => isBlock(n) && !n.data.missing));
});

test("an old flow opened isn't changed by it; an edit saves it in the new form", () => {
  const file = { paperboat: 1, station: { name: "scratchpad" }, flow: readReplaced(old, blocks) } as StationFlow;
  const { nodes, edges } = fromGraph(old, blocks);
  const view = { ...file, flow: toFlow(nodes, edges) };
  assert.deepEqual(ordinaryDocument(file, view, view), file);
  const moved = {
    ...view,
    flow: { ...view.flow, nodes: view.flow.nodes.map((n) => (n.id === "d" ? { ...n, pos: [40, 0] as never } : n)) },
  };
  const saved = paramsOf(ordinaryDocument(file, view, moved).flow);
  assert.deepEqual(saved.m, ["constant", { form: "matrix", value: "1 2; 3 4" }]);
  assert.deepEqual(saved.n, ["constant", { value: 5 }]); // what was a Constant keeps the defaults it left out
});

test("in a shared flow an edit writes the old block it touches in the new form, and no other", () => {
  const { nodes, edges } = fromGraph(old, blocks);
  const doc: LiveDocument = { flow: old, variables: [], board: undefined };
  const before = { ...doc, flow: toFlow(nodes, edges) };
  const set = (id: string, value: ParamValue) => ({
    ...before,
    flow: {
      ...before.flow,
      nodes: before.flow.nodes.map((n) => (n.id === id ? { ...n, params: { ...n.params, value } } : n)),
    },
  });
  const after = applyEdit({ before, after: set("m", "9") }, doc, false);
  assert.deepEqual(paramsOf(after.flow).m, ["constant", { form: "matrix", value: "9" }]);
  assert.deepEqual(paramsOf(after.flow).t, ["text", { value: "ready" }]);
  // the other window reads it as this one shows it
  assert.deepEqual(paramsOf(readReplaced(after.flow, blocks)).m, ["constant", { form: "matrix", value: "9" }]);
});

const variables: Variables = [
  { name: "k", type: "number", value: 2 },
  { name: "A", type: "matrix", value: "1 2" },
  { name: "who", type: "text", value: "x" },
];
const to = (from: string, value: ParamValue, name: string) =>
  toForm(constant, { form: from, value }, name, variables).value;

test("a Constant's value stays when its Type changes, where the new type can read it", () => {
  assert.ok(hasOwnParams(constant) && !hasOwnParams(plain("display")));
  const cases: [from: string, value: ParamValue, to: string, is: ParamValue][] = [
    ["number", 5, "text", "5"],
    ["number", -0.25, "matrix", "-0.25"],
    ["number", 5, "boolean", true],
    ["number", 0, "boolean", false],
    ["matrix", "7", "number", 7],
    ["matrix", "[7]", "number", 7],
    ["matrix", "1 2; 3 4", "number", 1],
    ["matrix", "1 2; 3 4", "text", "1 2; 3 4"],
    ["matrix", "0", "boolean", false],
    ["text", "12.5", "number", 12.5],
    ["text", "ready", "number", 1],
    ["text", "", "number", 1],
    ["text", "1 2; 3 4", "matrix", "1 2; 3 4"],
    ["text", "ready", "matrix", "1 0; 0 1"],
    ["text", "off", "boolean", false],
    ["text", "ready", "boolean", true],
    ["boolean", true, "number", 1],
    ["boolean", false, "text", "off"],
    ["boolean", false, "matrix", "0"],
    // a variable stays where its type fits, a formula is a number's
    ["number", { var: "k" }, "number", { var: "k" }],
    ["number", { var: "k" }, "matrix", "1 0; 0 1"],
    ["matrix", { var: "A" }, "text", "hello"],
    ["number", { expr: "2*k" }, "text", "hello"],
    ["number", { var: "gone" }, "text", "hello"],
  ];
  for (const [from, value, name, is] of cases)
    assert.deepEqual(to(from, value, name), is, `${JSON.stringify(value)} as ${name}`);
  assert.deepEqual(toForm(constant, { value: 5 }, "text", []), { form: "text", value: "5" }); // a file without its form
  assert.deepEqual(toForm(constant, { form: "text", value: "a", note: 1 }, "number", []), {
    note: 1,
    form: "number",
    value: 1,
  });
});

test("quick add has a row for each kind of Constant, and one for a number typed", () => {
  const placed: unknown[] = [];
  const o = { place: (b: BlockDef, params?: Record<string, ParamValue>) => void placed.push([b.type, params]) };
  const rows = blockItems(blocks, o);
  assert.deepEqual(
    rows.map((r) => [r.id, r.label, r.detail, r.group]),
    [
      ["b:constant.number", "Number", "Constant", "base"],
      ["b:constant.matrix", "Matrix", "Constant", "base"],
      ["b:constant.text", "Text", "Constant", "base"],
      ["b:constant.boolean", "Boolean", "Constant", "base"],
      ["b:display", "display", undefined, "Blocks"],
    ],
  );
  const none = () => {};
  const all = searchItems({
    ...{ commands: [], blocks: rows, stations: [], url: "", openStation: none },
    ...{ variables: [], varValues: {}, showVariables: none },
  });
  assert.equal(all[1].detail, "Constant");
  for (const r of rows.slice(0, 4)) r.run?.();
  const quick = blockItems(blocks, o);
  const [number] = quick;
  const typed = ["5", " -0.5 ", "−2", "1e3", ".5", "9.80665"].map((q) => withNumber(quick, q, blocks, o)[0]);
  assert.deepEqual(
    typed.map((r) => r.label),
    ["Number 5", "Number −0.5", "Number −2", "Number 1e3", "Number .5", "Number 9.80665"],
  );
  for (const r of typed) r.run?.();
  assert.deepEqual(placed, [
    ...["number", "matrix", "text", "boolean"].map((f) => ["constant", { form: f }]),
    ...[5, -0.5, -2, 1000, 0.5, 9.80665].map((value) => ["constant", { form: "number", value }]),
  ]);
  for (const q of ["", "sum", "5 a", "1/s", "1e999", "-"]) assert.equal(withNumber(quick, q, blocks, o)[0], number, q);
  const without = blockItems([plain("display")], o); // a station without base
  assert.equal(withNumber(without, "5", [plain("display")], o), without);
  const [[n]] = [withBlock([], constant, { x: 0, y: 0 }, null, false, { form: "text" })];
  assert.deepEqual(isBlock(n[0]) && n[0].data.params, { form: "text", value: "hello" });
});

test("a number typed in quick add comes first, before the blocks whose names have its digits", () => {
  const named = (type: string, label: string, description = "") => ({ ...plain(type), label, description });
  const all = [
    constant,
    named("view3d", "3D view"),
    named("atan2", "Atan2"),
    named("mean", "Mean of 5", "The mean of the last 12 samples: 0.2 s of them at 60 Hz."),
  ];
  const o = { place: () => {} };
  const first = (q: string) => {
    const items = withNumber(blockItems(all, o), q, all, o);
    const rows = items.map((it) => ({ id: it.id, name: it.label, alias: it.alias, description: it.description }));
    return searchRows(indexRows(rows), q)[0]?.row.name;
  };
  for (const q of ["3", "3.5", "2", "0.2", "5", "12", "-2", "1e3", "3.14159265358979323846264338"])
    assert.equal(first(q), `Number ${q.replace("-", "−")}`);
  assert.equal(first("3d"), "3D view");
  assert.equal(first("atan2"), "Atan2");
});

test("a matrix with a row of another length is said on its card, the rows counted from 1", () => {
  assert.equal(raggedRow("1 2; 3"), "row 2 has 1 column, expected 2");
  assert.equal(raggedRow("[[1, 0], [0, 1], [1, 2, 3]]"), "row 3 has 3 columns, expected 2");
  assert.equal(raggedRow("1 0; 0 1"), "");
  assert.equal(raggedRow("1 x"), ""); // another fault: the run says it
  assert.equal(raggedRow({ var: "M" }), "");
});
