// The Board's blocks against the run whose values their cards show: a formula has the run's number while what it was
// worked out from stands, and a control set otherwise since the run no longer shows what the run left.
import assert from "node:assert/strict";
import { test } from "node:test";
import { asRun, leftOut, stoodAt } from "../src/board/asRun.ts";
import { isBlock, makeNode, type FlowNode } from "../src/flow/flowModel.ts";
import type { BlockDef, ParamValue } from "../src/protocol.ts";

const block = (type: string): BlockDef => ({
  type,
  label: type,
  kind: "monitor",
  instrument: type,
  inputs: [],
  outputs: [],
  params: [],
});
const at = (type: string, id: string, params: Record<string, ParamValue>) => makeNode(block(type), id, 0, 0, params);
const flow = (top: number) => ({ variables: [{ name: "top", value: top }], varValues: {} });
const range = { expr: "2 * top" };
const formulas = { speed: { to: 8 }, seen: { to: 8 } };
const board = (initial = 1) => [at("slider", "speed", { to: range, initial }), at("gauge", "seen", { to: range })];
const had = () => stoodAt(board(), flow(4));
const ends = (nodes: FlowNode[]) => nodes.filter(isBlock).map((n) => n.data.params.to);

test("a formula has the run's number while the formula and its variables are as the run had them", () => {
  const stood = had();
  assert.deepEqual(ends(asRun(board(), formulas, stood, flow(4), false).nodes), [8, 8]);
  // while it runs a control does what the run took; a readout is drawn for what stands now
  assert.deepEqual(ends(asRun(board(), formulas, stood, flow(5), true).nodes), [8, range]);
  assert.deepEqual(ends(asRun(board(), formulas, stood, flow(5), false).nodes), [range, range]);
  // no number yet: the blocks as they are
  const nodes = board();
  assert.equal(asRun(nodes, {}, stood, flow(4), false).nodes, nodes);
  // nothing to go by (the run had ended before this window came): no range rather than a wrong one
  const unknown = board();
  const theirs = asRun(unknown, formulas, undefined, flow(4), false);
  assert.equal(theirs.nodes, unknown);
  assert.deepEqual(theirs.changed, []);
});

test("a control set otherwise than its run had it no longer shows what the run left", () => {
  const stood = had();
  const changed = (nodes: FlowNode[], top = 4, underway = false) =>
    asRun(nodes, formulas, stood, flow(top), underway).changed;
  assert.deepEqual(changed(board()), []);
  assert.deepEqual(changed(board(3), 4, true), [], "not while it runs");
  assert.deepEqual(changed(board(3)), ["speed"]);
  assert.deepEqual(changed(board()), [], "set back");
  // a range does as a start does, through a variable too
  assert.deepEqual(changed(board(), 5), ["speed"]);
});

test("only the blocks with a card on the Board are noted", () => {
  const gain = makeNode({ ...block("gain"), instrument: undefined }, "k", 0, 0, { from: 1 });
  assert.deepEqual(Object.keys(stoodAt([...board(), gain], flow(4))), ["speed", "seen"]);
});

test("the values of the controls left out, and the same ones where there is none to leave", () => {
  const latest = { speed: 7, seen: 2 };
  assert.deepEqual(leftOut(latest, ["speed"]), { seen: 2 });
  assert.equal(leftOut(latest, ["gone"]), latest);
});
