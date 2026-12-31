// The Board picture block on the Board (engine/toolkit/src/pins/board): the board as its target file draws it, each
// block's name at its pin. The blocks are Simplicial's own; a stand-in between the page and a real station gives the
// board (boardStation.ts).
import assert from "node:assert/strict";
import { type TestContext, test } from "node:test";
import type { StationFlow, TargetDef } from "../src/protocol.ts";
import { standInBoard, ROVER } from "./boardStation.ts";
import { missing } from "./harness.ts";
import { initial, node, taken, windows } from "./liveFixture.ts";

const drawn: TargetDef = {
  ...ROVER,
  id: "kit/board",
  name: "Example Board",
  short: "Example",
  pins: { analog: ["IN1", "IN2"], digital: ["2", "3"], pwm: ["3"], interrupt: ["2", "3"], taken: [] },
  picture: {
    size: [200, 100],
    light: [180, 50],
    shapes: [
      { path: "M0 0H200V100H0Z", look: "board" },
      { rect: [-20, 30, 30, 40], round: 3, look: "metal" },
      { text: "Example Board", at: [100, 55], look: "name", align: "middle" },
    ],
    pins: [
      { pin: "2", at: [80, 7] },
      { pin: "3", text: "D3", at: [120, 7] },
      { pin: "IN1", at: [80, 93] },
      { pin: "IN2", at: [120, 93] },
      { pin: "GND", at: [160, 93] },
    ],
  },
};
const seed: StationFlow = {
  ...initial,
  run: { on: drawn.id },
  flow: {
    nodes: [
      { id: "picture", type: "board", pos: [0, 0] },
      { id: "out", type: "pwm_out", params: { pin: "3" }, pos: [260, 0] },
      { id: "in", type: "analog_in", params: { pin: "IN1" }, pos: [520, 0] },
    ],
    edges: [],
  },
};

async function opened(t: TestContext, run: StationFlow["run"], target: TargetDef, flow = seed.flow) {
  const w = await windows(t, { ...seed, run, flow });
  const board = await standInBoard(w.a, w.station, [target]);
  await w.a.goto(w.url);
  await taken(w.a);
  await node(w.a, "picture").waitFor();
  await w.a.keyboard.press("Alt+3");
  const tile = w.a.locator(".pg-board .instrument.board-picture");
  await tile.waitFor();
  return { ...w, board, tile };
}

test("the picture is the board's drawing, with each block's name at its pin", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, board, tile, errors } = await opened(t, seed.run, drawn);
  const drawing = tile.locator("svg.pb-pinout");
  assert.equal(await drawing.getAttribute("aria-label"), "Example Board. Pin 3: PWM output. Pin IN1: Analog input");
  assert.deepEqual(await drawing.locator(".pb-pinout-name text").allTextContents(), ["PWM output", "Analog input"]);
  // a PWM pin is marked so; what the file says the board prints at a pad is written in place of the name
  assert.deepEqual(await drawing.locator(".pb-pinout-pin text").allTextContents(), ["2", "~D3", "IN1", "IN2", "GND"]);
  assert.equal(await drawing.locator(".pb-pinout-pin.used").count(), 2);
  await drawing.locator(".pb-pinout-led.lit").waitFor();
  await tile.getByText("Example", { exact: true }).waitFor();
  assert.equal(await tile.locator(".board-full dd").nth(0).textContent(), "of 256 KB");

  board.now({ plugged: false, size: { flash: 4700, ram: 410 }, step_us: 900 });
  await tile.getByText("Example · not plugged in").waitFor();
  assert.equal(await drawing.locator(".pb-pinout-led.lit").count(), 0);
  assert.equal(await tile.locator(".board-full dd").nth(0).textContent(), "4.6 of 256 KB");

  // a name picks its block, and the picked block's name is marked
  assert.equal(await drawing.locator(".pb-pinout-name.picked").count(), 0);
  await drawing.getByRole("button", { name: "PWM output" }).click();
  await a.locator('.react-flow__node[data-id="out"].selected').waitFor();
  await drawing.locator(".pb-pinout-name.picked", { hasText: "PWM output" }).waitFor();
  assert.equal(await drawing.locator(".pb-pinout-name.picked").count(), 1);
  assert.deepEqual(errors, []);
});

test("a board with much memory says it in megabytes, and no bar's name touches its number", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { board, tile } = await opened(t, seed.run, { ...drawn, flash: 4096 * 1024 });
  board.now({ plugged: true, size: { flash: 14950, ram: 410 }, step_us: 900 });
  await tile.getByText("15 KB of 4 MB").waitFor();
  // how far each number begins after its bar's name ends
  const gaps = await tile.locator(".board-full div").evaluateAll((rows) =>
    rows.map((row) => {
      const words = document.createRange();
      words.selectNodeContents(row.querySelector("dt") as Element);
      const number = row.querySelector("dd span:last-child") as Element;
      return number.getBoundingClientRect().left - words.getBoundingClientRect().right;
    }),
  );
  assert.ok(
    gaps.every((gap) => gap > 0),
    `gaps ${gaps.join(", ")}`,
  );
});

test("the picture of an emulated board says that it is the emulated one that runs", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { board, tile, errors } = await opened(t, { on: drawn.id, emulated: true }, { ...drawn, emulator: true });
  board.now({ plugged: false, ports: [] });
  await tile.getByText("Emulated Example", { exact: true }).waitFor();
  assert.equal(await tile.getByText("not plugged in").count(), 0);
  assert.equal(await tile.locator("svg.pb-pinout .pb-pinout-led.lit").count(), 0); // nothing is powered
  assert.deepEqual(errors, []);
});

test("a board whose file draws none shows the bars, and without a board the block says where one is set", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { picture, ...plain } = drawn;
  const bare = await opened(t, seed.run, plain);
  await bare.tile.locator(".board-full").waitFor();
  assert.equal(await bare.tile.locator("svg").count(), 0);
  const none = await opened(t, {}, drawn);
  await none.tile.getByText("Set a board under Runs on in Run settings to see its pins.").waitFor();
  assert.deepEqual([...bare.errors, ...none.errors], []);
});

test("the block comes 3 cells wide and 4 high, and names that don't fit level over their pins are written upwards", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  // two pins 40 apart on a board, under names of some 90: level, they would stand far aside of them
  const two = {
    ...seed.flow,
    nodes: [
      seed.flow.nodes[0],
      { id: "one", type: "digital_out", params: { pin: "2" }, pos: [260, 0] as [number, number] },
      { id: "two", type: "digital_out", params: { pin: "3" }, pos: [520, 0] as [number, number] },
    ],
  };
  const { a, tile, errors } = await opened(t, seed.run, drawn, two);
  const cell = a.locator(".pg-board .board-cell:has(.instrument.board-picture)");
  assert.deepEqual(
    await cell.evaluate((e) => {
      const s = (e as HTMLElement).style;
      return [s.gridColumn.split("span ")[1], s.gridRow.split("span ")[1]];
    }),
    ["3", "4"],
  );
  const names = tile.locator("svg.pb-pinout .pb-pinout-name");
  assert.deepEqual(await names.locator("text").allTextContents(), ["Digital output", "Digital output"]);
  for (const text of await names.locator("text").all())
    assert.match((await text.getAttribute("transform"))!, /rotate\(-90\)/);
  // the three bars stand in one row under it
  const tops = await tile
    .locator(".board-full > div")
    .evaluateAll((all) => all.map((d) => d.getBoundingClientRect().top));
  assert.equal(new Set(tops).size, 1);
  // written upwards, a name is still its block's button
  await names.nth(1).focus();
  await a.keyboard.press("Enter");
  await a.locator('.react-flow__node[data-id="two"].selected, .react-flow__node[data-id="one"].selected').waitFor();
  assert.deepEqual(errors, []);
});
