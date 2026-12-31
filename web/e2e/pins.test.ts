// A board's pins in a block's card (flow/pins.ts): the list of the flow's board, or of the only one installed, who has
// each pin, why one can't be had, and a free one for a new block. With a stand-in board between the page and a real
// station (boardStation.ts).
import assert from "node:assert/strict";
import { type TestContext, test } from "node:test";
import type { Locator, Page } from "playwright-core";
import type { BlockDef, StationFlow, TargetDef } from "../src/protocol.ts";
import { standInBoard, ROVER } from "./boardStation.ts";
import { missing } from "./harness.ts";
import { initial, node, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

const OUTPUT: BlockDef = {
  type: "pin-level",
  label: "Level on a pin",
  kind: "function",
  inputs: [],
  outputs: [],
  params: [{ id: "pin", type: "text", default: "", pins: "digital" }],
  group: "pins",
  view: { compact: true, value: "{pin}" },
};
const board: TargetDef = {
  ...ROVER,
  pins: { ...ROVER.pins, digital: ["D2", "D3", "D4", "D5"], taken: [{ pins: ["D5"], why: "The display has D5" }] },
};
const other: TargetDef = { ...board, id: "kit/other", name: "Other Board", short: "Other" };
const seed: StationFlow = {
  ...initial,
  run: { on: board.id },
  flow: {
    nodes: [
      { id: "a", type: "pin-level", params: { pin: "D2" }, pos: [0, 0] },
      { id: "b", type: "pin-level", params: { pin: "D3" }, pos: [260, 0] },
      { id: "c", type: "pin-level", params: { pin: "D6" }, pos: [520, 0] },
    ],
    edges: [],
  },
};

async function opened(t: TestContext, flow: StationFlow, targets: TargetDef[]) {
  const w = await windows(t, flow);
  await standInBoard(w.a, w.station, targets, [OUTPUT]);
  await w.a.goto(w.url);
  await taken(w.a);
  return w;
}

/** What the list of the block `id`'s pin says, and which of its rows can't be picked. */
async function list(a: Page, id: string) {
  await node(a, id).locator(".plate").first().dblclick();
  await node(a, id).getByRole("button", { name: "Unfold" }).click();
  await node(a, id).locator('[aria-label="pin"]').click();
  const options = a.locator('[role="menu"] .menu-item');
  await options.first().waitFor();
  const said = await options.evaluateAll((all) =>
    all.map((o) => [o.textContent?.trim() ?? "", o.getAttribute("aria-disabled") === "true"]),
  );
  await a.keyboard.press("Escape");
  return said;
}

/** The rows Ctrl K has for the block, once its list has settled on something. */
async function found(a: Page) {
  await a.keyboard.press(shortcut("k"));
  await a.locator(".search input").fill("Level on a pin");
  await a.locator(".search-row").first().waitFor();
  return a.locator(".search-row", { hasText: "Level on a pin" }).count();
}

/** A block added with Ctrl K, and the pin it got. */
async function added(a: Page) {
  assert.ok(await found(a));
  await a.keyboard.press("Enter");
  const block = a.locator('.pg-flow .react-flow__node:not([data-id="a"]):not([data-id="b"]):not([data-id="c"])');
  await block.waitFor();
  return block;
}

test("a pin's list says who has the others and why one can't be had, and a new block takes a free one", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, errors } = await opened(t, seed, [board]);
  assert.deepEqual(await list(a, "b"), [
    ["D2Level on a pin", true], // the first block's
    ["D3", false], // its own
    ["D4", false],
    ["D5The display has D5", true],
  ]);
  // a pin the board hasn't stays where it is set, and says so
  assert.deepEqual(await list(a, "c"), [
    ["D2Level on a pin", true],
    ["D3Level on a pin", true],
    ["D4", false],
    ["D5The display has D5", true],
    ["D6The Mk2 has no pin D6", true],
  ]);
  await (await added(a)).getByText("D4").first().waitFor();
  assert.deepEqual(errors, []);
});

test("while the flow names no board, the pins are the only installed board's", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, errors } = await opened(t, { ...seed, run: {} }, [board]);
  assert.deepEqual(
    (await list(a, "b")).map(([text]) => text),
    ["D2Level on a pin", "D3", "D4", "D5The display has D5"],
  );
  await (await added(a)).getByText("D4").first().waitFor();
  assert.deepEqual(errors, []);
});

test("with two boards installed and none chosen, a list has only the pin it holds", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, errors } = await opened(t, { ...seed, run: {} }, [board, other]);
  assert.deepEqual(await list(a, "b"), [["D3", false]]);
  assert.deepEqual(errors, []);
});

test("with no board installed the flow's pin blocks are there and none can be added", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, errors } = await opened(t, { ...seed, run: {} }, []);
  await node(a, "b").getByText("D3").first().waitFor();
  assert.deepEqual(await list(a, "b"), [["D3", false]]);
  await a.keyboard.press(shortcut("k"));
  await a.locator(".search input").fill("Level on a pin");
  // what else the words find is listed, and no row places the block
  await a.locator(".search").waitFor();
  await a.waitForTimeout(500);
  assert.equal(await a.locator(".search-row", { hasText: "Level on a pin" }).count(), 0);
  assert.deepEqual(errors, []);
});

/** The rows of the list that `field` opens: what each says, and whether it can't be picked. */
async function rows(a: Page, field: Locator) {
  await field.click();
  const options = a.locator('[role="menu"] .menu-item');
  await options.first().waitFor();
  const said = await options.evaluateAll((all) =>
    all.map((o) => [o.textContent?.trim() ?? "", o.getAttribute("aria-disabled") === "true"]),
  );
  await a.keyboard.press("Escape");
  return said;
}

// block "a" takes its pin from the settings of the subsystem it is in
const grouped: StationFlow = {
  ...seed,
  flow: {
    nodes: [
      { id: "a", type: "pin-level", params: { pin: { var: "lamp" } }, pos: [0, 0] },
      // far from the subsystem's card, which is as wide as its settings
      { id: "b", type: "pin-level", params: { pin: "D3" }, pos: [640, 0] },
    ],
    edges: [],
    groups: [
      {
        id: "g",
        kind: "subsystem",
        label: "Lamps",
        nodes: ["a"],
        mask: [{ name: "lamp", type: "text", value: "D2" }],
        values: { lamp: "D4" },
      },
    ],
  },
};

test("a pin set in a subsystem's settings is picked from the board's list, on its card and as its default", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, errors } = await opened(t, grouped, [board]);
  // the card holds D4 now: the other block's list says so
  assert.deepEqual(await list(a, "b"), [
    ["D2", false],
    ["D3", false],
    ["D4Level on a pin", true],
    ["D5The display has D5", true],
  ]);
  const card = node(a, "g");
  assert.deepEqual(await rows(a, card.locator('[aria-label="lamp"]')), [
    ["D2", false],
    ["D3Level on a pin", true],
    ["D4", false],
    ["D5The display has D5", true],
  ]);
  await card.getByRole("button", { name: "params" }).click();
  const standard = a.locator('.mask-dialog [aria-label="lamp default"]');
  assert.deepEqual(await rows(a, standard), [
    ["D2", false],
    ["D3Level on a pin", true],
    ["D4", false],
    ["D5The display has D5", true],
  ]);
  await standard.click();
  await a.locator('[role="menu"] .menu-item', { hasText: "D2" }).click();
  await a.locator('.mask-dialog [aria-label="lamp default"]', { hasText: "D2" }).waitFor();
  assert.deepEqual(errors, []);
});

test("a block on a pin that another has says so on its plate and its card", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const twice = {
    ...seed,
    flow: {
      nodes: [
        { id: "a", type: "pin-level", params: { pin: "D2" }, pos: [0, 0] },
        { id: "b", type: "pin-level", params: { pin: "D2" }, pos: [260, 0] },
      ],
      edges: [],
    },
  } satisfies StationFlow;
  const { a, errors } = await opened(t, twice, [board]);
  const said = "D2 is already used by Level on a pin";
  const plate = node(a, "b").locator(".compact-block.problem .plate-problem");
  await plate.waitFor();
  assert.equal(await plate.textContent(), said);
  assert.equal(await node(a, "a").locator(".plate-problem").textContent(), said, "neither had the pin first");
  await node(a, "b").locator(".plate").first().dblclick();
  await node(a, "b").getByRole("button", { name: "Unfold" }).click();
  const card = node(a, "b").locator(".block.problem .block-problem");
  assert.equal(await card.textContent(), said);
  await node(a, "b").locator('[aria-label="pin"]').click();
  await a.locator('[role="menu"] .menu-item', { hasText: "D3" }).click();
  await card.waitFor({ state: "detached" });
  assert.equal(await a.locator(".pg-flow .problem").count(), 0);
  assert.deepEqual(errors, []);
});
