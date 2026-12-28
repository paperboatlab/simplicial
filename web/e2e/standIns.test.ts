// A board and the blocks of a flow that only feed stand-ins (flow/standIns.ts): faded, each saying why, and the wire to
// the stand-in marked. With a stand-in board between the page and a real station (boardStation.ts).
import assert from "node:assert/strict";
import { type TestContext, test } from "node:test";
import type { BlockDef } from "../src/protocol.ts";
import { standInBoard, UNO } from "./boardStation.ts";
import { missing } from "./harness.ts";
import { initial, node, type StationFlow, taken, windows } from "./liveFixture.ts";

/** A block for a pin: its input only takes what stands in for the pin in a simulation. */
const KNOB: BlockDef = {
  type: "pin-knob",
  label: "Knob on a pin",
  kind: "function",
  inputs: [{ id: "sim", type: "signal", stand_in: true }],
  outputs: [{ id: "y", type: "signal" }],
  params: [],
};
/** A constant that stands in for the knob, the knob, and a display of it. */
const seed: StationFlow = {
  ...initial,
  flow: {
    nodes: [
      { id: "c", type: "constant", params: { value: 2 }, pos: [0, 0] },
      { id: "k", type: "pin-knob", pos: [260, 0] },
      { id: "d", type: "display", pos: [520, 0] },
    ],
    edges: [
      { from: ["c", "y"], to: ["k", "sim"] },
      { from: ["k", "y"], to: ["d", "in"] },
    ],
  },
};

async function opened(t: TestContext, run: StationFlow["run"]) {
  const w = await windows(t, { ...seed, run });
  await standInBoard(w.a, w.station, [UNO], [KNOB]);
  await w.a.goto(w.url);
  await taken(w.a);
  await node(w.a, "k").waitFor();
  return w;
}

test("on a board, what only feeds a stand-in is faded, with why", { skip: missing, timeout: 120_000 }, async (t) => {
  const { a, errors } = await opened(t, { on: UNO.id });
  const faded = a.locator(".react-flow__node.sim-only");
  await faded.first().waitFor();
  assert.deepEqual(await faded.evaluateAll((all) => all.map((n) => n.getAttribute("data-id"))), ["c"]);
  assert.equal(await faded.getAttribute("title"), "Only in a simulation: on the Uno R3 the real thing takes its place");
  const paths = a.locator(".react-flow__edge-path");
  assert.equal(await a.locator(".react-flow__edge-path.wire-stand-in").count(), 1);
  assert.equal(await a.locator(".react-flow__edge-path.wire-stand-in.wire-commented").count(), 1);
  assert.equal(await paths.count(), 2);
  assert.deepEqual(errors, []);
});

test("on this computer nothing is faded, and the wire to a stand-in is still marked", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, errors } = await opened(t, {});
  await a.locator(".react-flow__edge-path.wire-stand-in").waitFor({ state: "attached" });
  assert.equal(await a.locator(".react-flow__node.sim-only, .react-flow__edge-path.wire-commented").count(), 0);
  assert.deepEqual(errors, []);
});
