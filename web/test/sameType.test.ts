// Two toolkits with a block of one type, as opencv's and meshop's "save" and "stats": the station offers each under a
// type of its own, and what was saved with either is read as the block its wires and settings are of (flow/replaced.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph, toFlow } from "../src/flow/flowGraph.ts";
import { resolveBlocks } from "../src/flow/flowModel.ts";
import { readReplaced } from "../src/flow/replaced.ts";
import type { BlockDef, Graph, GraphNode, ParamValue, Replaced } from "../src/protocol.ts";

const block = (type: string, was: string, inputs: string[], outputs: string[], params: string[] = []): BlockDef => ({
  type,
  label: type,
  kind: "function",
  inputs: inputs.map((id) => ({ id, type: "signal" })),
  outputs: outputs.map((id) => ({ id, type: "signal" })),
  params: params.map((id) => ({ id, type: "text", default: "" })),
  replaces: [{ type: was, form: "" } satisfies Replaced],
});
// as the engine sends them with both toolkits, meshop's first
const both = [
  block("meshop_save", "save", ["mesh"], ["saved", "path"], ["file"]),
  block("meshop_stats", "stats", ["mesh"], ["vertices"]),
  block("opencv_save", "save", ["image"], ["image", "saved", "path"], ["file", "format"]),
  block("opencv_stats", "stats", ["image"], ["mean"]),
];
// and with opencv alone: its own type, which also reads what was saved with both
const alone = [
  block("save", "opencv_save", ["image"], ["image", "saved", "path"], ["file", "format"]),
  block("stats", "opencv_stats", ["image"], ["mean"]),
];

const node = (id: string, type: string, params?: Record<string, ParamValue>): GraphNode => ({
  id,
  type,
  pos: [0, 0],
  ...(params ? { params } : {}),
});
const saved: Graph = {
  nodes: [
    node("src", "source"),
    node("in-image", "save"),
    node("in-mesh", "save"),
    node("out-mean", "stats"),
    node("in-stats", "stats"),
    node("by-setting", "save", { file: "a", format: "jpg" }),
    node("bare", "save"),
  ],
  edges: [
    { from: ["src", "y"], to: ["in-image", "image"] },
    { from: ["src", "y"], to: ["in-mesh", "mesh"] },
    { from: ["out-mean", "mean"], to: ["src", "u"] },
    { from: ["src", "y"], to: ["in-stats", "mesh"] },
  ],
};
const types = (g: Graph) => Object.fromEntries(g.nodes.map((n) => [n.id, n.type]));

test("a saved save or stats is the block its wires are on, then the one with its settings", () => {
  assert.deepEqual(types(readReplaced(saved, both)), {
    src: "source",
    "in-image": "opencv_save",
    "in-mesh": "meshop_save",
    "out-mean": "opencv_stats",
    "in-stats": "meshop_stats",
    "by-setting": "opencv_save",
    bare: "meshop_save", // nothing says which: the first, as before
  });
  // no form is put among its settings
  assert.deepEqual(readReplaced(saved, both).nodes.find((n) => n.id === "by-setting")?.params, {
    file: "a",
    format: "jpg",
  });
});

test("what was saved with both toolkits opens with one of them", () => {
  const graph: Graph = { nodes: [node("s", "opencv_save", { file: "a" }), node("t", "opencv_stats")], edges: [] };
  const read = readReplaced(graph, alone);
  assert.deepEqual(types(read), { s: "save", t: "stats" });
  assert.deepEqual(
    read.nodes.map((n) => n.params),
    [{ file: "a" }, {}],
  );
  // and what was saved with one stays as it is
  const own: Graph = { nodes: [node("s", "save"), node("t", "stats")], edges: [] };
  assert.equal(readReplaced(own, alone), own);
});

test("a canvas whose station comes back with a second toolkit keeps its blocks", () => {
  const meshop = [block("save", "meshop_save", ["mesh"], ["saved", "path"], ["file"])];
  const graph: Graph = {
    nodes: [node("src", "source"), node("s", "save", { file: "a" })],
    edges: [{ from: ["src", "y"], to: ["s", "mesh"] }],
  };
  const { nodes, edges } = fromGraph(graph, meshop);
  const back = resolveBlocks(nodes, edges, both);
  assert.equal(types(toFlow(back, edges)).s, "meshop_save");
});
