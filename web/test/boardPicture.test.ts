import assert from "node:assert/strict";
import { test } from "node:test";
import { boardPicture } from "../src/board/boardPicture.ts";
import { fromGraph } from "../src/flow/flowGraph.ts";
import type { BlockDef, TargetDef } from "../src/protocol.ts";
import type { TargetState } from "../src/target.ts";

const PWM: BlockDef = {
  type: "pwm",
  label: "PWM output",
  kind: "function",
  inputs: [],
  outputs: [],
  params: [{ id: "pin", type: "text", default: "9", pins: "pwm" }],
};
const BOARD = { id: "kit/board", short: "Board", flash: 100, ram: 20 } as TargetDef;
const nodes = fromGraph({ nodes: [{ id: "p", type: "pwm" }], edges: [] }, [PWM]).nodes;
const state: TargetState = { type: "target.state", on: BOARD.id, state: "ready", plugged: true };

test("nothing without a board", () => {
  assert.equal(boardPicture(undefined, state, nodes, 0.01), undefined);
});

test("the pins the flow uses, and nothing measured before the first build", () => {
  assert.deepEqual(boardPicture(BOARD, null, nodes, 0.01), {
    target: BOARD,
    plugged: false,
    says: "Board · not plugged in",
    pins: [{ pin: "9", block: "p", setting: "pin", label: "PWM output" }],
    picked: [],
    dt: 0.01,
  });
});

test("the blocks selected on the Flow are told", () => {
  const selected = nodes.map((n) => ({ ...n, selected: true }));
  assert.deepEqual(boardPicture(BOARD, null, selected, 0.01)?.picked, ["p"]);
});

test("the last build's size and the step's time, from the board chosen", () => {
  const built = { ...state, size: { flash: 10, ram: 2 }, step_us: 900 };
  const picture = boardPicture(BOARD, built, nodes, 0.01);
  assert.deepEqual([picture?.plugged, picture?.size, picture?.step_us], [true, { flash: 10, ram: 2 }, 900]);
  assert.equal(picture?.says, "Board");
  // an emulated board is plugged into nothing: the picture's light is off, whatever is on a port
  const emulated = boardPicture(BOARD, built, nodes, 0.01, true);
  assert.deepEqual([emulated?.plugged, emulated?.size, emulated?.step_us], [false, { flash: 10, ram: 2 }, 900]);
  assert.equal(emulated?.says, "Emulated Board"); // what runs, and nothing to plug in
  // another board's state says nothing of this one
  const other = boardPicture(BOARD, { ...built, on: "kit/other" }, nodes, 0.01);
  assert.deepEqual([other?.plugged, other?.size, other?.step_us], [false, undefined, undefined]);
});
