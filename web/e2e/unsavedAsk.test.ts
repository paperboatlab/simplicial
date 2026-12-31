// "Save changes?" is asked once for what is being opened, however long the opening takes: Don't save drops the edit as
// the other flow replaces it, Save writes the file before it is read, and an opening that fails leaves the edit where it
// was, still unsaved. And the question is asked only for a flow that changed: one is not taken for the flow before it.
import assert from "node:assert/strict";
import fs from "node:fs";
import http from "node:http";
import path from "node:path";
import { test, type TestContext } from "node:test";
import { chromium, type Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import {
  browser,
  missing,
  port,
  removeTemp,
  spawnServer,
  spawnStation,
  tempDir,
  testEnv,
  waitFor,
  waitForServer,
  makeHubs,
} from "./harness.ts";
import { shortcut } from "./shortcuts.ts";
import { HOST, packStation, Services, skip as noOtherStation, writeFlow } from "./stationFixture.ts";

/** A flow with one variable, its name what tells one flow from another on the page. */
const flow = (variable: string): StationFlow => ({
  paperboat: 1,
  station: { name: "scratchpad" },
  variables: [{ name: variable, value: 52, type: "number" }],
  run: { duration: 0.1 },
  flow: {
    nodes: [
      { id: "x", type: "constant", params: { value: { var: variable } }, pos: [0, 0] },
      { id: "u", type: "display", pos: [360, 0] },
    ],
    edges: [{ from: ["x", "y"], to: ["u", "in"] }],
  },
});

const row = (p: Page, name: string) => p.locator(".var-row-head").filter({ has: p.getByText(name, { exact: true }) });
const button = (p: Page, name: string) => p.getByRole("button", { name, exact: true });
const unsaved = (p: Page) => p.locator(".pg-flow .dirty");
/** The flow with `variable` is on the page and taken: an edit from here on counts as one. */
async function shows(p: Page, variable: string) {
  await row(p, variable).waitFor();
  await p.locator(".pg-flow [data-taken]").waitFor();
}
/** One unsaved edit: the open flow's variable gets another name. */
async function rename(p: Page, from: string, to: string) {
  await row(p, from).click();
  const field = p.locator(".vedit input").first();
  await field.fill(to);
  await field.press("Enter");
  await p.keyboard.press("Escape");
  await row(p, to).waitFor();
}
/** `file` picked in the hub's tree, by the row's own click: the rows can still move as the panel opens (seen under load),
 *  and a press by place is then lost. */
async function pick(p: Page, file: string) {
  await p.locator(".ws-well").click();
  await p.locator(".hub-fly .file-row").filter({ hasText: file }).dispatchEvent("click");
}
/** A slow opening: looking for the flow's station answers a second late, well after the question has been answered. */
const slow = (p: Page) =>
  p.route("**/__paperboat/station/find?*", async (r) => {
    await new Promise((ok) => setTimeout(ok, 1000));
    await r.continue();
  });
/** After an answer: the other flow opens, and the question never comes back. */
async function opensAskedOnce(p: Page, variable: string) {
  await button(p, "Don't save").waitFor({ state: "detached" });
  await row(p, variable).or(button(p, "Don't save")).first().waitFor();
  assert.equal(await button(p, "Don't save").count(), 0, "asked a second time");
  await shows(p, variable);
  assert.equal(await unsaved(p).count(), 0);
}
/** The recovery copies this browser holds, "" when it holds none. */
const recovery = (p: Page) =>
  p.evaluate(() =>
    Object.entries(localStorage)
      .filter(([key]) => key.startsWith("simplicial.autosave:"))
      .map(([, copy]) => copy)
      .join(),
  );
const liveDraft = (p: Page) => p.evaluate(() => Object.keys(sessionStorage).some((key) => key.includes("live-flow")));

type Held = Window & { holding: boolean; held: () => number; fire: () => void };
/** Keeps the page's short settle timer (SETTLED_MS, projectSession.ts) from running or being cancelled while `holding`:
 *  `fire()` then runs what was kept, however late, as a timer does that has fired before React comes to cancel it. */
const holdSettling = (p: Page) =>
  p.addInitScript(() => {
    const w = window as unknown as Held;
    const set = window.setTimeout.bind(window);
    const kept: (() => void)[] = [];
    w.holding = true;
    w.held = () => kept.length;
    w.fire = () => {
      for (const f of kept) f();
    };
    w.setTimeout = ((f: TimerHandler, ms?: number, ...rest: unknown[]) => {
      if (w.holding && ms === 60 && typeof f === "function") return kept.push(() => f(...rest)) && 0;
      return set(f, ms, ...rest);
    }) as typeof window.setTimeout;
  });
/** The kept timers run, and the page has drawn what came of them. */
const fire = (p: Page) =>
  p.evaluate(async () => {
    (window as unknown as Held).fire();
    await new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok)));
  });

// A window as the Launcher makes it (paperboat#698): the page says its unsaved files, and how to save them.
type Told = Window & { files: string[]; save: () => Promise<unknown>; paperboatWindow: object };
const inWindow = (p: Page) =>
  p.addInitScript(() => {
    const w = window as unknown as Told;
    w.files = [];
    w.paperboatWindow = {
      platform: "linux",
      minimize() {},
      toggleMaximize() {},
      close() {},
      onMaximized: () => () => {},
      unsaved(files: string[], save?: () => Promise<unknown>) {
        w.files = files;
        if (save) w.save = save;
      },
    };
  });
const named = (p: Page) => p.evaluate(() => (window as unknown as Told).files);
const names = (p: Page, file: string) => p.waitForFunction((f) => (window as unknown as Told).files.join() === f, file);
/** The question's Save: "" once the page says it is done, else why not. */
const saveAll = (p: Page) =>
  p.evaluate(() =>
    (window as unknown as Told).save().then(
      () => "",
      (e: Error) => e.message,
    ),
  );
/** The browser's own "Leave site?" (and any other dialog of its own) that `p` puts up from now on, each left. */
const leaveAsks = (p: Page) => {
  const asked: string[] = [];
  p.on("dialog", (d) => {
    asked.push(d.type());
    void d.accept();
  });
  return asked;
};

/** A hub with `same.psf` (open, its variable `hold`) and `more.psf` (`other`); `tiny`: also the test station's package,
 *  and `tiny.psf`, a flow on it. `holding`: `same.psf`'s settle timer is kept, so the page has not recorded it yet. */
async function editor(t: TestContext, o: { tiny?: boolean; holding?: boolean; window?: boolean; other?: string } = {}) {
  const tmp = tempDir("asked");
  const folder = path.join(tmp, "one");
  fs.mkdirSync(folder);
  const file = path.join(folder, "same.psf");
  fs.writeFileSync(file, JSON.stringify(flow("hold")));
  fs.writeFileSync(path.join(folder, "more.psf"), JSON.stringify(flow("other")));
  // Only hub discovery is a fixture.
  const cli = path.join(tmp, "paperboat");
  const list = JSON.stringify(makeHubs([{ id: "one", path: folder }]));
  // `other`: and a Malachite at that address, which a click on its file goes to
  const apps = JSON.stringify([
    { name: "malachite", label: "Malachite", installed: {}, opens: ["md"] },
    { name: "simplicial", label: "Simplicial", installed: {}, opens: ["psf", "pst"] },
  ]);
  const other = o.other
    ? `"settings --json") echo '{"version":1,"otherFiles":"app"}' ;;
  "app list --json") echo '${apps}' ;;
  "app open "*) echo '{"url":"${o.other}"}' ;;`
    : "";
  if (o.other) fs.writeFileSync(path.join(folder, "step.md"), "# Step\n");
  fs.writeFileSync(
    cli,
    `#!/bin/sh\ncase "$*" in\n  "hub list --json") echo '${list}' ;;\n  ${other}\n  *) exit 1 ;;\nesac\n`,
    { mode: 0o755 },
  );
  const sv = new Services();
  const env = testEnv(tmp, {
    PAPERBOAT_BIN: cli,
    ...(o.tiny ? { PAPERBOAT_RUNTIME_DIR: path.join(tmp, "run"), PAPERBOAT_STATION: HOST } : {}),
  });
  if (o.tiny) {
    const sha256 = packStation(tmp, path.join(folder, "stations/tiny.pst"), env);
    writeFlow(folder, "tiny.psf", { name: "tiny", version: "0.1.0", sha256, path: "stations/tiny.pst" });
  }
  const web = await port(),
    station = await port();
  const base = `http://127.0.0.1:${web}`;
  sv.children.push(spawnServer(web, folder, env), spawnStation(station, folder, env));
  t.after(() => sv.end(o.tiny ? base : undefined, env, folder).then(() => removeTemp(tmp)));
  await waitForServer(web);
  const [bin, args] = browser()!;
  const chrome = await chromium.launch({ executablePath: bin, args });
  t.after(() => chrome.close());
  const p = await (await chrome.newContext({ viewport: { width: 1440, height: 900 } })).newPage();
  p.setDefaultTimeout(12000);
  const errors: string[] = [];
  p.on("pageerror", (e) => errors.push(e.message));
  t.after(() => assert.deepEqual(errors, []));
  if (o.holding) await holdSettling(p);
  if (o.window) await inWindow(p);
  await p.goto(`${base}/?station=ws://localhost:${station}&open=one:same.psf`);
  if (o.holding) {
    await row(p, "hold").waitFor();
    await p.waitForFunction(() => (window as unknown as Held).held() > 0);
  } else await shows(p, "hold");
  const onDisk = () => (JSON.parse(fs.readFileSync(file, "utf8")) as StationFlow).variables![0].name;
  return { p, file, onDisk, url: `${base}/?station=ws://localhost:${station}` };
}

test("Don't save asks once and opens the other flow, however slow", { skip: missing }, async (t) => {
  const { p, onDisk } = await editor(t);
  await rename(p, "hold", "changed");
  await unsaved(p).waitFor();
  await slow(p);
  await pick(p, "more.psf");
  await button(p, "Don't save").click();
  await opensAskedOnce(p, "other");
  assert.equal(onDisk(), "hold");
  assert.equal(await recovery(p), "");
});

test("Save writes the file, then opens the other flow", { skip: missing }, async (t) => {
  const { p, onDisk } = await editor(t);
  await rename(p, "hold", "changed");
  await unsaved(p).waitFor();
  await slow(p);
  await pick(p, "more.psf");
  await button(p, "Save").click();
  await opensAskedOnce(p, "other");
  assert.equal(onDisk(), "changed");
});

// File › Open… reads the flow it picks, so the question has to come first: else Save's edit is replaced by the file as
// it was before.
test("Save from the Open dialog, on the open file itself, shows what was saved", { skip: missing }, async (t) => {
  const { p, onDisk } = await editor(t);
  const opened = p.locator(".toast").filter({ hasText: "Opened same.psf" });
  await opened.waitFor({ state: "detached" }); // the first opening's: the next one says it has been opened again
  await rename(p, "hold", "changed");
  await unsaved(p).waitFor();
  await p.keyboard.press(shortcut("o"));
  await p.locator(".open-file .file-row").filter({ hasText: "same.psf" }).click();
  await p.locator(".open-file").getByRole("button", { name: "Open", exact: true }).click();
  await button(p, "Save").click();
  await button(p, "Don't save").waitFor({ state: "detached" });
  await opened.waitFor();
  await shows(p, "changed");
  assert.equal(await unsaved(p).count(), 0);
  assert.equal(onDisk(), "changed");
});

test("an opening that fails keeps the edit, and asks again next time", { skip: missing }, async (t) => {
  const { p, onDisk } = await editor(t);
  await rename(p, "hold", "changed");
  await unsaved(p).waitFor();
  const read = "**/__paperboat/hub/file?*";
  await p.route(read, (r) => r.abort());
  await pick(p, "more.psf");
  await button(p, "Don't save").click();
  await p.getByText("Can't open more.psf").first().waitFor();
  await row(p, "changed").waitFor();
  assert.equal(await unsaved(p).count(), 1);
  assert.match(await recovery(p), /changed/);
  assert.equal(onDisk(), "hold");
  await p.unroute(read);

  // Its station can't be looked for: the notice, and the edit still there once it is closed.
  const find = "**/__paperboat/station/find?*";
  await p.route(find, (r) => r.abort());
  await pick(p, "more.psf");
  await button(p, "Don't save").click();
  await p.getByRole("button", { name: "Open without a station", exact: true }).waitFor();
  await p.getByRole("button", { name: "Cancel", exact: true }).click();
  await row(p, "changed").waitFor();
  assert.equal(await unsaved(p).count(), 1);
  assert.match(await recovery(p), /changed/);
  await p.unroute(find);

  await pick(p, "more.psf");
  await button(p, "Don't save").click();
  await opensAskedOnce(p, "other");
});

test("New asks once", { skip: missing }, async (t) => {
  const { p, onDisk } = await editor(t);
  await rename(p, "hold", "changed");
  await unsaved(p).waitFor();
  await p.keyboard.press(shortcut("n"));
  await button(p, "Don't save").click();
  await button(p, "Don't save").waitFor({ state: "detached" });
  await row(p, "changed").waitFor({ state: "detached" });
  await p.locator(".pg-flow .fname").filter({ hasText: "untitled.psf" }).waitFor();
  assert.equal(await recovery(p), "");
  assert.equal(onDisk(), "hold");
});

test("a shared flow keeps its unsaved edit until the other flow replaces it", { skip: missing }, async (t) => {
  const { p, file, onDisk } = await editor(t);
  await button(p, "Edit live").click();
  await p.getByText("Live · saved", { exact: true }).waitFor();
  fs.chmodSync(file, 0o444);
  t.after(() => fs.existsSync(file) && fs.chmodSync(file, 0o644));
  await rename(p, "hold", "changed");
  await p.getByText("Not saved · retrying", { exact: true }).waitFor();

  const read = "**/__paperboat/hub/file?*";
  await p.route(read, (r) => r.abort());
  await pick(p, "more.psf");
  await button(p, "Don't save").click();
  await p.getByText("Can't open more.psf").first().waitFor();
  await row(p, "changed").waitFor();
  assert.equal(await liveDraft(p), true, "the edit's draft stays");
  await p.unroute(read);
  // still live: the edit is written once the file can be
  fs.chmodSync(file, 0o644);
  await waitFor("the edit to be written", () => onDisk() === "changed");
  await p.getByText("Live · saved", { exact: true }).waitFor();

  fs.chmodSync(file, 0o444);
  await rename(p, "changed", "again");
  await p.getByText("Not saved · retrying", { exact: true }).waitFor();
  await slow(p);
  await pick(p, "more.psf");
  await button(p, "Don't save").click();
  await opensAskedOnce(p, "other");
  assert.equal(await liveDraft(p), false);
  assert.equal(onDisk(), "changed");
});

test("a flow on another station asks once too; a station that doesn't start keeps the edit", {
  skip: noOtherStation,
}, async (t) => {
  const { p, onDisk } = await editor(t, { tiny: true });
  const asked = leaveAsks(p);
  await rename(p, "hold", "changed");
  await unsaved(p).waitFor();
  const start = "**/__paperboat/station/start?*";
  await p.route(start, (r) => r.abort());
  // the window is on the scratchpad: the flow's station is offered first, and nothing has changed yet
  await pick(p, "tiny.psf");
  await button(p, "Don't save").click();
  await button(p, "Switch").click();
  await p.getByText("Can't start tiny").first().waitFor();
  await row(p, "changed").waitFor();
  assert.equal(await unsaved(p).count(), 1);
  assert.match(await recovery(p), /changed/);
  await p.unroute(start);

  await p.route(start, async (r) => {
    await new Promise((ok) => setTimeout(ok, 1000));
    await r.continue();
  });
  await pick(p, "tiny.psf");
  await button(p, "Don't save").click();
  await button(p, "Switch").click();
  // the window goes to the other station, its flow open
  await p.locator(".pg-flow .fname").filter({ hasText: "tiny.psf" }).waitFor({ timeout: 60000 });
  await p.locator(".pg-flow [data-taken]").waitFor();
  assert.equal(await button(p, "Don't save").count(), 0, "asked a second time");
  assert.deepEqual(asked, [], "the browser asked about the reload the answer brought");
  assert.doesNotMatch(await recovery(p), /changed/);
  assert.equal(onDisk(), "hold");
});

// A flow is recorded as saved a moment after it settles. One opened just then must not get the flow before as that
// record: it would show as changed with no edit, closing it would ask, and Edit live would refuse.
test("a flow opened as the one before is being recorded is not marked changed", { skip: missing }, async (t) => {
  const { p } = await editor(t, { holding: true });
  await p.evaluate(() => ((window as unknown as Held).holding = false));
  await pick(p, "more.psf");
  await shows(p, "other");
  await fire(p);
  assert.equal(await unsaved(p).count(), 0);
  // an edit still counts, the late timer running after it too, and only the edit: Undo takes the mark away
  await rename(p, "other", "changed");
  await unsaved(p).waitFor();
  await fire(p);
  assert.equal(await unsaved(p).count(), 1);
  await p.keyboard.press(shortcut("z"));
  await row(p, "other").waitFor();
  await unsaved(p).waitFor({ state: "detached" });
});

// The same file opened again before it is recorded changes nothing the page holds: it must be recorded all the same,
// else what is recorded as saved is the flow after its next edit, and closing loses that edit without asking. The edit
// here is a block moved by one key: one change, and none that touches a variable.
test("a flow opened again before it is recorded still marks its next edit", { skip: missing }, async (t) => {
  const { p } = await editor(t, { holding: true });
  const opened = p.locator(".toast").filter({ hasText: "Opened same.psf" });
  await opened.waitFor({ state: "detached" }); // the first opening's: the next one says it has been opened again
  await pick(p, "same.psf");
  await opened.waitFor();
  await p.evaluate(() => ((window as unknown as Held).holding = false));
  await fire(p);
  const block = p.locator('.pg-flow .react-flow__node[data-id="u"]');
  const where = () => block.evaluate((n) => (n as HTMLElement).style.transform);
  const before = await where();
  await block.locator(".plate").click();
  await p.keyboard.press("ArrowDown");
  await waitFor("the block to move", async () => (await where()) !== before);
  await unsaved(p).waitFor();
});

// A flow is recorded as saved only a moment after it is on the page, longer on a slow computer, and a person's hand can
// be there first. What it does is a change all the same: it was taken as part of the saved flow, so closing lost it
// without a question, and on a file Save left it out. The record is held here, as long as a press can take to beat it.
test("a change made before a new or opened flow is recorded is still a change", { skip: missing }, async (t) => {
  const { p, file, url } = await editor(t, { holding: true, window: true });
  const block = p.locator('.pg-flow .react-flow__node[data-id="u"]');
  const where = () => block.evaluate((n) => (n as HTMLElement).style.transform);
  const saved = () => (JSON.parse(fs.readFileSync(file, "utf8")) as StationFlow).flow.nodes[1].pos;
  // a block moved on a file just opened: one change, and none that touches a variable
  const before = await where();
  await block.locator(".plate").click();
  await p.keyboard.press("ArrowDown");
  await waitFor("the block to move", async () => (await where()) !== before);
  await unsaved(p).waitFor();
  await names(p, "same.psf");
  // the page's other short timers run again from here (Save has some)
  const hold = (holding: boolean) => p.evaluate((on) => ((window as unknown as Held).holding = on), holding);
  await hold(false);
  await p.keyboard.press(shortcut("s"));
  await unsaved(p).waitFor({ state: "detached" });
  assert.notDeepEqual(saved(), [360, 0], "Save left the change out");
  // and on a new flow
  await hold(true);
  await p.keyboard.press(shortcut("n"));
  await p.locator(".pg-flow .fname").filter({ hasText: "untitled.psf" }).waitFor();
  await button(p, "Variable").click();
  await p.keyboard.press("Escape");
  await unsaved(p).waitFor();
  await names(p, "untitled.psf");
  // and on the new flow a window on a station starts with, which is given longer to settle
  await p.evaluate(() => localStorage.clear());
  await p.goto(url);
  const first = p.locator(".pg-flow .react-flow__node").first();
  await first.waitFor();
  await first.locator(".plate").click();
  await p.keyboard.press("ArrowDown");
  await unsaved(p).waitFor();
});

// A press records a flow that is still being opened as saved. One after the page has the new file's name and before the
// canvas has its blocks recorded the flow before: the file just opened showed as changed, and closing it asked.
test("a key pressed as a file is opened doesn't mark it changed", { skip: missing }, async (t) => {
  const { p } = await editor(t);
  await p.locator(".ws-well").click();
  const other = p.locator(".hub-fly .file-row").filter({ hasText: "more.psf" });
  await other.waitFor();
  await p.evaluate(() => {
    // as on a slow computer: React, which asks the time, finds its turn used up after each thing it does, and so
    // leaves what follows a draw for a later turn
    const now = performance.now.bind(performance);
    let late = 0;
    performance.now = () => now() + (late += 10);
    // and a key in every gap between two turns, for some seconds
    const gaps = new MessageChannel();
    const until = Date.now() + 6000;
    gaps.port1.onmessage = () => {
      window.dispatchEvent(new KeyboardEvent("keydown", { key: "Shift" }));
      if (Date.now() < until) gaps.port2.postMessage(0);
    };
    gaps.port2.postMessage(0);
  });
  await other.dispatchEvent("click");
  await shows(p, "other");
  await p.waitForTimeout(500);
  assert.equal(await unsaved(p).count(), 0);
});

// The window opened on a station starts on its starter, a new flow. Its record as saved waits for all of the starter
// (graph.load, the last the station sends): taken while a slow one was still on its way, it showed as changed. Nor is
// there a canvas before it: a block added to one was gone when the starter came.
test("a slow station's new flow comes with the canvas, not marked changed until it is edited", {
  skip: missing,
}, async (t) => {
  const { p, url } = await editor(t);
  let early = -1;
  await p.routeWebSocket(/localhost/, (ws) => {
    ws.connectToServer().onMessage((m) => {
      const late = typeof m === "string" && JSON.parse(m).type === "graph.load";
      if (!late) return ws.send(m);
      setTimeout(async () => {
        early = await p.locator(".pg-flow .react-flow").count();
        ws.send(m);
      }, 3000);
    });
  });
  await p.goto(url);
  const block = p.locator(".pg-flow .react-flow__node").first();
  await block.waitFor();
  await p.locator(".pg-flow [data-taken]").waitFor();
  assert.equal(early, 0, "a canvas before the station's flow was there");
  assert.equal(await unsaved(p).count(), 0);
  await block.locator(".plate").click();
  await p.keyboard.press("ArrowDown");
  await unsaved(p).waitFor();
});

// A window opened on a file by its address starts on that file, with no offer over it. So what was left unsaved before
// is not its to drop: it is offered by the next window that opens with nothing asked for.
const offered = (p: Page, name: string) => p.getByText(`“${name}” had changes that weren't saved`);

test("a window opened on a file leaves the unsaved work it doesn't offer", { skip: missing }, async (t) => {
  const { p, url, onDisk } = await editor(t);
  await rename(p, "hold", "changed");
  await waitFor("the edit to be kept", async () => (await recovery(p)).includes("changed"));
  await p.goto(`${url}&open=one:more.psf`);
  await shows(p, "other");
  assert.equal(await button(p, "Restore").count(), 0, "nothing is offered over the file asked for");
  // nor is it dropped as this window goes on to another file, or saves one with nothing to save
  await pick(p, "same.psf");
  await shows(p, "hold");
  await p.keyboard.press(shortcut("s"));
  await p.locator(".toast").filter({ hasText: "Saved same.psf" }).waitFor();
  await p.goto(url);
  await offered(p, "same.psf").waitFor();
  await button(p, "Restore").click();
  await shows(p, "changed");
  assert.equal(onDisk(), "hold");
});

test("unsaved work of a window opened on a file is kept beside the older one, each offered in turn", {
  skip: missing,
}, async (t) => {
  const { p, url } = await editor(t);
  await rename(p, "hold", "changed");
  await waitFor("the edit to be kept", async () => (await recovery(p)).includes("changed"));
  await p.goto(`${url}&open=one:more.psf`);
  await shows(p, "other");
  await rename(p, "other", "newer");
  await waitFor("this one to be kept too", async () => (await recovery(p)).includes("newer"));
  assert.match(await recovery(p), /changed/);
  // the newer one first; restored and saved, it goes, and the older one is offered
  await p.goto(url);
  await offered(p, "more.psf").waitFor();
  await button(p, "Restore").click();
  await shows(p, "newer");
  await waitFor("it to be kept again", async () => (await recovery(p)).includes("newer"));
  assert.match(await recovery(p), /changed/);
  await p.keyboard.press(shortcut("s"));
  await button(p, "Replace").click();
  await unsaved(p).waitFor({ state: "detached" });
  assert.doesNotMatch(await recovery(p), /newer/);
  await p.goto(url);
  await offered(p, "same.psf").waitFor();
  await button(p, "Discard").click();
  await waitFor("nothing to be kept", async () => (await recovery(p)) === "");
  await p.reload();
  await p.locator(".pg-flow [data-taken]").waitFor();
  assert.equal(await button(p, "Restore").count(), 0);
});

test("the window hears which flow is unsaved, and saves it when asked (paperboat#698)", {
  skip: missing,
}, async (t) => {
  const { p, file, onDisk } = await editor(t, { window: true });
  assert.deepEqual(await named(p), []);
  await rename(p, "hold", "changed");
  await names(p, "same.psf");
  // a save that fails says why, and the flow is still unsaved
  fs.chmodSync(file, 0o444);
  assert.match(await saveAll(p), /read.only/i);
  assert.deepEqual(await named(p), ["same.psf"]);
  assert.equal(onDisk(), "hold");
  fs.chmodSync(file, 0o644);
  assert.equal(await saveAll(p), "");
  await names(p, "");
  assert.equal(onDisk(), "changed");
  // a new flow has no place yet: Save opens Save as…, and the flow stays unsaved until it is written there
  await p.keyboard.press(shortcut("n"));
  await p.locator(".pg-flow .fname").filter({ hasText: "untitled.psf" }).waitFor();
  assert.deepEqual(await named(p), []);
  await button(p, "Variable").click();
  await p.keyboard.press("Escape");
  await names(p, "untitled.psf");
  assert.equal(await saveAll(p), "");
  const as = p.getByRole("dialog");
  await as.getByRole("textbox").last().waitFor();
  assert.deepEqual(await named(p), ["untitled.psf"]);
  await as.getByRole("textbox").last().fill("new.psf");
  await as.getByRole("textbox").last().press("Enter");
  await names(p, "");
  const written = path.join(path.dirname(file), "new.psf");
  assert.ok(fs.existsSync(written));
  // edited live in its hub, the server saves it: once a change is there, no file is named
  await button(p, "Edit live").click();
  await p.getByText("Live · saved", { exact: true }).waitFor();
  await button(p, "Variable").click();
  await waitFor(
    "the live change",
    () => (JSON.parse(fs.readFileSync(written, "utf8")) as StationFlow).variables!.length === 2,
  );
  await names(p, "");
});

test("a tab asks before it closes on unsaved work, and not again once Don't save leads to another app", {
  skip: missing,
}, async (t) => {
  const malachite = http.createServer((_q, r) => r.end("<!doctype html><title>Malachite</title>"));
  await new Promise<void>((r) => malachite.listen(0, "127.0.0.1", r));
  t.after(() => void malachite.close());
  const there = `http://127.0.0.1:${(malachite.address() as { port: number }).port}`;
  const { p, onDisk } = await editor(t, { other: there });
  const asked = leaveAsks(p);
  await rename(p, "hold", "changed");
  await unsaved(p).waitFor();
  await p.reload();
  assert.deepEqual(asked, ["beforeunload"]);
  // and offers the work back afterwards, as before: restored, it is unsaved again
  await offered(p, "same.psf").waitFor();
  await button(p, "Restore").click();
  await shows(p, "changed");
  await unsaved(p).waitFor();
  await pick(p, "step.md");
  await button(p, "Don't save").click();
  await p.waitForURL((url) => url.href.startsWith(there));
  assert.deepEqual(asked, ["beforeunload"], "the browser asked after the answer");
  assert.equal(onDisk(), "hold");
});
