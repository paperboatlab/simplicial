// Unsaved work belongs to its folder or hub as well as its station: two folders with a file of the same name, opened on
// one page server, never get each other's. What an older version kept says no folder: it comes back as a new flow.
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
const settled = (p: Page) => p.locator(".pg-flow [data-taken]").waitFor();
async function shows(p: Page, variable: string) {
  await row(p, variable).waitFor();
  await settled(p);
}
/** One edit left unsaved, and kept: the open flow's variable gets another name. */
async function rename(p: Page, from: string, to: string) {
  await row(p, from).click();
  const field = p.locator(".vedit input").first();
  await field.fill(to);
  await field.press("Enter");
  await p.keyboard.press("Escape");
  await row(p, to).waitFor();
  await waitFor("the edit to be kept", async () => Object.values(await kept(p)).includes(to));
}
/** What this browser keeps: by its key, the variable that tells which flow it is. */
const kept = (p: Page): Promise<Record<string, string>> =>
  p.evaluate(() =>
    Object.fromEntries(
      Object.entries(localStorage)
        .filter(([key]) => key.startsWith("simplicial.autosave:"))
        .map(([key, s]) => [key.slice("simplicial.autosave:".length), JSON.parse(s).project.variables[0].name]),
    ),
  );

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
    if (name === "live.psf") await save.getByRole("button", { name: "Cancel" }).click();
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
