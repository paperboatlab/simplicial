// End to end: what is behind a board's pins (behindPins.ts), chosen in the run controls. The real engine, station and
// page, with a stand-in between them for the board (boardStation.ts) and for a station with pins.
import assert from "node:assert/strict";
import { test, type TestContext } from "node:test";
import type { Page } from "playwright-core";
import type { BlockDef, ObjectDef, StationFlow } from "../src/protocol.ts";
import { ROVER, standInBoard } from "./boardStation.ts";
import { missing, waitFor } from "./harness.ts";
import { initial, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

const LEVEL: BlockDef = {
  type: "pin-level",
  label: "Level on a pin",
  kind: "function",
  inputs: [{ id: "u", type: "signal" }],
  outputs: [{ id: "out", type: "signal", stand_in: true }],
  params: [{ id: "pin", type: "text", default: "D3", pins: "digital" }],
  group: "pins",
};
const RIG: BlockDef = {
  type: "test-rig",
  label: "Rig",
  kind: "function",
  inputs: [{ id: "D3", type: "signal" }],
  outputs: [],
  params: [],
  group: "pins",
  linked: true,
};
const RIGS: ObjectDef = { type: "rig", label: "Rig", role: "body", props: [], links: [], block: RIG.type };
const flow: StationFlow = {
  ...initial,
  overrides: { added: [{ id: "rig", type: "rig" }] },
  flow: {
    nodes: [
      { id: "n", type: "constant", params: { value: 1 }, pos: [0, 0] },
      { id: "l", type: "pin-level", params: { pin: "D3" }, pos: [320, 0] },
    ],
    edges: [{ from: ["n", "y"], to: ["l", "u"] }],
  },
};

const notch = (p: Page) => p.locator(".notch-content");
const chip = (p: Page) => notch(p).locator(".notch-chip[aria-expanded]");
const well = (p: Page) => notch(p).locator(".pb-notch-well");
const name = (p: Page) => well(p).locator(".pb-notch-well-thing");
const upload = (p: Page) => notch(p).getByRole("button", { name: "Upload", exact: true });
const popover = (p: Page) => p.getByRole("dialog", { name: "Target" });
const choice = (p: Page, row: string, label: string) =>
  popover(p).getByRole("radiogroup", { name: row }).getByRole("radio", { name: label, exact: true });

/** A press on the two choices takes the focus off the run controls, and the pointer goes away: the controls stay open
 *  for as long as the choices are (the kit's idle time is 2.5 s). */
async function stays(p: Page) {
  await popover(p).getByText("Behind the pins", { exact: true }).click();
  await p.mouse.move(5, 5);
  await p.waitForTimeout(3500);
  await popover(p).waitFor();
  assert.equal(await p.locator(".notch[data-open]").count(), 1);
}

async function opened(t: TestContext) {
  const w = await windows(t, flow);
  const board = await standInBoard(w.a, w.station, [ROVER], [LEVEL, RIG], [RIGS]);
  await w.a.goto(w.url);
  await taken(w.a);
  await w.a.keyboard.press(shortcut("."));
  return { ...w, board };
}

test("where a flow with pins runs and what is behind them, chosen in the run controls", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a, board, errors } = await opened(t);
  const sent = () => board.asked.filter((m) => m.type === "target.run" || m.type === "target.upload");

  // this computer: the flow runs against its station, and there are no real pins
  await chip(a).getByText("Simulation").waitFor();
  assert.ok(await upload(a).isDisabled());
  await chip(a).click();
  await popover(a).waitFor();
  assert.ok(await choice(a, "Behind the pins", "Real pins").isDisabled());
  assert.equal(await choice(a, "Behind the pins", "Real pins").getAttribute("title"), "Needs the Mk2");
  await stays(a);

  // a board: its name says what is behind the pins, and the model has no program to leave on it
  await choice(a, "Runs on", "Mk2").click();
  await name(a).getByText("Mk2 · Model").waitFor();
  assert.ok(await upload(a).isDisabled());
  assert.match((await upload(a).getAttribute("title")) ?? "", /only with the real pins/);
  assert.equal(await well(a).evaluate((e) => e.classList.contains("is-real-pins")), false);

  // the real pins: marked, and Upload is there
  if (!(await popover(a).count())) await name(a).click();
  await stays(a);
  await choice(a, "Behind the pins", "Real pins").click();
  await name(a).getByText("Mk2 · Real pins").waitFor();
  assert.equal(await well(a).evaluate((e) => e.classList.contains("is-real-pins")), true);
  await waitFor("Upload to open", async () => !(await upload(a).isDisabled()));
  await a.keyboard.press("Escape");
  await popover(a).waitFor({ state: "detached" });
  await notch(a).getByRole("button", { name: "Run", exact: true }).click();
  await waitFor("the flow to go to the board", () => sent().length === 1);
  const run = sent()[0];
  assert.ok(run.type === "target.run");
  assert.equal(run.settings?.behind, "real");

  // back to this computer: the model again, whatever was chosen on the board
  board.now({ state: "ready" });
  await name(a).click();
  await choice(a, "Runs on", "This computer").click();
  await chip(a).getByText("Simulation").waitFor();
  if (!(await popover(a).count())) await chip(a).click();
  await choice(a, "Runs on", "Mk2").click();
  await name(a).getByText("Mk2 · Model").waitFor();
  assert.deepEqual(errors, []);
});
