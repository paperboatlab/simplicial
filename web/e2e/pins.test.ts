// A board's pins in a block's card (flow/pins.ts): who has each, why one can't be had, and a free one for a new block.
// With a stand-in board between the page and a real station (boardStation.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import type { BlockDef, StationFlow, TargetDef } from "../src/protocol.ts";
import { standInBoard, UNO } from "./boardStation.ts";
import { missing } from "./harness.ts";
import { initial, node, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

const OUTPUT: BlockDef = {
  type: "pin-level",
  label: "Level on a pin",
  kind: "function",
  inputs: [],
  outputs: [],
  params: [{ id: "pin", type: "enum", default: "D2", options: ["D2", "D3", "D4", "D5", "D6"], pins: "digital" }],
  view: { compact: true, value: "{pin}" },
};
const board: TargetDef = {
  ...UNO,
  pins: { ...UNO.pins, digital: ["D2", "D3", "D4", "D5"], taken: [{ pins: ["D5"], why: "The display has D5" }] },
};
const seed: StationFlow = {
  ...initial,
  run: { on: board.id },
  flow: {
    nodes: [
      { id: "a", type: "pin-level", pos: [0, 0] },
      { id: "b", type: "pin-level", params: { pin: "D3" }, pos: [260, 0] },
    ],
    edges: [],
  },
};

test("a pin's list says who has the others and why one can't be had, and a new block takes a free one", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, url, station, errors } = await windows(t, seed);
  await standInBoard(a, station, [board], [OUTPUT]);
  await a.goto(url);
  await taken(a);
  await node(a, "b").locator(".plate").first().dblclick();
  await node(a, "b").getByRole("button", { name: "Unfold" }).click();
  await node(a, "b").locator('[aria-label="pin"]').click();
  const options = a.locator('[role="menu"] .menu-item');
  await options.first().waitFor();
  const said = await options.evaluateAll((all) =>
    all.map((o) => [o.textContent?.trim() ?? "", o.getAttribute("aria-disabled") === "true"]),
  );
  assert.deepEqual(said, [
    ["D2Level on a pin", true], // the other block's
    ["D3", false], // its own
    ["D4", false],
    ["D5The display has D5", true],
    ["D6The Uno R3 has no pin D6", true],
  ]);
  await a.keyboard.press("Escape");

  await a.keyboard.press(shortcut("k"));
  await a.locator(".search input").fill("Level on a pin");
  await a.locator(".search-row").first().waitFor();
  await a.keyboard.press("Enter");
  const added = a.locator('.pg-flow .react-flow__node:not([data-id="a"]):not([data-id="b"])');
  await added.waitFor();
  await added.getByText("D4").first().waitFor();
  assert.deepEqual(errors, []);
});
