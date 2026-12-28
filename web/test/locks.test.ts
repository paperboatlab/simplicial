// Why the flow can't be edited, or run (src/locks.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import type { FlowNode } from "../src/flow/flowModel.ts";
import { editLock, LOCKED, linkedLock, ON_BOARD, READ_ONLY, TO_BOARD, whyNoRun } from "../src/locks.ts";

const block = (id: string, missing = false) =>
  ({ id, type: "block", position: { x: 0, y: 0 }, data: { missing } }) as unknown as FlowNode;
const group = (id: string, more: Record<string, unknown> = {}, parentId?: string) =>
  ({
    id,
    type: "frame",
    parentId,
    position: { x: 0, y: 0 },
    data: { kind: "subsystem", label: id, ...more },
  }) as unknown as FlowNode;

test("editing: a run locks it first, then no station, then an example; else it is open", () => {
  assert.equal(editLock({ running: true, noStation: true, example: true }), LOCKED);
  assert.match(editLock({ running: false, noStation: true, example: true }), /^No station/);
  assert.equal(editLock({ running: false, noStation: false, example: true }), READ_ONLY);
  assert.equal(editLock({ running: false, noStation: false, example: false }), "");
  assert.match(
    editLock({ running: false, noStation: true, example: false, waits: true }),
    /starts with your first run/,
  );
});

test("editing: a flow on a board waits for a new Run, said before the run's own lock", () => {
  const at = { noStation: false, example: false };
  assert.equal(editLock({ ...at, running: true, board: "running" }), ON_BOARD);
  assert.equal(editLock({ ...at, running: false, board: "sending" }), TO_BOARD);
});

test("inside a linked group, at any depth, the blocks are its file's", () => {
  const nodes = [group("pump", { source: { path: "pump.pss" } }), group("inner", {}, "pump"), block("a")];
  assert.equal(linkedLock("inner", nodes), "Linked to pump.pss: Unlink it to edit it here");
  assert.equal(linkedLock("pump", nodes), "Linked to pump.pss: Unlink it to edit it here");
  assert.equal(linkedLock(null, nodes), "");
});

test("running: each reason in turn, the first that holds", () => {
  const ok = { running: false, opening: false, connected: true, nodes: [block("a")] };
  assert.equal(whyNoRun(ok), "");
  assert.equal(whyNoRun({ ...ok, running: true, connected: false }), "A run is in progress");
  assert.equal(whyNoRun({ ...ok, opening: true }), "The requested flow is still opening");
  assert.equal(
    whyNoRun({ ...ok, running: true, opening: true }),
    "A run is in progress",
    "a live or queued run keeps its cancel affordance while another file is opening",
  );
  assert.equal(whyNoRun({ ...ok, connected: false, nodes: [] }), "Not connected to a station");
  assert.match(whyNoRun({ ...ok, nodes: [] }), /^The flow is empty/);
  assert.match(whyNoRun({ ...ok, nodes: [block("a", true), group("g", { lost: "moved" })] }), /^A block this station/);
  assert.equal(
    whyNoRun({ ...ok, nodes: [block("a"), group("pump", { lost: "moved" })] }),
    "pump's subsystem file is missing: Locate it on its card",
  );
});
