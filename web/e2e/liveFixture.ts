import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import type { TestContext } from "node:test";
import { chromium, type Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import {
  browser,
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

// Two windows on one hub's flow file, and the helpers liveFlow.test.ts and flowSave.test.ts share.
export const initial: StationFlow = {
  paperboat: 1,
  station: { name: "scratchpad" },
  variables: [{ name: "keep", value: 3, type: "number" }],
  run: { duration: 0.1 },
  ui: { lock: { arrange: true } },
  flow: {
    nodes: [
      { id: "n", type: "constant", params: { value: 7 }, pos: [0, 0], comment: "stays" },
      { id: "d", type: "display", pos: [320, 0] },
      { id: "m", type: "constant", params: { value: 4 }, pos: [0, 230] },
      { id: "e", type: "display", pos: [320, 230] },
    ],
    edges: [
      { from: ["n", "y"], to: ["d", "in"] },
      { from: ["m", "y"], to: ["e", "in"] },
    ],
  },
};

export const node = (p: Page, id: string) => p.locator(`.pg-flow .react-flow__node[data-id="${id}"]`);

export const live = (p: Page, count: number) =>
  p
    .getByText("Live · saved", { exact: true })
    .and(p.getByTitle(` ${count} connected window`))
    .waitFor();

/** The page has taken the opened flow, so a key from here on counts (projectSession.ts), and the flow holds still: its
 *  opening fit is over, and a place read on it stays. */
export async function taken(p: Page) {
  await p.locator(".pg-flow [data-taken]").waitFor({ state: "attached" });
  await p.waitForFunction(async () => {
    const at = () => document.querySelector<HTMLElement>(".pg-flow .react-flow__viewport")?.style.transform;
    const was = at();
    await new Promise((ok) => setTimeout(ok, 100));
    return at() === was;
  });
}
export const wires = (p: Page) => p.locator(".pg-flow .react-flow__edge");
/** Where a block is on the canvas, across. */
export const left = (p: Page, id: string) =>
  node(p, id).evaluate((n) => new DOMMatrix(getComputedStyle(n).transform).e);

/** From now on, what goes out of sight on the canvas, if only for a frame: a block hidden, a wire taken away. */
export async function watchVanished(p: Page) {
  type Watched = Window & { vanished: string[] };
  await p.evaluate(() => {
    const vanished: string[] = ((window as unknown as Watched).vanished = []);
    new MutationObserver((changes) => {
      for (const { target, removedNodes } of changes) {
        const block = (target as Element).closest<HTMLElement>(".react-flow__node");
        if (block?.style.visibility === "hidden") vanished.push(`block ${block.dataset.id}`);
        for (const n of removedNodes)
          if (n instanceof Element && (n.matches(".react-flow__edge") || n.querySelector(".react-flow__edge")))
            vanished.push("wire");
      }
    }).observe(document.querySelector(".pg-flow .react-flow")!, {
      subtree: true,
      childList: true,
      attributeFilter: ["style"],
    });
  });
  return () => p.evaluate(() => (window as unknown as Watched).vanished);
}

/** What a block, or a subsystem's card, is held by: its plate, or its name (keys are beside it). */
export const handle = (p: Page, id: string) => node(p, id).locator(".plate, .block-name").first();

export async function move(p: Page, id: string, dx: number, dy = 0) {
  const box = await handle(p, id).boundingBox();
  assert.ok(box);
  const x = box.x + box.width / 2,
    y = box.y + box.height / 2;
  await p.mouse.move(x, y);
  await p.mouse.down();
  await p.mouse.move(x + dx, y + dy, { steps: 6 });
  await p.mouse.up();
}

export async function setValue(p: Page, id: string, value: string) {
  const n = node(p, id);
  await n.locator(".plate").dblclick();
  const field = n.locator('[aria-label="value"]');
  await field.fill(value);
  await field.press("Enter");
  await p.keyboard.press("Escape");
}

/** `more`: the station's environment on top of the servers'. `program`: its program, the scratchpad by default. */
export async function servers(t: TestContext, seed: StationFlow, more: NodeJS.ProcessEnv = {}, program?: string) {
  const tmp = tempDir("live");
  const folder = path.join(tmp, "one"),
    other = path.join(tmp, "two");
  const file = path.join(folder, "same.psf");
  for (const dir of [folder, other]) {
    fs.mkdirSync(dir);
    fs.writeFileSync(path.join(dir, "same.psf"), JSON.stringify(seed));
  }
  const disk = (): StationFlow => JSON.parse(fs.readFileSync(file, "utf8"));
  const at = (id: string) => disk().flow.nodes.find((n) => n.id === id)!;
  // Only hub discovery is a fixture. The engine serves the app and runs
  // both WebSocket sessions, and writes the actual files.
  const cli = path.join(tmp, "paperboat");
  fs.writeFileSync(
    cli,
    `#!/bin/sh
[ "$*" = "hub list --json" ] || exit 1
echo '${JSON.stringify(
      makeHubs([
        { id: "one", path: folder },
        { id: "two", path: other },
      ]),
    )}'
`,
    { mode: 0o755 },
  );
  // Station records of its own. sandbox.sh gives a whole run one folder for them, where a window that opens a flow
  // without a station may go to another test file's scratchpad
  const records = { PAPERBOAT_BIN: cli, PAPERBOAT_RUNTIME_DIR: path.join(tmp, "run") };
  const env = testEnv(tmp, records);
  const web = await port(),
    station = await port(),
    second = await port();
  const base = `http://127.0.0.1:${web}`;
  const url = `${base}/?station=ws://localhost:${station}&open=one:same.psf`;
  const headers = { "X-Paperboat-Page": "1", "Content-Type": "application/json" };
  const server = spawnServer(web, folder, env);
  const kids = [
    server,
    spawnStation(station, folder, { ...env, ...more }, program),
    spawnServer(second, other, testEnv(path.join(tmp, "separate"), records)),
  ];
  t.after(() => stopAll(kids).then(() => removeTemp(tmp)));
  // a station is found by its record, which it writes once it listens
  const record = path.join(records.PAPERBOAT_RUNTIME_DIR, `station-${station}.json`);
  await Promise.all([waitForServer(web), waitForServer(second), waitFor("the station", () => fs.existsSync(record))]);
  return { file, disk, at, url, web, station, second, base, headers, server, kids, folder, other, env };
}

/** For each window on the station: the last run it was told the start and the end of (`run.started`, `run.finished`,
 *  as they arrive), "" before one. A window that has closed the flow is told of neither. */
const told = new WeakMap<Page, { started: string; ended: string }>();
function runsOf(p: Page, station: string) {
  p.on("websocket", (ws) => {
    if (!ws.url().includes(station)) return;
    const seen = told.get(p) ?? { started: "", ended: "" };
    told.set(p, seen);
    ws.on("framereceived", ({ payload }) => {
      if (typeof payload !== "string" || !/"run\.(started|finished)"/.test(payload)) return;
      const message = JSON.parse(payload) as { type: string; run: string };
      if (message.type === "run.started") seen.started = message.run;
      if (message.type === "run.finished") seen.ended = message.run;
    });
  });
}

/** Run on `p`, to its end here and in every other window told of it: a window is locked for a run until it has seen it
 *  end, and an edit key there does nothing. */
export async function run(p: Page) {
  // the key does nothing before the page can run: while it opens, after a reload, or in a run it has not seen end
  await p.locator('.run-player button[aria-label="Run"]:enabled').waitFor({ state: "attached" });
  const mine = told.get(p)!;
  const before = mine.ended;
  await p.keyboard.press(shortcut("r"));
  await waitFor("this run to end", () => mine.ended !== before);
  await p.locator(".run-status.status-done, .run-status.status-failed").first().waitFor();
  const windows = p
    .context()
    .browser()!
    .contexts()
    .flatMap((c) => c.pages());
  for (const other of windows) {
    const seen = told.get(other);
    if (other === p || seen?.started !== mine.ended) continue;
    await waitFor("the run's end in another window", () => seen.ended === mine.ended);
    await other.locator(".run-status.status-running").waitFor({ state: "detached" });
  }
}

export async function windows(t: TestContext, seed: StationFlow, station: NodeJS.ProcessEnv = {}, program?: string) {
  const running = await servers(t, seed, station, program);
  const [bin, args] = browser()!;
  const chrome = await chromium.launch({ executablePath: bin, args });
  t.after(() => chrome.close());
  const errors: string[] = [];
  async function fresh() {
    const p = await (await chrome.newContext({ viewport: { width: 1440, height: 900 } })).newPage();
    p.setDefaultTimeout(12000);
    p.on("pageerror", (e) => errors.push(e.message));
    runsOf(p, `localhost:${running.station}`);
    return p;
  }
  const [a, b] = await Promise.all([fresh(), fresh()]);
  return { ...running, a, b, errors, fresh };
}

export const pairFlow: StationFlow = {
  ...initial,
  flow: {
    nodes: [
      { id: "x", type: "constant", params: { value: 12 }, pos: [0, 0], comment: "stays" },
      { id: "u", type: "display", pos: [360, 0] },
      { id: "y", type: "constant", params: { value: 34 }, pos: [0, 220] },
    ],
    edges: [{ from: ["x", "y"], to: ["u", "in"] }],
  },
};

export const button = (p: Page, name: string | RegExp) =>
  p.getByRole("button", { name, exact: typeof name === "string" });

export const draft = (p: Page) =>
  p.evaluate(() => Object.entries(sessionStorage).find(([key]) => key.includes("live-flow"))?.[1]);

export async function draftDocument(p: Page): Promise<StationFlow> {
  const stored = await draft(p);
  assert.ok(stored);
  return JSON.parse(stored).document;
}

export async function pair(t: TestContext, seed = pairFlow, subsystem?: string, station?: string) {
  const editors = await windows(t, seed, {}, station);
  if (subsystem) fs.writeFileSync(path.join(editors.folder, "part.pss"), subsystem);
  const { a, b, url, errors } = editors;
  await Promise.all(
    [a, b].map(async (p) => {
      await p.goto(url);
      await node(p, "x").waitFor();
      await taken(p);
      await button(p, "Edit live").click();
      await live(p, 2);
    }),
  );
  t.after(() => assert.deepEqual(errors, []));
  return editors;
}

export function binding(name: string): StationFlow {
  const doc = structuredClone(pairFlow);
  Object.assign(doc.flow, { extension: { visible: true } });
  doc.variables = [
    { name, value: 52, type: "number", note: "keep me" },
    { name: "twice", type: "number", expr: `${name} * 2` },
  ];
  doc.flow.nodes[0].params = { value: { var: name } };
  doc.flow.nodes[2].params = { value: { expr: `twice - ${name}` } };
  return doc;
}

export const row = (p: Page, name: string) =>
  p.locator(".var-row-head").filter({ has: p.getByText(name, { exact: true }) });

export async function rename(p: Page, from: string, to: string) {
  if ((await row(p, from).getAttribute("aria-expanded")) !== "true") await row(p, from).click();
  const name = p.locator(".vedit input").first();
  assert.equal(await name.inputValue(), from);
  await name.fill(to);
  await name.press("Enter");
  await p.keyboard.press("Escape");
}

export function masked(name: string, shadow: boolean) {
  const doc = binding(name);
  const local = shadow ? "hold" : "localGain";
  doc.flow.nodes.push({ id: "v", type: "display", pos: [360, 220] });
  doc.flow.nodes[2].params = { value: { var: local } };
  doc.flow.edges.push({ from: ["y", "y"], to: ["v", "in"] });
  doc.flow.edges[0].points = [[222, 32]];
  doc.flow.groups = [
    {
      id: "inner",
      kind: "subsystem",
      label: "Control",
      nodes: ["y"],
      pos: [-45, 175],
      collapsed: false,
      mask: [{ name: local, type: "number", value: 19 }],
      ...(shadow ? {} : { values: { localGain: { var: name } } }),
    },
  ];
  return doc;
}

export async function displays(p: Page) {
  await p.bringToFront();
  await taken(p); // a flow just opened: the key waits for it
  await run(p);
  const outputs = p.locator(".display output");
  // the run's status can be drawn before its values (`–` until then): kept are the values of the read that had both,
  // not of a later one
  let values: string[] = [];
  await waitFor("two displays' values", async () => {
    values = await outputs.allTextContents();
    return values.length === 2 && !values.includes("–");
  });
  await p.keyboard.press("Alt+2");
  return values;
}

export function annotated(name: string, direct = false) {
  const doc = masked(name, false);
  Object.assign(doc, { extra: { title: "retained" } });
  Object.assign(doc.flow.nodes[0], { ext: 37 });
  Object.assign(doc.flow.edges[0], { tag: "signal" });
  if (direct) {
    delete doc.flow.groups;
    doc.flow.nodes[2].params = { value: { expr: `twice - ${name}` } };
  }
  return doc;
}

export async function ordinary(t: TestContext, seed: StationFlow) {
  const w = await windows(t, seed);
  t.after(() => assert.deepEqual(w.errors, []));
  await w.a.goto(w.url);
  await node(w.a, "x").waitFor();
  await taken(w.a);
  return w;
}

export const fileReply = (p: Page) =>
  p.waitForResponse((r) => r.request().method() === "POST" && r.url().includes("/hub/file?"));

export async function save(p: Page, disk: () => StationFlow, expected: StationFlow) {
  const before = disk();
  const reply = fileReply(p);
  await p.keyboard.press(shortcut("s"));
  const r = await reply;
  assert.equal(r.status(), 200);
  const body = r.request().postDataJSON();
  assert.deepEqual(body.before, before);
  assert.deepEqual(JSON.parse(body.text), expected);
  assert.deepEqual(disk(), expected);
  await p.locator(".pg-flow .dirty").waitFor({ state: "hidden" });
}

export function gate() {
  let resolve!: () => void;
  const promise = new Promise<void>((done) => {
    resolve = done;
  });
  return { promise, resolve };
}

// Hold delivery after the real server has replaced the file or refused it.
export async function duringSave(
  p: Page,
  edit: () => Promise<void>,
  receipt: "success" | "refused" | "lost" = "success",
) {
  let held = false;
  const release = gate();
  await p.route(
    "**/__paperboat/hub/file?*",
    async (route) => {
      const response = await route.fetch();
      held = true;
      await release.promise;
      if (receipt === "lost") return route.abort();
      await route.fulfill({ response });
    },
    { times: 1 },
  );
  // Reload can cancel the request during the edit itself.
  const lost =
    receipt === "lost"
      ? p.waitForEvent("requestfailed", (r) => r.method() === "POST" && r.url().includes("/hub/file?"))
      : undefined;
  let reply;
  await p.keyboard.press(shortcut("s"));
  try {
    await waitFor("server to finish the intercepted Save", () => held, 12_000);
    await edit();
    await p.waitForTimeout(350);
    // Start the delivery timeout only when the test is ready to release the reply.
    reply = lost ?? fileReply(p);
  } finally {
    release.resolve();
  }
  const response = await reply;
  if ("status" in response) assert.equal(response.status(), receipt === "refused" ? 403 : 200);
  await p.waitForTimeout(400);
  return JSON.parse(("status" in response ? response.request() : response).postDataJSON().text);
}

/** Where the hub's unsaved work is kept, each window's with its id after it, and where an older version kept all of it. */
const KEPT = "simplicial.autosave:scratchpad:hub:one:window:";
export const KEPT_BEFORE = "simplicial.autosave:scratchpad";

/** The key of the hub's unsaved work, "" when there is none. */
export const keptKey = (p: Page) =>
  p.evaluate((at) => {
    const keys = Object.keys(localStorage).filter((key) => key.startsWith(at));
    if (keys.length > 1) throw new Error(`more than one window's is kept: ${keys}`);
    return keys[0] ?? "";
  }, KEPT);
export const autosave = async (p: Page): Promise<StationFlow | undefined> =>
  p.evaluate((key) => JSON.parse(localStorage.getItem(key) ?? "null")?.project, await keptKey(p));

export async function restoreDraft(p: Page, expected: StationFlow) {
  await p.reload();
  await button(p, "Restore").click();
  await node(p, "x").waitFor();
  await p.locator(".pg-flow .dirty").waitFor();
  await p.waitForTimeout(300);
  assert.deepEqual(await autosave(p), expected);
}

export const subsystem = JSON.stringify({
  paperboat: 1,
  kind: "subsystem",
  name: "part",
  params: [
    { name: "hold", type: "number", value: 19 },
    { name: "localGain", type: "number", value: 1 },
  ],
  flow: { nodes: [{ id: "y", type: "constant", params: { value: { var: "localGain" } }, pos: [0, 0] }], edges: [] },
});

export const linked = (name: string) => {
  const doc = annotated(name);
  Object.assign(doc.flow, { custom: "alive" });
  doc.flow.nodes.splice(2, 1);
  doc.flow.edges[1].from[0] = "inner/y";
  doc.flow.groups = [
    {
      id: "inner",
      kind: "subsystem",
      nodes: [],
      pos: [0, 220],
      source: { name: "part", path: "part.pss" },
      values: { hold: { var: name }, localGain: { expr: "hold + 1" } },
    },
  ];
  return doc;
};

/** A wait nothing else limits (a promise of the test's own, a request it makes): past 12 s it fails, naming it. */
export async function within<T>(what: string, wait: Promise<T>): Promise<T> {
  let timer: NodeJS.Timeout | undefined;
  const late = new Promise<never>((_, reject) => {
    timer = setTimeout(reject, 12_000, new Error(`waited 12 s for ${what}`));
  });
  try {
    return await Promise.race([wait, late]);
  } finally {
    clearTimeout(timer);
  }
}

export const ask = (url: string, init?: RequestInit) =>
  within(`an answer to ${init?.method ?? "GET"} ${url}`, fetch(url, init));
