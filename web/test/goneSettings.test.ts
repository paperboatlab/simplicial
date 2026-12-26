// Settings a block has no more (the continuous blocks' solver, realize and start): what was saved with one is read
// without it, the next save doesn't write it, and a flow with a block that may compute otherwise for it says so once when
// it opens (flow/replaced.ts, as the engine reads it).
import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph, toFlow } from "../src/flow/flowGraph.ts";
import { goneNote, readReplaced } from "../src/flow/replaced.ts";
import type { BlockDef, Graph, ParamValue } from "../src/protocol.ts";

const block = (type: string, label: string, gone?: string[]): BlockDef => ({
  type,
  label,
  kind: "function",
  inputs: [{ id: "u", type: "signal" }],
  outputs: [{ id: "y", type: "signal" }],
  params: [{ id: "initial", type: "number", default: 0 }],
  ...(gone ? { gone_params: gone } : {}),
});
const gone = ["solver", "realize", "start"];
const transfer: BlockDef = {
  ...block("transfer_fn", "Transfer function", gone),
  params: [
    { id: "domain", type: "enum", default: "s", options: ["s", "z"] },
    { id: "sample_time", type: "number", default: 0, if: "domain" },
  ],
};
const derivative = block("derivative", "Derivative", [...gone, "sample_time"]);
// a toolkit's filter: realize is gone, sample_time and start stay
const filter: BlockDef = {
  ...block("filter", "Filter", ["solver", "realize"]),
  params: [{ id: "sample_time", type: "number", default: 0 }],
};
const blocks = [
  block("integrator", "Integrator", ["solver"]),
  block("state_space", "State space", ["solver"]),
  transfer,
  derivative,
  filter,
];
// a toolkit's block that still has a solver of its own
const lag: BlockDef = {
  ...block("lag", "Lag"),
  params: [{ id: "solver", type: "enum", default: "auto", options: ["auto"] }],
};

const node = (id: string, type: string, params: Record<string, ParamValue>) => ({ id, type, params });
const graph = (...nodes: Graph["nodes"]): Graph => ({ nodes, edges: [] });

test("what a block had is read without it, and isn't saved again", () => {
  const saved = graph(node("integrator-1", "integrator", { initial: 2, solver: "cvode" }));
  assert.deepEqual(readReplaced(saved, blocks).nodes[0]?.params, { initial: 2 });
  const { nodes, edges } = fromGraph(saved, blocks);
  assert.deepEqual(toFlow(nodes, edges).nodes[0]?.params, { initial: 2 });
  const now = graph(node("integrator-1", "integrator", { initial: 2 }), node("l", "lag", { solver: "rk45" }));
  assert.equal(readReplaced(now, [...blocks, lag]), now);
});

test("a flow says once which blocks may compute otherwise, and nothing where none can", () => {
  const quiet = graph(
    node("integrator-1", "integrator", { solver: "auto" }),
    node("integrator-2", "integrator", {}),
    node("lag-1", "lag", { solver: "cvode" }),
    node("transfer_fn-1", "transfer_fn", { realize: "solver", start: "zero", sample_time: 0.1 }),
    // in samples before and now: their solver and realize were never read
    node("transfer_fn-2", "transfer_fn", { domain: "z", realize: "tustin", solver: "cvode", sample_time: 0.1 }),
    node("filter-3", "filter", { solver: "cvode", sample_time: 0.1 }),
    // nothing saved at all
    node("derivative-4", "derivative", JSON.parse('{"sample_time":null,"start":null,"realize":null,"solver":""}')),
    node("filter-1", "filter", { realize: "tustin", sample_time: 0.1 }),
    node("filter-2", "filter", { realize: "solver", sample_time: 0.1 }),
  );
  assert.equal(goneNote(quiet, [...blocks, lag]), null);
  // a Derivative on the run's solver started from zero, not from its first input: said, though the other blocks that
  // had realize = solver compute as they did
  const zero = node("derivative-2", "derivative", { realize: "solver", start: "zero", sample_time: 0.1 });
  assert.equal(goneNote(graph(zero), blocks)?.detail, "It had realize = solver, which it has no more.");
  assert.deepEqual(goneNote(graph(node("state_space-1", "state_space", { solver: "cvode" })), blocks), {
    id: "simplicial.msg.block-changed",
    title: "State space 1 may compute otherwise now",
    detail: "It had solver = cvode, which it has no more.",
  });
  const several = graph(
    node("integrator-3", "integrator", { solver: { var: "method" } }),
    node("plant", "transfer_fn", { realize: "tustin", start: "steady", sample_time: 0.1 }),
    node("derivative-3", "derivative", { sample_time: 0.2 }),
    node("integrator-4", "integrator", { solver: "auto" }),
    node("transfer_fn-5f0a-11", "transfer_fn", { start: "steady" }),
  );
  assert.deepEqual(goneNote(several, blocks), {
    id: "simplicial.msg.blocks-changed",
    title: "4 blocks may compute otherwise now",
    detail:
      "Integrator 3 had solver = the variable method; " +
      "Transfer function (plant) had realize = tustin, start = steady, sample_time = 0.1; " +
      "Derivative 3 had sample_time = 0.2; " +
      "Transfer function had start = steady.",
  });
});

test("what a variable or a formula said is never passed over, nor a setting that only looks quiet", () => {
  const had = (n: Graph["nodes"][number]) => goneNote(graph(n), blocks)?.detail;
  const named = (what: string) => `It had ${what}, which it has no more.`;
  assert.equal(had(node("derivative-1", "derivative", { realize: "tustin" })), named("realize = tustin"));
  assert.equal(
    had(node("t", "transfer_fn", { realize: { var: "method" }, start: { var: "from" } })),
    named("realize = the variable method, start = the variable from"),
  );
  assert.equal(had(node("t", "transfer_fn", { start: { expr: "rest" } })), named("start = rest"));
  // a variable may say a method of its own wherever it sampled: only z and a sample_time above 0 are sure
  assert.equal(
    had(node("f", "filter", { realize: { var: "method" }, sample_time: 0.1 })),
    named("realize = the variable method"),
  );
  assert.equal(had(node("f", "filter", { solver: "cvode", sample_time: 0 })), named("solver = cvode"));
  assert.equal(
    had(node("t", "transfer_fn", { domain: { var: "d" }, solver: "cvode", sample_time: 0.1 })),
    named("solver = cvode"),
  );
});

test("a sample_time goes with realize where the block no longer takes samples, and not where it does", () => {
  const params = (n: Graph["nodes"][number]) => readReplaced(graph(n), blocks).nodes[0]?.params;
  assert.deepEqual(params(node("t", "transfer_fn", { realize: "tustin", sample_time: 0.1 })), {});
  const z = { domain: "z", sample_time: 0.1 };
  assert.deepEqual(params(node("t", "transfer_fn", { ...z, realize: "solver" })), z);
  assert.deepEqual(params(node("f", "filter", { realize: "solver", sample_time: 0.1 })), {});
  assert.deepEqual(params(node("f", "filter", { realize: "tustin", sample_time: 0.1 })), { sample_time: 0.1 });
  // a domain from a variable may say z: the block then samples as often as it did
  const fromVariable = { domain: { var: "d" }, sample_time: 0.1 };
  assert.deepEqual(params(node("t", "transfer_fn", { ...fromVariable, realize: "tustin" })), fromVariable);
});
