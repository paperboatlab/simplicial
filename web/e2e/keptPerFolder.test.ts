// Unsaved work belongs to its folder or hub as well as its station: two folders with a file of the same name, opened on
// one page server, never get each other's. In one folder each window keeps its own, and is given no living window's. What
// an older version kept says no folder: it comes back as a new flow.
import assert from "node:assert/strict";
import fs from "node:fs";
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
} from "./harness.ts";
import { shortcut } from "./shortcuts.ts";
import { Services } from "./stationFixture.ts";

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
const variableOf = (file: string) => (JSON.parse(fs.readFileSync(file, "utf8")) as StationFlow).variables![0].name;

const row = (p: Page, name: string) => p.locator(".var-row-head").filter({ has: p.getByText(name, { exact: true }) });
const button = (p: Page, name: string) => p.getByRole("button", { name, exact: true });
const offer = (p: Page) => p.getByRole("dialog", { name: "Restore your last session?" });
/** The question about the unsaved work of the file `name`. */
const offered = (p: Page, name: string) => offer(p).getByText(`“${name}” had changes that weren't saved`);
const settled = (p: Page) => p.locator(".pg-flow [data-taken]").waitFor();
async function shows(p: Page, variable: string) {
  await row(p, variable).waitFor();
  await settled(p);
}
/** It has opened, and asks nothing about unsaved work. */
async function asksNothing(p: Page) {
  await settled(p);
  await p.waitForTimeout(600); // a question comes just after, and the next one 0.4 s after an answer
  assert.equal(await offer(p).count(), 0);
}
/** One edit left unsaved, and kept: the open flow's variable gets another name. */
async function rename(p: Page, from: string, to: string) {
  if ((await row(p, from).getAttribute("aria-expanded")) !== "true") await row(p, from).click();
  const field = p.locator(".vedit input").first();
  await field.fill(to);
  await field.press("Enter");
  await p.keyboard.press("Escape");
  await row(p, to).waitFor();
  await waitFor("the edit to be kept", async () =>
    Object.values(await kept(p))
      .join(" ")
      .split(" ")
      .includes(to),
  );
}
/** What this browser keeps: for each station and place, the variables that tell which flows, in their order. */
const kept = async (p: Page): Promise<Record<string, string>> => {
  const all = await p.evaluate(() =>
    Object.entries(localStorage)
      .filter(([key]) => key.startsWith("simplicial.autosave:"))
      .map(([key, s]) => [key.slice("simplicial.autosave:".length), JSON.parse(s).project.variables[0].name as string]),
  );
  const places: Record<string, string[]> = {};
  for (const [key, name] of all) (places[key.replace(/:window:[\w.-]+$/, "")] ??= []).push(name);
  return Object.fromEntries(Object.entries(places).map(([place, names]) => [place, names.sort().join(" ")]));
};

/** Leaves `variable`'s flow in this browser as an older version kept it: once per station, with no word of its folder. */
const keepAsBefore = (p: Page, variable: string) =>
  p.evaluate(
    (project) =>
      localStorage.setItem(
        "simplicial.autosave:scratchpad",
        JSON.stringify({ name: "live.psf", savedAt: Date.now(), copyOnly: false, project }),
      ),
    flow(variable),
  );

/** One page server and one browser over a folder, `bench`, another, `rig`, and the hub Furuta Lab, each with its own
 *  live.psf (their variables `hold`, `spin` and `other`); `bench` also with more.psf (`more`). */
async function folders(t: TestContext) {
  const tmp = tempDir("kept");
  const [bench, rig, hub] = ["bench", "rig", "furuta"].map((n) => path.join(tmp, n));
  const put = (dir: string, name: string, variable: string) => {
    fs.mkdirSync(dir, { recursive: true });
    fs.writeFileSync(path.join(dir, name), JSON.stringify(flow(variable)));
  };
  put(bench, "live.psf", "hold");
  put(bench, "more.psf", "more");
  put(rig, "live.psf", "spin");
  put(hub, "live.psf", "other");
  fs.mkdirSync(path.join(hub, ".paperboat"));
  fs.writeFileSync(path.join(hub, ".paperboat/hub.toml"), `schema = 3\nid = "furuta"\nname = "Furuta Lab"\n`);
  const cli = path.join(tmp, "paperboat");
  const list = JSON.stringify([{ id: "furuta", name: "Furuta Lab", path: hub }]);
  fs.writeFileSync(cli, `#!/bin/sh\n[ "$*" = "hub list --json" ] || exit 1\necho '${list}'\n`, { mode: 0o755 });
  const env = testEnv(tmp, { PAPERBOAT_BIN: cli });
  const web = await port(),
    station = await port();
  const base = `http://127.0.0.1:${web}`;
  const sv = new Services();
  sv.children.push(spawnServer(web, bench, env), spawnStation(station, bench, env));
  t.after(() => sv.end(undefined, env, bench).then(() => removeTemp(tmp)));
  await waitForServer(web);
  const [bin, args] = browser()!;
  const chrome = await chromium.launch({ executablePath: bin, args });
  t.after(() => chrome.close());
  const context = await chrome.newContext({ viewport: { width: 1440, height: 900 } });
  context.setDefaultTimeout(12_000);
  const errors: string[] = [];
  t.after(() => assert.deepEqual(errors, []));
  /** The server works in `to` from now on, as `simplicial <folder>` on it makes it. */
  const work = async (to: { folder: string } | { hub: string } | Record<string, never>) => {
    const r = await fetch(`${base}/__paperboat/workspace`, {
      method: "POST",
      headers: { "X-Paperboat-Page": "1", "Content-Type": "application/json" },
      body: JSON.stringify(to),
    });
    assert.equal(r.status, 200);
  };
  /** A window on what the server works in; `open`: on that file of it. */
  const at = async (open?: string, more = "") => {
    const p = await context.newPage();
    p.on("pageerror", (e) => errors.push(e.message));
    await p.goto(`${base}/?station=ws://localhost:${station}${open ? `&open=:${open}` : ""}${more}`);
    return p;
  };
  return { bench, rig, hub, work, at };
}

test("a folder's unsaved work is not another's, whose file has the same name, and waits for its own", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { bench, hub, work, at } = await folders(t);
  const benchKey = `scratchpad:folder:${bench}`;
  let p = await at("live.psf");
  await shows(p, "hold");
  await rename(p, "hold", "changed");
  await p.close();

  // the hub: nothing is offered, and its own live.psf is edited, saved and left unsaved again, all apart from the folder's
  await work({ hub: "furuta" });
  p = await at();
  await settled(p);
  assert.equal(await offer(p).count(), 0, "the folder's work is not the hub's");
  assert.deepEqual(await kept(p), { [benchKey]: "changed" });
  await p.locator(".ws-well").click();
  await p.locator(".hub-fly .file-row").filter({ hasText: "live.psf" }).dispatchEvent("click");
  await shows(p, "other");
  await rename(p, "other", "saved");
  assert.deepEqual(await kept(p), { [benchKey]: "changed", "scratchpad:hub:furuta": "saved" });
  await p.keyboard.press(shortcut("s"));
  await waitFor("the hub's file to be saved", () => variableOf(path.join(hub, "live.psf")) === "saved");
  await p.locator(".pg-flow .dirty").waitFor({ state: "hidden" });
  assert.deepEqual(await kept(p), { [benchKey]: "changed" }, "saving here clears only what is kept here");

  // back in the folder, in the same window: its work is offered there, and comes back
  await p.keyboard.press(shortcut("Shift+o"));
  await p.locator('[data-help="simplicial.dialog.open-folder"] input').fill(bench);
  await p.keyboard.press("Enter");
  await offer(p).waitFor();
  assert.match(await offer(p).innerText(), /“live\.psf” had changes that weren't saved/);
  await button(p, "Restore").click();
  await shows(p, "changed");
  assert.equal(await p.locator(".pg-flow .fname").innerText(), "live.psf");
  await p.close();

  // and is still the folder's in a window opened later, until it is discarded
  p = await at();
  await offer(p).waitFor();
  await button(p, "Discard").click();
  await offer(p).waitFor({ state: "detached" });
  assert.deepEqual(await kept(p), {});
  assert.equal(variableOf(path.join(bench, "live.psf")), "hold");
  assert.equal(variableOf(path.join(hub, "live.psf")), "saved");
});

test("a file opened in another folder brings that folder's unsaved work back too, rather than dropping it", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { bench, rig, work, at } = await folders(t);
  let p = await at("live.psf");
  await shows(p, "hold");
  await rename(p, "hold", "changed");
  await p.close();
  await work({ folder: rig });
  p = await at("live.psf");
  await shows(p, "spin");
  assert.equal(await offer(p).count(), 0);
  await p.keyboard.press(shortcut("o"));
  await p.getByLabel("The file's path").fill(path.join(bench, "more.psf"));
  await p.keyboard.press("Enter");
  await offer(p).waitFor();
  await shows(p, "more");
  await button(p, "Not now").click();
  assert.deepEqual(await kept(p), { [`scratchpad:folder:${bench}`]: "changed" });
});

test("a window with no folder keeps its own, and is given no folder's", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { bench, work, at } = await folders(t);
  let p = await at("live.psf");
  await shows(p, "hold");
  await rename(p, "hold", "changed");
  await p.close();
  await work({});
  p = await at();
  await settled(p);
  assert.equal(await offer(p).count(), 0);
  // a new variable on the starter: a flow with no file, in no folder
  await p.evaluate((project) => {
    localStorage.setItem(
      "simplicial.autosave:scratchpad",
      JSON.stringify({ name: "Untitled", savedAt: Date.now(), copyOnly: false, placed: true, project }),
    );
  }, flow("loose"));
  await p.reload();
  await offer(p).waitFor();
  await button(p, "Restore").click();
  await shows(p, "loose");
  await p.close();
  await work({ folder: bench });
  p = await at();
  await offer(p).waitFor();
  await button(p, "Restore").click();
  await shows(p, "changed");
  assert.deepEqual(await kept(p), { [`scratchpad:folder:${bench}`]: "changed", scratchpad: "loose" });
});

test("what an older version kept, with no folder, comes back as a new flow: Save asks where to", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { hub, work, at } = await folders(t);
  await work({ hub: "furuta" });
  let p = await at();
  await settled(p);
  await keepAsBefore(p, "changed");
  const save = p.getByRole("dialog", { name: "Save the flow as" });
  for (const name of ["live.psf", "Untitled"]) {
    await p.reload();
    await offer(p).waitFor();
    assert.ok((await offer(p).innerText()).includes(`“${name}”`));
    await button(p, "Restore").click();
    await shows(p, "changed");
    assert.equal(await p.locator(".pg-flow .fname").innerText(), "untitled.psf");
    await waitFor("it to be kept here", async () => (await kept(p))["scratchpad:hub:furuta"] === "changed");
    assert.deepEqual(await kept(p), { "scratchpad:hub:furuta": "changed" }, "in this place only, from now on");
    // Save asks where to, and has not picked the hub's file of that name
    await p.keyboard.press(shortcut("s"));
    await save.waitFor();
    await save.locator('[role="treeitem"][data-path="live.psf"]').waitFor();
    assert.equal(await save.getByRole("button", { name: "Replace" }).count(), 0);
    if (name === "live.psf") await save.getByRole("button", { name: "Close", exact: true }).click();
  }
  await save.getByLabel("File name").fill("recovered");
  await save.getByRole("button", { name: "Save", exact: true }).click();
  await waitFor("the copy", () => fs.existsSync(path.join(hub, "recovered.psf")));
  await p.locator(".pg-flow .dirty").waitFor({ state: "hidden" });
  assert.equal(variableOf(path.join(hub, "recovered.psf")), "changed");
  assert.equal(variableOf(path.join(hub, "live.psf")), "other");
  assert.deepEqual(await kept(p), {});
  p = await at();
  await settled(p);
  assert.equal(await offer(p).count(), 0);
});

test("an example's window is given no folder's work, and leaves an older version's for a window that can save it", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { bench, rig, hub, work, at } = await folders(t);
  let p = await at("live.psf");
  await shows(p, "hold");
  await rename(p, "hold", "changed");
  await p.close();
  await work({ folder: rig });
  const example = "&example=simplicial/00-loop&name=00%20Loop";
  p = await at(undefined, example);
  await settled(p);
  assert.equal(await offer(p).count(), 0);
  await keepAsBefore(p, "older");
  await p.reload();
  await offer(p).waitFor();
  await button(p, "Restore").click();
  await shows(p, "older");
  await waitFor("it to be kept", async () => Object.keys(await kept(p)).length === 3);
  assert.deepEqual(await kept(p), {
    scratchpad: "older",
    [`scratchpad:folder:${bench}`]: "changed",
    [`scratchpad:folder:${rig}`]: "older",
  });
  await p.close();
  await work({ hub: "furuta" });
  p = await at();
  await offer(p).waitFor();
  await button(p, "Restore").click();
  await shows(p, "older");
  assert.equal(variableOf(path.join(hub, "live.psf")), "other");
});

test("two windows of one folder each keep their own unsaved work, and both are offered", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { bench, at } = await folders(t);
  const benchKey = `scratchpad:folder:${bench}`;
  const a = await at("live.psf");
  const b = await at("more.psf");
  await shows(a, "hold");
  await shows(b, "more");
  await rename(a, "hold", "left");
  await rename(b, "more", "right");
  await rename(a, "left", "leftmost"); // each goes on in its turn
  assert.deepEqual(await kept(a), { [benchKey]: "leftmost right" });
  await a.close();
  await b.close();

  // the newest first; what is not taken now is asked about next, and waits for the next window
  const c = await at();
  await offered(c, "live.psf").waitFor();
  await button(c, "Not now").click();
  await offered(c, "more.psf").waitFor();
  await button(c, "Restore").click();
  await shows(c, "right");
  const d = await at();
  await offered(d, "live.psf").waitFor();
  await button(d, "Restore").click();
  await shows(d, "leftmost");
  assert.deepEqual(await kept(d), { [benchKey]: "leftmost right" });
});

test("work of a window that is still there is offered to no other one, until it saves it or crashes", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { bench, at } = await folders(t);
  const benchKey = `scratchpad:folder:${bench}`;
  const a = await at("live.psf");
  await shows(a, "hold");
  await rename(a, "hold", "left");
  const b = await at("more.psf");
  await shows(b, "more");
  await rename(b, "more", "right");
  await b.keyboard.press(shortcut("s"));
  await b.locator(".pg-flow .dirty").waitFor({ state: "hidden" });
  assert.deepEqual(await kept(b), { [benchKey]: "left" }, "a save clears only its own window's");
  await b.close();
  // a new window, and a copy of the first one's tab, which starts with all that tab keeps for itself
  const c = await at();
  await asksNothing(c);
  await c.close();
  const [copy] = await Promise.all([
    a.waitForEvent("popup"),
    a.evaluate(() => {
      const url = new URL(location.href);
      url.searchParams.delete("open");
      window.open(url);
    }),
  ]);
  await asksNothing(copy);
  await copy.close();

  // The first window goes with no word to its page: its process is ended. Not with chrome://crash or Page.crash: the
  // browser says that a page crashed only once the system has written the dead process's core dump, which took 7 s on a
  // busy machine. The page answers first, so a window that stands still fails here, not as a crash that never came.
  await a.waitForFunction(() => true);
  const crashed = a.waitForEvent("crash", { timeout: 0 }); // as long as the test may take
  void a.goto("chrome://kill").catch(() => {});
  await crashed;
  const d = await at();
  await offered(d, "live.psf").waitFor();
  await button(d, "Restore").click();
  await shows(d, "left");
  assert.deepEqual(await kept(d), { [benchKey]: "left" });
});

test("a window that is reloaded is asked about its own work first", { skip: missing, timeout: 120_000 }, async (t) => {
  const { bench, at } = await folders(t);
  const a = await at();
  await settled(a);
  await a.locator(".ws-well").click();
  await a.locator(".hub-fly .file-row").filter({ hasText: "live.psf" }).dispatchEvent("click");
  await shows(a, "hold");
  await rename(a, "hold", "left");
  const b = await at("more.psf");
  await shows(b, "more");
  await rename(b, "more", "right");
  await b.close();
  await a.reload();
  await offered(a, "live.psf").waitFor();
  // a window opened meanwhile is asked about other work than the one being asked about here
  const c = await at();
  await offered(c, "more.psf").waitFor();
  await button(c, "Not now").click();
  await offer(c).waitFor({ state: "detached" });
  await asksNothing(c);
  await c.close();
  await button(a, "Not now").click();
  await offered(a, "more.psf").waitFor();
  await button(a, "Discard").click();
  await offer(a).waitFor({ state: "detached" });
  await asksNothing(a);
  // what it did not take now is not written over by what it does next
  await a.locator(".ws-well").click();
  await a.locator(".hub-fly .file-row").filter({ hasText: "more.psf" }).dispatchEvent("click");
  await shows(a, "more");
  await rename(a, "more", "next");
  assert.deepEqual(await kept(a), { [`scratchpad:folder:${bench}`]: "left next" });
});

test("work of an older version is offered each on its own, and only what was offered 90 days ago is dropped", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { bench, at } = await folders(t);
  const benchKey = `scratchpad:folder:${bench}`;
  let p = await at();
  await asksNothing(p);
  await p.evaluate(
    ({ key, flows }) => {
      const day = 24 * 3600 * 1000;
      const now = Date.now();
      const work = (name: string, days: number) => ({
        name: `${name}.psf`,
        savedAt: now - days * day,
        placed: true,
        copyOnly: false,
        project: flows[name],
      });
      localStorage.setItem(key, JSON.stringify({ ...work("one", 1), older: work("two", 2) }));
      localStorage.setItem(`${key}:window:gone.1`, JSON.stringify(work("long", 200)));
      localStorage.setItem(`${key}:window:gone.2`, JSON.stringify({ ...work("past", 200), offered: now - 91 * day }));
    },
    {
      key: `simplicial.autosave:${benchKey}`,
      flows: Object.fromEntries(["one", "two", "long", "past"].map((name) => [name, flow(name)])),
    },
  );
  await p.close();
  p = await at();
  await offered(p, "one.psf").waitFor();
  const place = (await button(p, "Discard").boundingBox())!;
  await p.mouse.dblclick(place.x + place.width / 2, place.y + place.height / 2); // discards one, not the next too
  for (const name of ["two.psf", "long.psf"]) {
    await offered(p, name).waitFor();
    await button(p, "Not now").click();
  }
  await offer(p).waitFor({ state: "detached" });
  await asksNothing(p);
  assert.deepEqual(await kept(p), { [benchKey]: "long two" });
  await p.close();
  p = await at();
  await offered(p, "two.psf").waitFor();
  await button(p, "Not now").click();
  await offered(p, "long.psf").waitFor(); // offered for the first time a moment ago
});
