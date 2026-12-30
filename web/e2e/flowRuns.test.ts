// End to end: what a run makes stays with its flow. Two flows of a hub name their blocks alike (scope, display, lamp);
// each one's Board shows its own run and no other's, whatever else was opened, run or renamed meanwhile. The real
// engine, station and page, driven by Playwright.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { chromium, type Page } from "playwright-core";
import {
  browser,
  missing,
  port,
  removeTemp,
  spawnServer,
  spawnStation,
  stopAll,
  tempDir,
  testEnv,
  waitFor,
  waitForServer,
  makeHubs,
} from "./harness.ts";
import { shortcut } from "./shortcuts.ts";

/** A step into an integrator, its output on a Scope, a Display and a Lamp: after `seconds` they read
 *  `value` × (`seconds` − 0.5). */
const flow = (value: number, seconds: number) => ({
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration: seconds, speed: 1 },
  flow: {
    nodes: [
      { id: "disturbance", type: "step", pos: [0, 0], params: { at: 0.5, value } },
      { id: "arm", type: "integrator", pos: [200, 0], params: {} },
      { id: "scope", type: "scope", pos: [440, 0], params: { inputs: 1 } },
      { id: "display", type: "display", pos: [440, 140], params: {} },
      { id: "lamp", type: "lamp", pos: [440, 260], params: {} },
    ],
    edges: [
      { from: ["disturbance", "y"], to: ["arm", "u"] },
      { from: ["arm", "y"], to: ["scope", "a"] },
      { from: ["arm", "y"], to: ["display", "in"] },
      { from: ["arm", "y"], to: ["lamp", "in"] },
    ],
  },
});

/** What the Board in view shows: the run dock's status, the Scope's lines, the Display's number and the Lamp. */
const board = (page: Page) =>
  page.evaluate(() => {
    const card = (id: string) => document.querySelector(`.pg-board [data-card="${id}"]`);
    const shown = card("display")?.querySelector("output")?.textContent ?? "";
    return {
      status: document.querySelector<HTMLElement>(".run-state")?.dataset.status ?? "",
      lines: card("scope")?.querySelectorAll(".pb-plot-signals .pb-plot-signal").length ?? -1,
      display: Number.parseFloat(shown.replace("−", "-")),
      lit: !!card("lamp")?.querySelector(".lamp-instrument.on"),
    };
  });

test("two flows with blocks of the same name: each shows its own run, opened again, renamed or run meanwhile", {
  skip: missing,
  timeout: 240_000,
}, async (t) => {
  const tmp = tempDir("flow-runs");
  const hub = path.join(tmp, "lab"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(hub);
  fs.writeFileSync(path.join(hub, "swing.psf"), JSON.stringify(flow(2, 6)));
  fs.writeFileSync(path.join(hub, "balance.psf"), JSON.stringify(flow(-1, 3)));
  fs.writeFileSync(
    cli,
    `#!/bin/sh\n[ "$*" = "hub list --json" ] || exit 1\necho '${JSON.stringify(makeHubs([{ id: "lab", name: "Lab", path: hub }]))}'\n`,
    { mode: 0o755 },
  );
  const env = testEnv(tmp, { PAPERBOAT_BIN: cli });
  const [web, station] = [await port(), await port()];
  const kids = [spawnServer(web, hub, env), spawnStation(station, hub, env)];
  t.after(() => stopAll(kids).then(() => removeTemp(tmp)));
  await waitForServer(web);
  const [bin, args] = browser()!;
  const chrome = await chromium.launch({ executablePath: bin, args });
  t.after(() => chrome.close());
  const page = await (await chrome.newContext({ viewport: { width: 1440, height: 900 } })).newPage();
  page.setDefaultTimeout(30_000);
  const errors: string[] = [];
  page.on("pageerror", (e) => errors.push(e.message));
  const said: string[] = []; // the types of what the page told its station
  page.on("websocket", (ws) => ws.on("framesent", (f) => said.push(String(JSON.parse(String(f.payload)).type))));

  const head = (name: string) =>
    page
      .locator(".pg-flow .sum")
      .filter({ hasText: new RegExp(`^${name.replace(".", "\\.")}`) })
      .waitFor({ state: "attached" });
  const open = async (name: string) => {
    await page.locator(".ws-well").click(); // the hub's name shows the files
    await page.locator(".hub-fly .file-row").filter({ hasText: name }).click();
    await head(name);
    // the files' card closes itself: an Esc here would stop a run going
    await page.locator(".hub-fly").waitFor({ state: "detached" });
  };
  const runKey = page.getByRole("button", { name: "Run", exact: true });
  // Run is greyed while a flow is opening, and its key then does nothing. The open flow, opened again, shows its name
  // all along: only Run says it is there.
  const run = async () => {
    await waitFor("Run to be offered", () => runKey.isEnabled(), 10_000, 50);
    await page.keyboard.press(shortcut("r"));
  };
  const until = async (what: string, check: (b: Awaited<ReturnType<typeof board>>) => boolean) => {
    let seen: Awaited<ReturnType<typeof board>> | undefined;
    await waitFor(what, async () => check((seen = await board(page))), 40_000, 200).catch((e) => {
      throw new Error(`${e.message}: ${JSON.stringify(seen)}`);
    });
  };
  const fresh = async () => {
    const b = await board(page);
    assert.deepEqual([b.lines, b.lit, Number.isNaN(b.display)], [0, false, true], JSON.stringify(b));
  };
  const near = (a: number, b: number) => Math.abs(a - b) < 0.2;

  await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${station}&open=lab:swing.psf`);
  await head("swing.psf");
  await page.keyboard.press("Alt+3"); // the Board
  await run();
  await until("Swing up's run", (b) => b.status === "done" && near(b.display, 11));
  assert.deepEqual([(await board(page)).lines, (await board(page)).lit], [1, true]);

  // another flow's blocks of the same name have none of it
  await open("balance.psf");
  await fresh();
  assert.notEqual((await board(page)).status, "done");
  await run();
  await until("Balance's run", (b) => b.status === "done" && near(b.display, -2.5));
  assert.deepEqual([(await board(page)).lines, (await board(page)).lit], [1, false]);

  // the first shows its last run again, and so it does opened a second time
  for (const again of [false, true]) {
    await open("swing.psf");
    if (again) await open("swing.psf");
    await until("Swing up's run again", (b) => b.status === "done" && near(b.display, 11) && b.lit && b.lines === 1);
  }

  // a run goes on while another flow is open: the dock has it, the Board keeps the open flow's own
  await run();
  await until("the run", (b) => b.status === "running");
  await open("balance.psf");
  await until("Balance's own, the run going", (b) => b.status === "running" && near(b.display, -2.5) && !b.lit);
  said.length = 0;
  await until("the run's end, Balance in view", (b) => b.status !== "running");
  // over whatever the other flow's run last showed, the station is shown this one's again
  await waitFor("the station told Balance again", () => said.includes("station.set"));
  assert.ok(near((await board(page)).display, -2.5));
  await open("swing.psf");
  await until("what it made meanwhile", (b) => b.status === "done" && near(b.display, 11) && b.lines === 1);

  // and back on it while it still goes
  await run();
  await until("the run", (b) => b.status === "running");
  await open("balance.psf");
  await open("swing.psf");
  await until("the run, back in view", (b) => b.status === "running" && b.lines === 1);
  await until("its end", (b) => b.status === "done" && near(b.display, 11));

  // renamed while open (Save as): the same flow, so its run stays; the file it was, opened again, is another
  await page.locator(".menubar .menu-title").filter({ hasText: "File" }).click();
  await page.locator(".menu .menu-item").filter({ hasText: "Save as" }).click();
  const dialog = page.getByRole("dialog");
  await dialog.getByRole("textbox").last().fill("swing again.psf");
  await dialog.getByRole("textbox").last().press("Enter");
  await head("swing again.psf");
  await until("the run, renamed", (b) => near(b.display, 11) && b.lines === 1);
  await open("balance.psf");
  await open("swing again.psf");
  await until("the run, opened by its new name", (b) => b.status === "done" && near(b.display, 11));
  await open("swing.psf");
  await fresh();
  assert.deepEqual(errors, []);
});
