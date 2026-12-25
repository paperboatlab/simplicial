// The solver setting came off the continuous blocks: what was saved with one is read without it, the next save doesn't
// write it, and a flow that had another than `auto` says so once when it opens (flow/replaced.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph, toFlow } from "../src/flow/flowGraph.ts";
import { readReplaced, solverNote } from "../src/flow/replaced.ts";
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
const blocks = [block("integrator", "Integrator", ["solver"]), block("state_space", "State space", ["solver"])];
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

test("a flow says once which blocks had a solver of their own, and nothing for auto", () => {
  const quiet = graph(
    node("integrator-1", "integrator", { solver: "auto" }),
    node("integrator-2", "integrator", {}),
    node("lag-1", "lag", { solver: "cvode" }),
  );
  assert.equal(solverNote(quiet, [...blocks, lag]), null);
  assert.deepEqual(solverNote(graph(node("state_space-1", "state_space", { solver: "cvode" })), blocks), {
    id: "simplicial.msg.solver-dropped",
    title: "State space 1 had a solver of its own (cvode)",
    detail: "It uses the run's now.",
  });
  const several = graph(
    node("integrator-3", "integrator", { solver: { var: "method" } }),
    node("plant", "state_space", { solver: "nope" }),
    node("integrator-4", "integrator", { solver: "auto" }),
    node("integrator-5f0a-11", "integrator", { solver: "rk45" }),
  );
  assert.deepEqual(solverNote(several, blocks), {
    id: "simplicial.msg.solvers-dropped",
    title: "3 blocks had a solver of their own",
    detail:
      "Integrator 3 (the variable method), State space (plant) (nope), Integrator (rk45). They use the run's now.",
  });
});
