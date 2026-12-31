// End to end: a flow on a board (protocol/README.md "Boards"), its Run settings. The real engine, station and page,
// with a stand-in between them for the board (boardStation.ts).
import assert from "node:assert/strict";
import { test, type TestContext } from "node:test";
import type { Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import { standInBoard, ROVER } from "./boardStation.ts";
import { missing, waitFor } from "./harness.ts";
import { pairFlow, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

const dialog = (p: Page) => p.locator(".run-settings");
const row = (p: Page, label: string) =>
  dialog(p)
    .locator(".set-row")
    .filter({ has: p.locator(".sl").getByText(label, { exact: true }) });
const select = (p: Page, label: string) => dialog(p).locator(`button.select[aria-label="${label}"]`);
const items = (p: Page) => p.locator(".select-menu .menu-item");
const groups = (p: Page) => dialog(p).locator("h3").allTextContents();

async function settings(p: Page) {
  await p.locator(".menubar .menu-title").filter({ hasText: "Run" }).click();
  await p.locator(".menu .menu-item").filter({ hasText: "Run settings" }).click();
  await dialog(p).waitFor();
}

/** Opens the well `label`'s menu. It closes on a scroll that moves its well, and a scroll is told of a frame later: the
 *  one that brings the well into view is over first. */
async function menu(p: Page, label: string) {
  await select(p, label).scrollIntoViewIfNeeded();
  await p.evaluate(() => new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok))));
  await select(p, label).click();
  await items(p).first().waitFor();
}

async function pick(p: Page, label: string, item: string) {
  await menu(p, label);
  await items(p).filter({ hasText: item }).first().click();
  await p.locator(".select-menu").waitFor({ state: "detached" });
}

async function step(p: Page, value: string) {
  const field = dialog(p).locator('input[aria-label="Clock step, s"]');
  await field.fill(value);
  await field.press("Enter");
}

async function opened(t: TestContext, seed: StationFlow, targets = [ROVER]) {
  const w = await windows(t, seed);
  const board = await standInBoard(w.a, w.station, targets);
  await w.a.goto(w.url);
  await taken(w.a);
  return { ...w, board };
}

test("without a board, Run settings is as it was", { skip: missing, timeout: 120_000 }, async (t) => {
  const { a, board, errors } = await opened(t, pairFlow, []);
  // a window too short for all of it: the dialog opens at its head, with the key that has the focus in sight
  await a.setViewportSize({ width: 1280, height: 360 });
  await settings(a);
  // the sheet's card scrolls, under the title bar and its keys
  const middle = dialog(a).locator(".pb-sheet");
  assert.ok(await middle.evaluate((d) => d.scrollHeight > d.clientHeight), "it scrolls");
  assert.equal(await middle.evaluate((d) => d.scrollTop), 0);
  assert.ok(
    await dialog(a).evaluate((d) => {
      const has = document.activeElement!.getBoundingClientRect(),
        box = d.getBoundingClientRect();
      return d.contains(document.activeElement) && has.top >= box.top && has.bottom <= box.bottom;
    }),
    "the focus is in sight",
  );
  assert.deepEqual(await groups(a), ["Time", "Output", "Solver"]);
  assert.ok(await select(a, "Speed").isEnabled());
  await menu(a, "Solver");
  assert.equal(await items(a).and(a.locator('[aria-disabled="true"]')).count(), 0);
  assert.deepEqual(board.asked, []);
  assert.deepEqual(errors, []);
});

test("Run settings take a flow to a board, and the flow's file keeps it", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a, board, disk, errors } = await opened(t, pairFlow);
  await settings(a);
  // a station that lists a board offers it, and a flow that names none is as it was
  assert.deepEqual(await groups(a), ["Target", "Time", "Output", "Solver"]);
  // it opens at its head, with Target in sight
  assert.equal(
    await dialog(a)
      .locator(".dialog-body")
      .evaluate((d) => d.scrollTop),
    0,
  );
  assert.equal(await select(a, "Runs on").textContent(), "This computer");
  await row(a, "Runs on").getByText("Simulates the flow; a stand-in takes the place of the hardware").waitFor();
  assert.ok(await select(a, "Speed").isEnabled());
  assert.deepEqual(board.asked, []);

  await pick(a, "Runs on", ROVER.name);
  await waitFor("the page to watch the board", () => board.asked.length === 1);
  assert.deepEqual(board.asked[0], { type: "target.watch", on: ROVER.id });
  // no Output: a board sends what it measures once a step
  assert.deepEqual(await groups(a), ["Target", "Time", "Solver", "Code"]);
  await row(a, "Runs on").getByText("256 KB for the program, 32 KB of memory, 48 MHz").waitFor();

  // Automatic says the port it took: of the two, the one that says it is a board
  await select(a, "Port").getByText("Automatic").waitFor();
  await menu(a, "Port");
  await items(a).filter({ hasText: "Automatic" }).getByText("/dev/ttyACM0").waitFor();
  await items(a).filter({ hasText: "/dev/ttyUSB0" }).getByText("USB serial").waitFor();
  await a.keyboard.press("Escape");

  // real time, and fixed steps
  assert.ok(await select(a, "Speed").isDisabled());
  assert.equal(await select(a, "Speed").textContent(), "real time");
  await row(a, "Speed").getByText("The Mk2 runs in real time").waitFor();
  assert.equal(await select(a, "Solver").textContent(), "RK4");
  await menu(a, "Solver");
  const varying = items(a).filter({ hasText: "RK45" });
  assert.equal(await varying.getAttribute("aria-disabled"), "true");
  assert.equal(await varying.getAttribute("title"), "Its steps vary, and the Mk2 needs fixed ones");
  await a.keyboard.press("Escape");

  // a step the board can't take is said where it is typed
  const clock = row(a, "Clock step");
  await step(a, "0.0005");
  await clock.getByText("The Mk2 takes steps of 1 ms to 60 s, in multiples of 1 ms").waitFor();
  await step(a, "1");
  await clock.getByText("A run's step has to be shorter than 500 ms: Upload takes this one").waitFor();
  await step(a, "0.01");
  await clock.getByText("One step every 10 ms on the Mk2").waitFor();
  board.now({ step_us: 300 });
  await clock.getByText("One step every 10 ms on the Mk2. This flow needs about 0.3 ms of it").waitFor();
  board.now({ step_us: 300, late: 3 });
  await clock.getByText("about 0.3 ms of it. 3 steps started late").waitFor();

  await pick(a, "Port", "/dev/ttyUSB0");
  await waitFor("the page to watch that port", () => board.asked.length === 2);
  assert.deepEqual(board.asked[1], { type: "target.watch", on: ROVER.id, port: "/dev/ttyUSB0" });
  await dialog(a).getByRole("radio", { name: "Stop", exact: true }).click();
  await row(a, "Late step").getByText("A step that takes too long switches every output off").waitFor();
  await dialog(a).getByRole("switch", { name: "Keep the sketch" }).click();
  await row(a, "Keep the sketch")
    .getByText("Writes the folder same beside the flow: the program and the library it calls")
    .waitFor();

  await a.keyboard.press("Escape");
  await dialog(a).waitFor({ state: "detached" });
  await a.keyboard.press(shortcut("s"));
  await waitFor("the file to name the board", () => disk().run?.on === ROVER.id);
  // the step is the station's own, so the flow doesn't keep it
  assert.deepEqual(disk().run, { duration: 0.1, on: ROVER.id, port: "/dev/ttyUSB0", late: "stop", keep: true });

  // back on this computer the flow keeps nothing of the board, and the page stops watching it
  await settings(a);
  await pick(a, "Runs on", "This computer");
  await waitFor("the page to stop watching", () => board.asked.length === 3);
  assert.deepEqual(board.asked[2], { type: "target.watch", on: "" });
  assert.deepEqual(await groups(a), ["Target", "Time", "Output", "Solver"]);
  assert.ok(await select(a, "Speed").isEnabled());
  await a.keyboard.press("Escape");
  await a.keyboard.press(shortcut("s"));
  await waitFor("the file to forget the board", () => disk().run?.on === undefined);
  assert.deepEqual(disk().run, { duration: 0.1 });
  assert.deepEqual(errors, []);
});

test("a flow whose board isn't here says so before anything runs, and runs nowhere else", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  // the board's package was removed: the station lists no board at all
  const w = await windows(t, { ...pairFlow, run: { duration: 0.1, on: "another-package/board" } });
  const board = await standInBoard(w.a, w.station, []);
  const { a, errors } = w;
  const install = { package: "another-package", version: "1.2.0", update: false };
  const need = { kind: "toolkit", name: "another-package", range: "", have: null, from: null, install };
  await a.route("**/__paperboat/package/check*", (r) => r.fulfill({ json: [{ ...need, state: "missing" }] }));
  await a.goto(w.url);
  await taken(a);

  // as the flow opens: the board, its package and the key that installs it
  const offer = "isn't installed: package another-package 1.2.0 fits";
  const said = `The board board is in the package another-package, which ${offer}`;
  const banner = a.getByRole("note", { name: /needs another-package\.$/ });
  await banner.getByText(offer).waitFor();
  await banner.getByRole("button", { name: "Install another-package 1.2.0", exact: true }).waitFor();

  // the run controls show the flow's board, missing, and no simulation
  await a.keyboard.press(shortcut("."));
  const notch = a.locator(".notch-content");
  const well = notch.locator(".pb-notch-well");
  await well.getByText("another-package/board", { exact: true }).waitFor();
  await well.getByText("Not installed", { exact: true }).waitFor();
  assert.equal(await notch.getByText("Simulation").count(), 0);
  const run = notch.getByRole("button", { name: "Run", exact: true });
  assert.ok(await run.isDisabled());
  assert.equal(await run.getAttribute("title"), `Run: ${said}`);
  assert.ok(await notch.getByRole("button", { name: "Upload", exact: true }).isDisabled());
  await a.keyboard.press(shortcut("r"));
  await a.waitForTimeout(1500);
  assert.deepEqual(board.here, [], "nothing ran on this computer");
  assert.deepEqual(
    board.asked.filter((m) => m.type === "target.run"),
    [],
  );

  // this computer, chosen by the person: the flow runs there
  await settings(a);
  await pick(a, "Runs on", "This computer");
  await a.keyboard.press("Escape");
  await dialog(a).waitFor({ state: "detached" });
  await banner.waitFor({ state: "detached" });
  await a.keyboard.press(shortcut("r"));
  await waitFor("the flow to run here", () => board.here.length === 1);
  assert.deepEqual(errors, []);
});

test("a flow that names a board this station lacks says which, and installs its package from the page", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const w = await windows(t, { ...pairFlow, run: { duration: 1, on: "another-package/board" } });
  const board = await standInBoard(w.a, w.station, []);
  const { a, errors } = w;
  // what `paperboat package check` says of the package, as the page server passes it on; none to ask at first
  let said: object | null = null;
  await a.route("**/__paperboat/package/check*", (r) =>
    said ? r.fulfill({ json: [said] }) : r.fulfill({ status: 404, body: "" }),
  );
  const need = { kind: "toolkit", name: "another-package", range: "", have: null, from: null, install: null };
  // the install, as the page server answers it; the package is there once it is done
  const installs: string[] = [];
  await a.route("**/__paperboat/package/install*", (r) => {
    if (r.request().method() === "POST") {
      installs.push(new URL(r.request().url()).search);
      return r.fulfill({ status: 202, json: { id: 1 } });
    }
    said = { ...need, state: "ok", have: "1.2.0" };
    return r.fulfill({ json: { state: "done", line: "", error: "" } });
  });
  await a.goto(w.url);
  await taken(a);
  const hint = async (words: string) => {
    await a.keyboard.press("Escape");
    await dialog(a).waitFor({ state: "detached" });
    await settings(a);
    await row(a, "Runs on").getByText(words, { exact: false }).waitFor();
  };
  const key = (name: string | RegExp) => row(a, "Runs on").getByRole("button", { name });
  await settings(a);
  await select(a, "Runs on").getByText("another-package/board").waitFor();
  await row(a, "Runs on").getByText("This station has no board board of the package another-package").waitFor();

  const install = { package: "another-package", version: "1.2.0", update: false };
  const missingIt = { ...need, state: "missing", install };
  const of = "The board board is in the package another-package";
  said = missingIt;
  await hint(`${of}, which isn't installed: package another-package 1.2.0 fits`);
  await key("Install another-package 1.2.0").waitFor();
  said = { ...need, state: "unknown" }; // no index lists it: nothing to install
  await hint("which isn't in any index you have, so nothing is offered");
  await key("Find in Packages…").waitFor();
  assert.equal(await key(/^Install/).count(), 0);
  said = { ...need, state: "ok", have: "1.2.0" };
  await hint("The package another-package is installed, but this station has no board board");

  // over the flow, the notice a subsystem's toolkit has, with the board in its row, and its Install
  said = missingIt;
  await hint(of);
  await a.keyboard.press("Escape");
  await dialog(a).waitFor({ state: "detached" });
  const notice = a.getByRole("note", { name: /needs another-package\.$/ });
  await notice.getByText("toolkit · its board board").waitFor();
  await notice.getByText("isn't installed: package another-package 1.2.0 fits").waitFor();
  assert.equal(await a.getByText("paperboat package install").count(), 0, "no command to type");
  await notice.getByRole("button", { name: "Install another-package 1.2.0" }).click();
  // installed, the station starts again; it still has no such board, and nothing runs by itself
  await a.getByText("The package another-package is installed, but this station has no board board").waitFor();
  assert.deepEqual(installs, ["?package=another-package&version=1.2.0"]);
  assert.deepEqual(board.here, []);

  await settings(a);
  await pick(a, "Runs on", "This computer");
  assert.deepEqual(await groups(a), ["Time", "Output", "Solver"]);
  assert.deepEqual(errors, []);
});

for (const [emulated, ran] of [
  [undefined, "the Mk2"],
  [true, "the emulated Mk2"],
] as const)
  test(`Save results after a run on ${ran} says which board computed them`, {
    skip: missing,
    timeout: 120_000,
  }, async (t) => {
    const { a, board, errors } = await opened(t, { ...pairFlow, run: { on: ROVER.id, emulated } });
    await waitFor("the page to watch the board", () => board.asked.length === 1);
    // a run of the board's, as the station says one: it starts while its program is on the way there, and an emulated
    // board is there on no port
    board.now({ state: "sending", ...(emulated ? { port: undefined, ports: [] } : {}) });
    board.send({ type: "run.started", run: "board-1", duration: 5 });
    board.now({ state: "running" });
    const results = { spool: "simplicial", run: "board-1", guaranteed: false, tables: 1, signals: 1 };
    board.send({ type: "run.finished", run: "board-1", status: "done", results });
    board.now({ state: "ready" });
    await a.locator('.run-state[data-status="done"]').waitFor({ state: "attached" });
    await a.keyboard.press(shortcut("Alt+s"));
    await a.locator(".save-run").getByText(`settings, run on ${ran}, Simplicial`, { exact: false }).waitFor();
    assert.deepEqual(errors, []);
  });

test("Runs on has an emulated board under each board whose file has an emulator, and the flow's file keeps it", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  // the Rover with an emulator of its chip, and a board without one
  const mk1 = { ...ROVER, id: "rover/mk1", name: "Rover Mk1", short: "Mk1" };
  const { a, board, disk, errors } = await opened(t, pairFlow, [{ ...ROVER, emulator: true }, mk1]);
  await settings(a);
  await menu(a, "Runs on");
  assert.deepEqual(await items(a).allTextContents(), ["This computer", "Rover Mk2", "Emulated Mk2", "Rover Mk1"]);
  await a.keyboard.press("Escape");

  await pick(a, "Runs on", "Emulated Mk2");
  await waitFor("the page to watch the board", () => board.asked.length === 1);
  assert.deepEqual(board.asked[0], { type: "target.watch", on: ROVER.id });
  assert.equal(await select(a, "Runs on").textContent(), "Emulated Mk2");
  // the program is built as for the board, and goes to no port
  await row(a, "Runs on").getByText("256 KB for the program, 32 KB of memory, 48 MHz").waitFor();
  assert.deepEqual(await groups(a), ["Target", "Time", "Solver", "Code"]);
  assert.equal(await row(a, "Port").count(), 0);
  // real time and fixed steps as the board has, and no upload
  assert.ok(await select(a, "Speed").isDisabled());
  assert.equal(await select(a, "Speed").textContent(), "real time");
  await row(a, "Speed").getByText("The emulated Mk2 runs in real time").waitFor();
  await row(a, "Length").getByText("How long Run stays with the emulated Mk2").waitFor();
  assert.doesNotMatch((await row(a, "Length").textContent()) ?? "", /uploaded/);
  await menu(a, "Solver");
  const varying = items(a).filter({ hasText: "RK45" });
  assert.equal(await varying.getAttribute("title"), "Its steps vary, and the emulated Mk2 needs fixed ones");
  await a.keyboard.press("Escape");
  const clock = row(a, "Clock step");
  await step(a, "1");
  await clock.getByText("A run's step has to be shorter than 500 ms", { exact: true }).waitFor();
  await step(a, "0.01");
  await clock.getByText("One step every 10 ms on the emulated Mk2").waitFor();

  await a.keyboard.press("Escape");
  await dialog(a).waitFor({ state: "detached" });
  await a.keyboard.press(shortcut("s"));
  await waitFor("the file to say the board is emulated", () => !!disk().run?.emulated);
  assert.deepEqual(disk().run, { duration: 0.1, on: ROVER.id, emulated: true });

  // the board itself: the station is shown no board in between, which clears what the emulated one met
  await settings(a);
  await pick(a, "Runs on", "Rover Mk2");
  await waitFor("the page to watch the board again", () => board.asked.length === 3);
  assert.deepEqual(board.asked.slice(1), [
    { type: "target.watch", on: "" },
    { type: "target.watch", on: ROVER.id },
  ]);
  assert.equal(await row(a, "Port").count(), 1);
  assert.equal(await select(a, "Speed").textContent(), "real time");
  await a.keyboard.press("Escape");
  await a.keyboard.press(shortcut("s"));
  await waitFor("the file to drop it", () => !disk().run?.emulated);
  assert.deepEqual(disk().run, { duration: 0.1, on: ROVER.id });
  assert.deepEqual(errors, []);
});
