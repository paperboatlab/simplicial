// The host's own window beside a real `paperboat share` of its hub: while the share runs, the window's live flow and
// presence are the share's, so there is one live copy of the file. The share is the one in the Paperboat source the
// engine is built from (engine/cmake/pins.cmake), with its dependencies installed; Malachite is not under test.
import assert from "node:assert/strict";
import { type ChildProcess, execFileSync, spawn } from "node:child_process";
import fs from "node:fs";
import http from "node:http";
import os from "node:os";
import path from "node:path";
import { type TestContext, test } from "node:test";
import { pathToFileURL } from "node:url";
import { chromium, type Locator, type Page } from "playwright-core";
import type { GraphNode, StationFlow } from "../src/protocol.ts";
import {
  BUILD,
  ENGINE,
  STATION,
  browser,
  endsWithUs,
  exited,
  missing,
  port,
  removeTemp,
  running,
  sleep,
  spawnServer,
  spawnStation,
  stopAll,
  tempDir,
  testEnv,
  waitFor,
  waitForServer,
} from "./harness.ts";
import { button, handle, live, move, node, setValue, subsystem, taken, wires } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";
import { HOST, packStation, writeFlow } from "./stationFixture.ts";

/** The Paperboat source the engine was built from: the checkout the configure was told to take, or the pinned one. */
function source() {
  const cache = path.join(BUILD, "CMakeCache.txt");
  const told =
    fs.existsSync(cache) &&
    /^FETCHCONTENT_SOURCE_DIR_PAPERBOAT_SRC:\w+=(.+)$/m.exec(fs.readFileSync(cache, "utf8"))?.[1];
  return told || path.join(BUILD, "_deps/paperboat_src-src");
}
const skip =
  missing ||
  (fs.existsSync(path.join(source(), "node_modules/@paperboat/client"))
    ? false
    : `no paperboat share (npm ci --workspace=@paperboat/share in ${source()})`);

const HUB = { id: "h_lab", name: "Furuta Lab" };
const CODE = "j".repeat(25);
const seed: StationFlow = {
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration: 0.1 },
  flow: {
    nodes: [
      { id: "a", type: "constant", params: { value: 1 }, pos: [0, 0] },
      { id: "b", type: "constant", params: { value: 2 }, pos: [0, 180] },
      { id: "c", type: "constant", params: { value: 3 }, pos: [0, 360] },
      { id: "d", type: "display", pos: [320, 0] },
    ],
    edges: [{ from: ["a", "y"], to: ["d", "in"] }],
  },
};

/** Ends the package stations the page server on `web` started. */
async function stopHosts(web: number, env: NodeJS.ProcessEnv) {
  const listed = await fetch(`http://127.0.0.1:${web}/__paperboat/stations`, { headers: { "X-Paperboat-Page": "1" } });
  for (const { port: at, engine } of (await listed.json()) as { port: number; engine: string }[])
    if (engine !== "scratchpad") execFileSync(ENGINE, ["stop", String(at)], { env, stdio: "ignore" });
}

/** A hub with one flow, its host's page server and station, and a browser. `share` starts `paperboat share` of it.
 *  `more`: what else the page server's environment has. */
async function lab(t: TestContext, more: NodeJS.ProcessEnv = {}) {
  const tmp = tempDir("host-share");
  const root = path.join(tmp, HUB.name);
  const home = path.join(tmp, "home");
  // the share's socket goes in here, and a socket's path is 103 bytes at most: not under this test's long folder
  const run = fs.mkdtempSync(path.join(os.tmpdir(), "s-"));
  const put = (file: string, text: string, mode = 0o644) => {
    fs.mkdirSync(path.dirname(file), { recursive: true });
    fs.writeFileSync(file, text, { mode });
  };
  put(path.join(root, ".paperboat/hub.toml"), `schema = 3\nid = "${HUB.id}"\nname = "${HUB.name}"\n`);
  put(path.join(root, "flow.psf"), JSON.stringify(seed));
  // what the share takes of Malachite, and a Simplicial installed where it looks: this build's two programs
  const malachite = path.join(home, "apps/malachite/server");
  put(
    path.join(malachite, "hub.ts"),
    `export const peek = () => (${JSON.stringify(HUB)});\nexport const exampleAbove = () => undefined;\n`,
  );
  put(
    path.join(malachite, "shareCode.ts"),
    `export const ensureCode = () => "${CODE}";\nexport const readCode = ensureCode;\n` +
      `export const spoken = (code: string) => code;\nexport const codeFile = () => "code";\n`,
  );
  put(
    path.join(malachite, "main.ts"),
    `import http from "node:http";\nhttp.createServer((q, r) => r.writeHead(403, { "x-paperboat-rights": "1" }).end())` +
      `.listen(Number(process.argv[process.argv.indexOf("--port") + 1]), "127.0.0.1");\n`,
  );
  const bin = path.join(home, "apps/simplicial/bin");
  fs.mkdirSync(bin, { recursive: true });
  fs.symlinkSync(ENGINE, path.join(bin, "simplicial-engine"));
  fs.symlinkSync(STATION, path.join(bin, "paperboat-scratchpad"));
  const cli = path.join(tmp, "paperboat");
  put(
    cli,
    `#!/bin/sh
case "$*" in
  "hub list --json") echo '${JSON.stringify([{ ...HUB, path: root }])}' ;;
  "settings --json") echo '{}' ;;
  *) echo '[]' ;;
esac
`,
    0o755,
  );
  const env = testEnv(tmp, { PAPERBOAT_BIN: cli, PAPERBOAT_RUNTIME_DIR: run, ...more });
  const web = await port(),
    station = await port(),
    shareAt = await port();
  const kids: ChildProcess[] = [spawnServer(web, root, env), spawnStation(station, root, env)];
  const [chromeBin, args] = browser()!;
  const chrome = await chromium.launch({ executablePath: chromeBin, args });
  const errors: string[] = [];
  t.after(async () => {
    await chrome.close();
    await stopHosts(web, env);
    await stopAll(kids);
    removeTemp(tmp);
    removeTemp(run);
    assert.deepEqual(errors, []);
  });
  await waitForServer(web);

  const origin = `http://127.0.0.1:${shareAt}`,
    base = `/h/${HUB.id}`;
  /** `paperboat share` of the hub, once it takes people in. */
  async function share(...flags: string[]) {
    const child = endsWithUs(
      spawn(process.execPath, [path.join(source(), "apps/share/src/main.ts"), root, ...flags], {
        cwd: tmp,
        env: { ...env, PAPERBOAT_SHARE_PORT: String(shareAt) },
        stdio: ["ignore", "pipe", "pipe"],
      }),
    );
    kids.push(child);
    let said = "";
    for (const out of [child.stdout, child.stderr]) out.on("data", (d) => (said += d));
    try {
      await waitFor("the share", () => said.includes("Developer code"), 40_000);
    } catch {
      assert.fail(`the share didn't start:\n${said}`);
    }
    const end = async (signal: "SIGTERM" | "SIGKILL") => {
      child.kill(signal);
      await exited(child, 40_000);
      assert.ok(child.exitCode !== null || child.signalCode !== null, "the share didn't end");
    };
    return Object.assign(end, { pid: child.pid! });
  }
  async function window(url: string, cookie?: { name: string; value: string; url: string }) {
    const context = await chrome.newContext({ viewport: { width: 1440, height: 900 } });
    if (cookie) await context.addCookies([cookie]);
    const p = await context.newPage();
    p.setDefaultTimeout(15_000);
    p.on("pageerror", (e) => errors.push(e.message));
    await p.goto(url);
    await node(p, "a").waitFor();
    await taken(p);
    return p;
  }
  /** What the host's People tab asks for `name`, by the socket the share keeps for their apps. */
  async function person(name: string, method: "DELETE" | "PATCH", body?: object) {
    const shares = path.join(run, "shares");
    const socketPath = path.join(shares, fs.readdirSync(shares).find((f) => f.endsWith(".sock"))!);
    const ask = (method: string, url: string, sent?: string) =>
      new Promise<string>((done, failed) => {
        const headers = { "content-type": "application/json" };
        http
          .request({ socketPath, method, path: url, headers }, (r) => {
            let said = "";
            r.on("data", (d) => (said += d)).on("end", () =>
              r.statusCode! < 300 ? done(said) : failed(new Error(`${method} ${url}: ${r.statusCode} ${said}`)),
            );
          })
          .on("error", failed)
          .end(sent);
      });
    const { people } = JSON.parse(await ask("GET", "/auth/people")) as { people: { id: string; name: string }[] };
    await ask(method, `/auth/people/${people.find((p) => p.name === name)!.id}`, body && JSON.stringify(body));
  }
  return {
    tmp,
    env,
    root,
    share,
    /** The host's own window, on their own page server and station. */
    host: () => window(`http://127.0.0.1:${web}/?open=${HUB.id}:flow.psf&station=ws://localhost:${station}`),
    /** A link that makes its opener the host, as `paperboat share` gives one. (Made before `share`, which reads the
     *  hub's people as it starts.) */
    async hostLink() {
      const { PeopleStore } = await import(pathToFileURL(path.join(source(), "apps/share/src/people.ts")).href);
      return `${origin}/join#${PeopleStore.open(home, HUB.id).hostLink().code}`;
    },
    /** `link` opened in a browser of its own, and Join pressed. */
    async join(link: string, name: string) {
      const p = await (await chrome.newContext()).newPage();
      p.setDefaultTimeout(15_000);
      await p.goto(link);
      await p.getByRole("textbox").first().fill(name);
      const joined = p.waitForResponse((r) => r.url() === `${origin}/join` && r.request().method() === "POST");
      await p.getByRole("button", { name: "Join" }).click();
      assert.equal((await joined).status(), 200);
    },
    /** A guest's window: signed in at the share, their flow joins by itself. */
    async guest(name: string) {
      const r = await fetch(`${origin}${base}/auth/sign-in`, {
        method: "POST",
        redirect: "manual",
        headers: { origin, "content-type": "application/x-www-form-urlencoded" },
        body: new URLSearchParams({ code: CODE, name, next: "" }),
      });
      const [pair] = r.headers.getSetCookie()[0]!.split(";");
      const at = pair!.indexOf("=");
      const cookie = { name: pair!.slice(0, at), value: pair!.slice(at + 1), url: `${origin}${base}/` };
      return window(`${origin}${base}/simplicial/?open=${HUB.id}:flow.psf`, cookie);
    },
    /** `name`'s sign-in ends while no share runs: the hub's list of people, on the disk, has them no more. */
    forget(name: string) {
      const file = path.join(home, "shared", HUB.id, "people.json");
      const data = JSON.parse(fs.readFileSync(file, "utf8")) as { people: { name: string }[] };
      fs.writeFileSync(file, JSON.stringify({ ...data, people: data.people.filter((p) => p.name !== name) }));
    },
    /** The host takes `name` out of the hub, as their People tab does. */
    takeOut: (name: string) => person(name, "DELETE"),
    /** The host changes what `name` may do, as their People tab does: the share cuts that person's connections. */
    may: (name: string, may: "edit" | "run") => person(name, "PATCH", { may }),
    disk: (file = "flow.psf"): StationFlow => JSON.parse(fs.readFileSync(path.join(root, file), "utf8")),
    /** The constants' values in the file. */
    values(file = "flow.psf") {
      const nodes = this.disk(file).flow.nodes;
      return Object.fromEntries(
        nodes.filter((n) => n.type === "constant").map((n) => [n.id, (n.params as { value: number }).value]),
      );
    },
  };
}

const shows = (p: Page, id: string, value: number) =>
  waitFor(`${id} to read ${value}`, async () => (await node(p, id).innerText()).split(/\s+/).includes(String(value)));
const inFile = (what: () => object, expected: object) =>
  waitFor(`the file to have ${JSON.stringify(expected)}`, () => {
    assert.deepEqual(what(), expected);
    return true;
  });
/** A value typed into `id`'s field and not yet entered: what enters it, where the field wasn't left for the window
 *  already (a window that changes servers takes what is typed). */
async function typing(p: Page, id: string, value: string) {
  await node(p, id).locator(".plate").dblclick();
  const field = node(p, id).locator('[aria-label="value"]');
  await field.fill(value);
  return async () => {
    if (await field.count()) {
      assert.equal(await field.inputValue(), value, "what was typed is still in the field");
      await field.press("Enter");
    }
    await p.keyboard.press("Escape");
  };
}
/** Types a value into `id`'s field, opening it again if the window locked it under the typing (it changes servers). */
async function type(p: Page, id: string, value: string) {
  for (let left = 3; ; left--)
    try {
      await node(p, id).locator(".plate").dblclick({ timeout: 4000 });
      const field = node(p, id).locator('[aria-label="value"]');
      await field.fill(value, { timeout: 2000 });
      await field.press("Enter", { timeout: 2000 });
      return await p.keyboard.press("Escape");
    } catch (error) {
      if (!left) throw error;
    }
}
const blocks = (p: Page) => p.locator(".pg-flow .react-flow__node");
async function addBlock(p: Page) {
  const before = await blocks(p).count();
  const palette = p.locator(".tk-block");
  // (opened again if the window changed servers under it)
  for (let left = 3; ; left--) {
    await p.locator(".pg-flow .key").filter({ hasText: "Add block" }).click();
    try {
      await palette.first().waitFor({ timeout: 4000 });
      break;
    } catch (error) {
      if (!left) throw error;
      await p.keyboard.press("Escape");
    }
  }
  await p.keyboard.type("sine");
  await p
    .locator(".tk-block[aria-selected=true] b")
    .filter({ hasText: /^Sine$/ })
    .waitFor();
  await p.keyboard.press("Enter");
  await waitFor("the new block", async () => (await blocks(p).count()) === before + 1);
}

const drop = async (p: Page, id: string) => {
  await node(p, id).locator(".plate").click();
  await p.keyboard.press("Delete");
};
/** Where a block is on the canvas, in the flow's own measure. */
const place = (p: Page, id: string) =>
  node(p, id).evaluate((n) => {
    const at = new DOMMatrix(getComputedStyle(n).transform);
    return [Math.round(at.e), Math.round(at.f)];
  });
/** As the host renames a file in Malachite: the file, and the hub's log of it. */
function renameFlow(root: string, to: string) {
  fs.renameSync(path.join(root, "flow.psf"), path.join(root, to));
  const event = { time: new Date().toISOString(), actor: "Host", action: "file.moved", target: to };
  const log = path.join(root, ".paperboat/log/host", `${event.time.slice(0, 7)}.jsonl`);
  fs.mkdirSync(path.dirname(log), { recursive: true });
  fs.appendFileSync(log, `${JSON.stringify({ ...event, details: { from: "flow.psf" } })}\n`);
}
/** From now on the host page's live requests that `held` picks wait for `release()`. With `lost`, the first `steps` among
 *  them reaches the share first, and its answer never reaches the page. */
async function holding(p: Page, held: (route: string) => boolean, lost = false) {
  let release!: () => void;
  const released = new Promise<void>((done) => (release = done));
  let first = lost;
  await p.route("**/__paperboat/hub/live*", async (route) => {
    const what = route.request().postDataJSON().route as string;
    if (!held(what)) return route.continue();
    if (first && what === "steps") {
      first = false;
      await route.fetch();
      await released;
      return route.abort().catch(() => {});
    }
    await released;
    await route.continue().catch(() => {});
  });
  return release;
}
/** A shared hub with the host and two guests in its flow. */
async function together(w: Awaited<ReturnType<typeof lab>>) {
  const end = await w.share();
  const host = await w.host();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await Promise.all([host, ada, bo].map((p) => live(p, 3)));
  return { end, host, ada, bo };
}
/** The host's window is on its own server again, and the canvas takes their hand. */
const own = (p: Page) => button(p, "Edit live").waitFor();

test("host and two guests draw in one flow at once: every window and the file end the same, with everybody's pointer", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share("--run-code");
  const host = await w.host();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  const all = [host, ada, bo];
  await Promise.all(all.map((p) => live(p, 3)));
  await Promise.all([setValue(host, "a", "101"), setValue(ada, "b", "202"), setValue(bo, "c", "303")]);
  await move(bo, "d", 0, 120);
  await inFile(() => w.values(), { a: 101, b: 202, c: 303 });
  await waitFor("the moved block in the file", () => w.disk().flow.nodes.find((n) => n.id === "d")!.pos![1] > 0);
  for (const p of all) {
    await shows(p, "a", 101);
    await shows(p, "b", 202);
    await shows(p, "c", 303);
    await live(p, 3);
  }
  // (the window that moved it keeps its fraction of a pixel; the file and the others have it whole)
  const height = (p: Page) => node(p, "d").evaluate((n) => Math.round(new DOMMatrix(getComputedStyle(n).transform).f));
  await waitFor("every window to have the block in one place", async () => {
    const at = await Promise.all(all.map(height));
    return at[0]! > 0 && new Set(at).size === 1;
  });
  for (const p of all) await p.mouse.move(900, 500);
  const pointers = (p: Page) => p.locator(".flow-peer-pointer").allTextContents();
  for (const p of all) await waitFor("the two others' pointers", async () => (await pointers(p)).length === 2);
  const names = await Promise.all(all.map(pointers));
  assert.deepEqual(names[0]!.sort(), ["Ada", "Bo"]);
  assert.ok(names[1]!.includes("Bo") && !names[1]!.includes("Ada"), `Ada sees ${names[1]!.join(", ")}`);
  assert.ok(names[2]!.includes("Ada") && !names[2]!.includes("Bo"), `Bo sees ${names[2]!.join(", ")}`);
});

test("a share that starts over an unsaved change asks the host to save, and then they are in its flow", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  await setValue(host, "a", "101");
  await host.locator(".pg-flow .dirty").waitFor();
  await w.share();
  await host.waitForTimeout(3000); // the window looks for a share every second
  await button(host, "Edit live").click();
  await host.getByText("Save this flow and stop any run before joining.").waitFor();
  await shows(host, "a", 101);
  assert.equal(w.values().a, 1, "nothing was written without Save");
  await host.keyboard.press("Escape");
  await host.keyboard.press(shortcut("s"));
  await live(host, 1);
  await inFile(() => w.values(), { a: 101, b: 2, c: 3 });
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  for (const p of [ada, bo]) {
    await live(p, 3);
    await shows(p, "a", 101);
  }
  await setValue(ada, "b", "202");
  await setValue(bo, "c", "303");
  await shows(host, "b", 202);
  await shows(host, "c", 303);
  await shows(host, "a", 101);
  await inFile(() => w.values(), { a: 101, b: 202, c: 303 });
});

test("a share that starts while the host types in their own live flow takes them in, with every word", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  await button(host, "Edit live").click();
  await live(host, 1);
  await setValue(host, "a", "101");
  await addBlock(host);
  const enter = await typing(host, "b", "102");
  await w.share();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await live(ada, 3); // the host's window is in the share's flow
  await live(bo, 3);
  await enter();
  for (const p of [ada, bo]) {
    await shows(p, "a", 101);
    await shows(p, "b", 102);
    await waitFor("the host's block in the guest's window", async () => (await blocks(p).count()) === 5);
  }
  await setValue(ada, "c", "203");
  await shows(host, "c", 203);
  await shows(bo, "c", 203);
  await inFile(() => w.values(), { a: 101, b: 102, c: 203 });
  assert.equal(w.disk().flow.nodes.length, 5);
});

test("a share that starts while the host types in a window that isn't live yet keeps the word", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  const enter = await typing(host, "b", "102");
  await w.share();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await live(ada, 3);
  await live(bo, 3);
  await enter();
  for (const p of [host, ada, bo]) await shows(p, "b", 102);
  await inFile(() => w.values(), { a: 1, b: 102, c: 3 });
});

// The host's window joins a share by itself, and the join locks the canvas until it has the flow: a value being typed
// keeps its place, and the keys pressed meanwhile go into its field once the flow is joined.
/** A host window that isn't live, `keys` typed over what `field` had, and a share begun under them: the field is locked,
 *  and the window's join waits for `release()`. (A field that takes each key at once has none before the share: its
 *  first key makes the flow unsaved, and the window waits for a Save.) */
async function typedAsShareStarts(w: Awaited<ReturnType<typeof lab>>, host: Page, field: Locator, keys: string) {
  await field.click();
  await host.keyboard.press(shortcut("a"));
  await host.keyboard.type(keys);
  const release = await holding(host, (route) => route === "join");
  await w.share();
  await waitFor("the field locked", () => field.evaluate((f) => f.matches(":disabled, :read-only, [inert] *")));
  return release;
}
/** `field` has the cursor again, and `value` in it. */
const typedInto = (field: Locator, value: string) =>
  waitFor(`the field to hold "${value}"`, async () => {
    assert.equal(await field.inputValue(), value);
    assert.ok(await field.evaluate((f) => f === document.activeElement));
    return true;
  });
/** The seeded flow with `more` in it, before a window opens it. */
function withFlow(root: string, more: Partial<StationFlow["flow"]>, variables?: StationFlow["variables"]) {
  const flow = { ...seed.flow, ...more };
  fs.writeFileSync(path.join(root, "flow.psf"), JSON.stringify({ ...seed, flow, ...(variables && { variables }) }));
}
/** The value of block c, open on the host's canvas. */
async function valueOfC(host: Page) {
  await node(host, "c").locator(".plate").dblclick();
  return node(host, "c").locator('[aria-label="value"]');
}

for (const [how, key] of [
  ["taken with Enter", "Enter"],
  ["taken as the field is left", "Tab"],
] as const)
  test(`a share that starts between the keys of a value loses none of them: ${how}`, {
    skip,
    timeout: 120_000,
  }, async (t) => {
    const w = await lab(t);
    const host = await w.host();
    const field = await valueOfC(host);
    const release = await typedAsShareStarts(w, host, field, "4");
    await host.keyboard.type("5");
    release();
    await typedInto(field, "45");
    await host.keyboard.type("6");
    await host.keyboard.press(key);
    await inFile(() => w.values(), { a: 1, b: 2, c: 456 });
    await shows(host, "c", 456);
  });

test("a share that starts over a value typed and not entered takes it, and the field stays in the hand", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  const field = await valueOfC(host);
  const release = await typedAsShareStarts(w, host, field, "456");
  release();
  await inFile(() => w.values(), { a: 1, b: 2, c: 456 });
  await typedInto(field, "456");
});

test("a share that starts over a frame's name in the hand takes the keys pressed while it joins", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  withFlow(w.root, { groups: [{ id: "f", kind: "visual", label: "Old", nodes: ["a"] }] });
  const host = await w.host();
  const field = host.getByRole("textbox", { name: "Frame name" });
  const release = await typedAsShareStarts(w, host, field, "");
  await host.keyboard.type("Ra");
  release();
  await typedInto(field, "Ra");
  await host.keyboard.type("mps");
  await host.keyboard.press("Tab");
  await waitFor("the name in the file", () => w.disk().flow.groups?.[0]?.label === "Ramps");
});

test("a share that starts between the keys of a variable's name loses none of them", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  withFlow(w.root, {}, [{ name: "k", type: "number", value: 1 }]);
  const host = await w.host();
  await host.locator(".var-row-head").first().click();
  const field = host.locator(".vedit input").first();
  const release = await typedAsShareStarts(w, host, field, "ga");
  await host.keyboard.type("i");
  release();
  await typedInto(field, "gai");
  await host.keyboard.type("n");
  await host.keyboard.press("Enter");
  await waitFor("the name in the file", () => w.disk().variables?.[0]?.name === "gain");
});

test("a share that starts over a note in the hand leaves it open", { skip, timeout: 120_000 }, async (t) => {
  const w = await lab(t);
  withFlow(w.root, {
    nodes: [...seed.flow.nodes, { id: "n", type: "comment", params: { text: "Old" }, pos: [320, 240] }],
  });
  const host = await w.host();
  await node(host, "n").dblclick();
  const field = host.getByRole("textbox", { name: "Text of the note" });
  const release = await typedAsShareStarts(w, host, field, "");
  release();
  await live(host, 1);
  await typedInto(field, "Old");
  await host.keyboard.type("New");
  await waitFor("the note in the file", () => w.disk().flow.nodes.find((n) => n.id === "n")?.params?.text === "New");
});

test("a share that starts while the host types, and refuses their window, holds no key back", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  const field = await valueOfC(host);
  await host.route("**/__paperboat/hub/live*", (route) =>
    route.request().postDataJSON().route === "join"
      ? route.fulfill({ status: 422, json: { why: "Not this file." } })
      : route.continue(),
  );
  await field.click();
  await host.keyboard.type("4");
  await w.share();
  await button(host, "Live conflict").waitFor();
  // Escape closes the block's card: a window that still held the keys would keep it too. They are let go two frames
  // after the refusal shows, so press until it closes, within less than the hold lasts.
  await waitFor(
    "Escape to close the card",
    async () => {
      await host.keyboard.press("Escape");
      return (await field.count()) === 0;
    },
    5000,
  );
});

test("a share that starts during the host's run leaves it going, and the window joins when it has ended", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "flow.psf"), JSON.stringify({ ...w.disk(), run: { duration: 15, speed: 1 } }));
  const host = await w.host();
  await button(host, "Edit live").click();
  await live(host, 1);
  await host.locator('.run-player button[aria-label="Run"]:enabled').waitFor();
  await host.keyboard.press(shortcut("r"));
  await host.locator(".run-status.status-running").waitFor();
  await w.share();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await button(host, "Edit live").click();
  await host.getByText("Save this flow and stop any run before joining.").waitFor();
  await host.keyboard.press("Escape");
  await host.locator(".run-status.status-running").waitFor();
  await host.locator(".run-status.status-done").waitFor({ timeout: 30_000 });
  await live(host, 3);
  await setValue(ada, "b", "202");
  await shows(host, "b", 202);
  await shows(bo, "b", 202);
});

test("a host who opens the app once the share runs is in its flow, with what the guests did", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await live(ada, 2);
  await live(bo, 2);
  await setValue(ada, "b", "202");
  await setValue(bo, "c", "303");
  await inFile(() => w.values(), { a: 1, b: 202, c: 303 });
  const host = await w.host();
  await live(host, 3);
  await shows(host, "b", 202);
  await shows(host, "c", 303);
  await setValue(host, "a", "101");
  await shows(ada, "a", 101);
  await shows(bo, "a", 101);
  await inFile(() => w.values(), { a: 101, b: 202, c: 303 });
});

// Until the host joins by their link, the share calls their window "Host"; from then on it is the person the link made.
test("the host's window stays in its flow when they join by their link, and writes with every word", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const link = await w.hostLink();
  await w.share();
  const host = await w.host();
  await live(host, 1);
  const enter = await typing(host, "b", "102");
  const answers: number[] = [];
  host.on("response", (r) => {
    if (r.url().includes("/__paperboat/hub/live")) answers.push(r.status());
  });
  await w.join(link, "Ada");
  // the window says it is here every few seconds: two of those come after the join
  answers.length = 0;
  await waitFor("the window's next requests", () => answers.length >= 2);
  assert.deepEqual([...new Set(answers)], [200]);
  await enter();
  await setValue(host, "a", "101");
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 101, b: 102, c: 3 });
  await live(host, 1);
});

for (const [signal, how] of [
  ["SIGTERM", "stopped"],
  ["SIGKILL", "killed"],
] as const)
  test(`a share that is ${how} while the host types takes no word of theirs`, { skip, timeout: 150_000 }, async (t) => {
    const w = await lab(t);
    const end = await w.share();
    const host = await w.host();
    const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
    await Promise.all([host, ada, bo].map((p) => live(p, 3)));
    await setValue(host, "a", "101");
    await shows(ada, "a", 101);
    await shows(bo, "a", 101);
    await typing(host, "b", "1");
    // (the window's read of the file waits, so that the next key falls while it changes servers)
    let read!: () => void;
    const reading = new Promise<void>((done) => (read = done));
    await host.route("**/__paperboat/hub/file?*", async (route) => {
      await reading;
      await route.continue();
    });
    await end(signal);
    await button(host, "Joining…").waitFor();
    await host.keyboard.press("0");
    // (a slow switch: the key is still there when it ends, past the 3 s the kit holds keys unless told)
    await new Promise((done) => setTimeout(done, 3500));
    read();
    // they keep their place: the same field, open, with that key in it and the cursor behind it
    const field = node(host, "b").locator('[aria-label="value"]');
    await waitFor("the field typed into", async () => {
      assert.equal(await field.inputValue(), "10");
      assert.ok(await field.evaluate((f) => f === document.activeElement));
      return true;
    });
    await host.keyboard.press("2");
    await host.keyboard.press("Enter");
    await host.keyboard.press("Escape");
    await type(host, "c", "103");
    await addBlock(host);
    await button(host, "Edit live").waitFor(); // on its own server again
    await shows(host, "a", 101);
    await shows(host, "b", 102);
    await shows(host, "c", 103);
    assert.equal(await blocks(host).count(), 5);
    if (await host.locator(".pg-flow .dirty").count()) await host.keyboard.press(shortcut("s"));
    await inFile(() => w.values(), { a: 101, b: 102, c: 103 });
    await waitFor("the new block in the file", () => w.disk().flow.nodes.length === 5);
    await host.locator(".pg-flow .dirty").waitFor({ state: "detached" });
  });

// as after an update of Paperboat, or `systemctl --user restart paperboat-share` (#976)
test("a guest's page goes on when the share starts again at its address, with what was changed meanwhile", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const end = await w.share();
  const ada = await w.guest("Ada");
  await live(ada, 1);
  await setValue(ada, "a", "101");
  await inFile(() => w.values(), { a: 101, b: 2, c: 3 });
  await end("SIGTERM");
  await ada.getByText("Live · saved", { exact: true }).waitFor({ state: "detached" });
  await setValue(ada, "b", "202");
  await w.share();
  await inFile(() => w.values(), { a: 101, b: 202, c: 3 });
  await live(ada, 1);
  await setValue(ada, "c", "303");
  await inFile(() => w.values(), { a: 101, b: 202, c: 303 });
  assert.equal(await ada.getByRole("dialog", { name: "Simplicial stopped" }).count(), 0);
});

test("a share that ends over a change of a block a guest deleted keeps the block and its wire, unsaved", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host, ada } = await together(w);
  const release = await holding(host, (route) => route === "steps");
  await setValue(host, "a", "101");
  await drop(ada, "a");
  await waitFor("the block gone from the file", () => !w.disk().flow.nodes.some((n) => n.id === "a"));
  await end("SIGTERM");
  release();
  await own(host);
  await shows(host, "a", 101);
  assert.equal(await wires(host).count(), 1);
  await host.locator(".pg-flow .dirty").waitFor();
  await type(host, "c", "303");
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 101, b: 2, c: 303 });
  assert.equal(w.disk().flow.edges.length, 1);
});

// A press records a flow that is still being opened as saved. One that comes before the canvas has what was read must
// not: the flow before was then the saved one, the read flow a change to it, and the switch, which waits for a flow
// with no change, left the canvas locked and the host's own change off it.
test("a key pressed as a share ends records nothing the canvas doesn't have yet", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host, ada } = await together(w);
  const release = await holding(host, (route) => route === "steps");
  await setValue(host, "a", "101");
  await drop(ada, "a");
  await waitFor("the block gone from the file", () => !w.disk().flow.nodes.some((n) => n.id === "a"));
  // a key after each thing the window draws
  await host.evaluate(() =>
    new MutationObserver(() => window.dispatchEvent(new KeyboardEvent("keydown", { key: "Shift" }))).observe(
      document.body,
      { subtree: true, childList: true, characterData: true, attributes: true },
    ),
  );
  await end("SIGTERM");
  release();
  await own(host);
  // the block and its wire are there, unsaved, and the canvas takes their hand
  await shows(host, "a", 101);
  assert.equal(await wires(host).count(), 1);
  await host.locator(".pg-flow .dirty").waitFor();
  await type(host, "c", "303");
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 101, b: 2, c: 303 });
  assert.equal(w.disk().flow.edges.length, 1);
});

test("a share that ends over changes it had written already finds nothing to clash", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host, ada } = await together(w);
  const release = await holding(host, () => true, true);
  await addBlock(host); // written, and the answer lost
  await waitFor("the new block in the file", () => w.disk().flow.nodes.length === 5);
  await drop(host, "c"); // never sent
  await setValue(ada, "b", "202");
  await inFile(() => w.values(), { a: 1, b: 202, c: 3 });
  await end("SIGTERM");
  release();
  await own(host);
  // (dirty once the window has what it had on top of the file again)
  await host.locator(".pg-flow .dirty").waitFor();
  await shows(host, "b", 202);
  assert.equal(await blocks(host).count(), 4);
  assert.equal(await button(host, "Live conflict").count(), 0);
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 1, b: 202 });
  assert.equal(w.disk().flow.nodes.length, 4);
});

test("a share that ends while a block is dragged leaves it where it is put down", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host } = await together(w);
  const release = await holding(host, (route) => route === "steps");
  await setValue(host, "b", "102"); // on its way: its answer comes while the block is in the hand
  const box = (await handle(host, "c").boundingBox())!;
  const x = box.x + box.width / 2,
    y = box.y + box.height / 2;
  const was = await place(host, "c");
  await host.mouse.move(x, y);
  await host.mouse.down();
  await host.mouse.move(x + 60, y, { steps: 4 });
  await end("SIGTERM");
  release();
  await host.waitForTimeout(2000);
  await host.mouse.move(x + 200, y + 40, { steps: 4 });
  const put = await place(host, "c");
  assert.ok(put[0]! > was[0]!, "the block is still in the hand");
  await host.mouse.up();
  await own(host);
  await shows(host, "b", 102);
  assert.deepEqual(await place(host, "c"), put);
  if (await host.locator(".pg-flow .dirty").count()) await host.keyboard.press(shortcut("s"));
  await waitFor("the block's place in the file", () => {
    const at = w.disk().flow.nodes.find((n) => n.id === "c")!.pos!;
    return Math.abs(at[0] - put[0]!) <= 1 && Math.abs(at[1] - put[1]!) <= 1;
  });
  assert.equal(w.values().b, 102);
});

/** Saves until `done`: a Save pressed while the window is still going on from the share isn't taken. */
const saveUntil = (host: Page, what: string, done: () => boolean) =>
  waitFor(what, async () => {
    await host.keyboard.press(shortcut("s"));
    return done();
  });
/** A host window live at a share of the seeded flow with `more` in it, and the share's end, which the window has seen
 *  only as far as the lock: it reads the file once `release()` is called. */
async function endingUnder(t: TestContext, more: Partial<StationFlow["flow"]>) {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "flow.psf"), JSON.stringify({ ...seed, flow: { ...seed.flow, ...more } }));
  const end = await w.share();
  const host = await w.host();
  await live(host, 1);
  return {
    w,
    host,
    async end() {
      let release!: () => void;
      const held = new Promise<void>((r) => (release = r));
      let asked = false;
      await host.route("**/__paperboat/hub/file?*", async (route) => {
        asked = true;
        await held;
        await route.continue();
      });
      await end("SIGTERM");
      await waitFor("the window reading the file", () => asked);
      return release;
    },
  };
}

// (a note and a port's name close when the cursor leaves them, and nothing opens them again)
test("a share that ends while the host writes a note leaves it open", { skip, timeout: 120_000 }, async (t) => {
  const note: GraphNode = { id: "n", type: "comment", params: { text: "Old" }, pos: [320, 240] };
  const { w, host, end } = await endingUnder(t, { nodes: [...seed.flow.nodes, note] });
  await node(host, "n").dblclick();
  const field = host.getByRole("textbox", { name: "Text of the note" });
  await host.keyboard.type("New");
  // As on a slow computer: the canvas measures the blocks it is given some frames later, not before the next one.
  await host.evaluate(() => {
    const observe = ResizeObserver.prototype.observe;
    ResizeObserver.prototype.observe = function (target, options) {
      setTimeout(() => observe.call(this, target, options), 100);
    };
  });
  const release = await end();
  release();
  await waitFor("the field to take keys again", () => field.evaluate((f) => f.matches(":read-write")));
  await host.keyboard.type(" words");
  assert.equal(await field.inputValue(), "New words");
  await saveUntil(
    host,
    "the note in the file",
    () => w.disk().flow.nodes.find((n) => n.id === "n")?.params?.text === "New words",
  );
});

test("a share that ends while the host types a port's name loses none of it", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const port: GraphNode = { id: "i", type: "inport", params: { name: "Old" }, pos: [640, 0] };
  const { w, host, end } = await endingUnder(t, {
    nodes: [...seed.flow.nodes, port],
    groups: [{ id: "s", kind: "subsystem", label: "Sub", nodes: ["i"] }],
  });
  await node(host, "s").locator(".block-name").first().dblclick();
  await node(host, "i").locator(".port-pill").dblclick();
  const field = host.getByRole("textbox", { name: "Name of In 1" });
  await host.keyboard.type("ga");
  const release = await end();
  await host.keyboard.type("in");
  release();
  await host.keyboard.press("Enter");
  await field.waitFor({ state: "detached" });
  await saveUntil(
    host,
    "the name in the file",
    () => w.disk().flow.nodes.find((n) => n.id === "i")?.params?.name === "gain",
  );
});

test("a share that ends with the open flow in the trash leaves the window on it, with Restore", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host, ada } = await together(w);
  await setValue(host, "a", "101");
  await inFile(() => w.values(), { a: 101, b: 2, c: 3 });
  await ada.locator(".ws-well").click();
  await ada.locator(".hub-fly .file-row").filter({ hasText: "flow.psf" }).focus();
  await ada.keyboard.press("Delete");
  await waitFor("the flow in the trash", () => !fs.existsSync(path.join(w.root, "flow.psf")));
  const banner = host.getByText("Moved to the trash", { exact: true });
  await banner.waitFor();
  // The window goes on from the share with a look for the file, which it doesn't find. Wait for that answer (under the
  // banner the bar has no live key to say it). A window that hasn't begun that yet takes the cursor from the field as
  // it is filled, and fill() puts its text in with no key press, so nothing holds it: it goes nowhere.
  const looked = host.waitForResponse((r) => r.url().includes("/__paperboat/hub/file?") && r.status() === 404);
  await end("SIGTERM");
  await looked;
  await type(host, "c", "303");
  await shows(host, "c", 303);
  await banner.waitFor();
  await host.getByRole("button", { name: "Restore", exact: true }).click();
  await banner.waitFor({ state: "detached" });
  await shows(host, "a", 101);
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 101, b: 2, c: 303 });
  await host.locator(".pg-flow .dirty").waitFor({ state: "detached" });
});

test("a value half typed as another app renames the flow is kept, and Save writes it into the renamed flow", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  const field = await valueOfC(host);
  await field.click();
  await host.keyboard.press(shortcut("a"));
  await host.keyboard.type("45");
  renameFlow(w.root, "renamed.psf");
  await waitFor("the new name", async () => (await host.title()).includes("renamed"));
  await host.keyboard.type("6");
  await host.keyboard.press("Enter");
  await host.locator(".pg-flow .dirty").waitFor();
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values("renamed.psf"), { a: 1, b: 2, c: 456 });
  assert.ok(!fs.existsSync(path.join(w.root, "flow.psf")), "the old name isn't made anew");
});

test("a share that ends right after a rename the window hasn't heard of leaves it on the renamed flow", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host } = await together(w);
  await setValue(host, "a", "101");
  await inFile(() => w.values(), { a: 101, b: 2, c: 3 });
  // the host's page hears nothing while the flow is renamed and the share ends
  let release!: () => void;
  const released = new Promise<void>((done) => (release = done));
  await host.route("**/__paperboat/hub/**", async (route) => {
    await released;
    await route.continue().catch(() => {});
  });
  renameFlow(w.root, "renamed.psf");
  await end("SIGTERM");
  release();
  await own(host);
  await waitFor("the new name", async () => (await host.title()).includes("renamed"));
  await type(host, "c", "303");
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values("renamed.psf"), { a: 101, b: 2, c: 303 });
  assert.equal(fs.existsSync(path.join(w.root, "flow.psf")), false, "no file came back under the old name");
});

test("a guest's Files lists what another program writes in the hub, and drops what goes, with nobody touching it", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const ada = await w.guest("Ada");
  await ada.locator(".ws-well").click();
  const row = (name: string) => ada.locator(".hub-fly .file-row").filter({ hasText: name });
  await row("flow.psf").waitFor();
  fs.writeFileSync(path.join(w.root, "run.csv"), "0\n");
  await row("run.csv").waitFor();
  fs.rmSync(path.join(w.root, "run.csv"));
  await row("run.csv").waitFor({ state: "detached" });
});

test("a guest's block library has the hub's subsystems, and places one as a link", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "part.pss"), subsystem);
  await w.share();
  const ada = await w.guest("Ada");
  await live(ada, 1);
  await ada.locator(".pg-flow .key").filter({ hasText: "Add block" }).click();
  await ada.locator('.lib-nav .tk-row[data-toolkit="This hub"]').click();
  await ada.locator(".lib-cards .tk-block", { hasText: "part" }).click();
  await waitFor("the link in the file", () => w.disk().flow.groups?.[0]?.source?.path === "part.pss");
});

test("a share that ends leaves a linked subsystem's blocks in place", { skip, timeout: 120_000 }, async (t) => {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "part.pss"), subsystem);
  const group = {
    id: "inner",
    kind: "subsystem",
    nodes: [],
    pos: [320, 240],
    source: { name: "part", path: "part.pss" },
  };
  fs.writeFileSync(path.join(w.root, "flow.psf"), JSON.stringify({ ...seed, flow: { ...seed.flow, groups: [group] } }));
  const { end, host } = await together(w);
  await end("SIGTERM");
  await own(host);
  await handle(host, "inner").dblclick();
  await node(host, "inner/y").waitFor();
});

test("the host renames the open file: a guest's next word is in the renamed one", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const host = await w.host();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await Promise.all([host, ada, bo].map((p) => live(p, 3)));
  await setValue(host, "a", "101");
  await shows(ada, "a", 101);
  await shows(bo, "a", 101);
  renameFlow(w.root, "renamed.psf");
  await setValue(ada, "b", "202");
  await inFile(() => w.values("renamed.psf"), { a: 101, b: 202, c: 3 });
  assert.equal(fs.existsSync(path.join(w.root, "flow.psf")), false, "no file came back under the old name");
  await shows(host, "b", 202);
  await shows(bo, "b", 202);
  await setValue(host, "c", "303");
  await shows(ada, "c", 303);
  await shows(bo, "c", 303);
  await inFile(() => w.values("renamed.psf"), { a: 101, b: 202, c: 303 });
  await Promise.all([host, ada, bo].map((p) => live(p, 3)));
  for (const p of [host, ada, bo]) await waitFor("the new name", () => p.url().includes("renamed.psf"));
});

test("a rename keeps what a guest is typing", { skip, timeout: 120_000 }, async (t) => {
  const w = await lab(t);
  const { host, ada } = await together(w);
  // the guest's page hears of the rename by its presence before its live flow does
  const release = await holding(ada, () => true);
  const enter = await typing(ada, "b", "202");
  renameFlow(w.root, "renamed.psf");
  await ada.waitForTimeout(2500);
  release();
  await enter();
  await inFile(() => w.values("renamed.psf"), { a: 1, b: 202, c: 3 });
  assert.equal(fs.existsSync(path.join(w.root, "flow.psf")), false, "no file came back under the old name");
  await shows(host, "b", 202);
});

test("without --run-code the host still runs the shared flow, on their own station", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const host = await w.host();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await Promise.all([host, ada, bo].map((p) => live(p, 3)));
  await setValue(ada, "a", "202");
  await setValue(bo, "b", "303");
  await shows(host, "a", 202);
  await shows(host, "b", 303);
  await host.locator('.run-player button[aria-label="Run"]:enabled').waitFor();
  await host.keyboard.press(shortcut("r"));
  await host.locator(".run-status.status-done").waitFor();
  await shows(host, "d", 202);
});

test("somebody the host takes out is told so, and takes along what they had typed", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const ada = await w.guest("Ada");
  await live(ada, 1);
  // typed and not yet entered
  await typing(ada, "b", "7");
  await w.takeOut("Ada");
  const told = ada.getByRole("dialog", { name: "Taken out of this hub" });
  await told.waitFor();
  assert.match(
    await told.innerText(),
    /Host has taken you out of this hub\.\s+To come back, ask for a new invitation\./,
  );
  await waitFor("no more trying", async () => (await ada.getByText("Lost the station").count()) === 0);
  // (the kit's own list of people asks once more, and then once a minute)
  const asked: string[] = [];
  ada.on("request", (r) => r.url().includes("__paperboat") && asked.push(r.url()));
  ada.on("websocket", (socket) => asked.push(socket.url()));
  await new Promise((done) => setTimeout(done, 2500));
  assert.deepEqual(asked, [], "the host's computer is asked nothing more");
  assert.equal(await told.getByRole("button", { name: /^Sign in/ }).count(), 0, "signing in brings nobody back");
  const [file] = await Promise.all([
    ada.waitForEvent("download"),
    told.getByRole("button", { name: "Download draft" }).click(),
  ]);
  const kept = JSON.parse(fs.readFileSync(await file.path(), "utf8")) as { flow: StationFlow["flow"] };
  assert.deepEqual(kept.flow.nodes.find((n) => n.id === "b")?.params, { value: 7 });
  assert.equal(w.values().b, 2, "the file is as it was");
  // closed, the flow is there to read, and takes no change
  await ada.keyboard.press("Escape");
  await told.waitFor({ state: "detached" });
  await drop(ada, "a");
  await new Promise((done) => setTimeout(done, 1000));
  assert.equal(await node(ada, "a").count(), 1);
  await button(ada, "Taken out").click();
  await told.waitFor();
  // looking round the hub asks it nothing either
  await ada.keyboard.press("Escape");
  await told.waitFor({ state: "detached" });
  await ada.locator(".ws-well").click();
  await ada.locator(".hub-fly").waitFor();
  await new Promise((done) => setTimeout(done, 1500));
  assert.deepEqual(asked, [], "the host's computer is asked nothing more");
});

test("a guest whose sign-in ended while the share was down is told so, and takes along what they had typed", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const end = await w.share();
  const ada = await w.guest("Ada");
  await live(ada, 1);
  await end("SIGKILL");
  await ada.getByText("Lost the station").waitFor();
  // typed and not yet entered, with nothing to hear it
  await typing(ada, "b", "7");
  w.forget("Ada");
  await w.share();
  const told = ada.getByRole("dialog", { name: "Access ended" });
  await told.waitFor();
  assert.match(await told.innerText(), /Your sign-in to this hub has ended\./);
  await told.getByRole("button", { name: "Sign in, in a new tab" }).waitFor();
  await waitFor("no more trying", async () => (await ada.getByText("Lost the station").count()) === 0);
  const [file] = await Promise.all([
    ada.waitForEvent("download"),
    told.getByRole("button", { name: "Download draft" }).click(),
  ]);
  const kept = JSON.parse(fs.readFileSync(await file.path(), "utf8")) as { flow: StationFlow["flow"] };
  assert.deepEqual(kept.flow.nodes.find((n) => n.id === "b")?.params, { value: 7 });
  assert.equal(w.values().b, 2, "the file is as it was");
  await ada.keyboard.press("Escape");
  await told.waitFor({ state: "detached" });
  await button(ada, "Access ended").click();
  await told.waitFor();
});

test("a guest's run goes on when the host changes what they may do", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "flow.psf"), JSON.stringify({ ...w.disk(), run: { duration: 10, speed: 1 } }));
  await w.share("--run-code");
  const ada = await w.guest("Ada");
  await live(ada, 1);
  await ada.locator('.run-player button[aria-label="Run"]:enabled').waitFor();
  await ada.keyboard.press(shortcut("r"));
  await ada.locator(".run-status.status-running").waitFor();
  // the page has the run again within a second or two: a failure said in between is noted as it is drawn
  await ada.evaluate(() => {
    const note = () => {
      if (
        document.querySelector(".run-status.status-failed") ||
        document.body.textContent!.includes("went away mid-run")
      )
        document.documentElement.dataset.saidFailed = "";
    };
    new MutationObserver(note).observe(document.body, {
      subtree: true,
      childList: true,
      characterData: true,
      attributes: true,
    });
  });
  // the flow needs no right to run code: losing it cuts the guest's connections, and nothing else
  const back = ada.waitForEvent("websocket");
  await w.may("Ada", "edit");
  await back;
  await ada.locator(".run-status.status-done").waitFor({ timeout: 30_000 });
  assert.equal(await ada.locator("html[data-said-failed]").count(), 0, "the run was never said to have failed");
});

// A flow is taken onto this window's station only where Save alone would tell anybody: not by a guest, whose window
// works in the live flow, and not while another has it open there.
test("a guest gets no Open on their station, nor does the host while a guest has the flow open", {
  skip: skip || (!fs.existsSync(HOST) && "no replacement station (PAPERBOAT_BUILD_TESTS)"),
  timeout: 240_000,
}, async (t) => {
  const w = await lab(t, { PAPERBOAT_STATION: HOST });
  const sha256 = packStation(w.tmp, path.join(w.root, "stations/rig.pst"), w.env);
  writeFlow(w.root, "rig.psf", { name: "tiny", version: "0.1.0", sha256, path: "stations/rig.pst" });
  await w.share("--run-code");
  const ada = await w.guest("Ada");
  const question = (p: Page) => p.getByRole("dialog", { name: "Another station" });
  const keys = (p: Page) => question(p).locator(".dialog-actions button").allInnerTexts();
  const open = async (p: Page, file: string) => {
    await p.keyboard.press(shortcut("o"));
    const picker = p.getByRole("dialog", { name: /^Open a flow or a station/ });
    await picker.locator(`[data-path="${file}"]`).click();
    await picker.getByRole("button", { name: "Open", exact: true }).click();
  };

  await open(ada, "rig.psf");
  await question(ada).waitFor();
  assert.deepEqual(await keys(ada), ["Cancel", "New window", "Switch"]);
  await question(ada).getByRole("button", { name: "Cancel" }).click();

  // the host's window goes to the rig, where flow.psf, a flow on the scratchpad, is another station's
  const host = await w.host();
  await open(host, "stations/rig.pst");
  await question(host).getByRole("button", { name: "Switch" }).click();
  await host.getByRole("region", { name: "tiny, the station" }).waitFor();
  await open(host, "flow.psf");
  await question(host).waitFor();
  assert.deepEqual(await keys(host), ["Cancel", "New window", "Switch"], "Ada has it open");
  await question(host).getByRole("button", { name: "Cancel" }).click();

  await ada.close({ runBeforeUnload: true });
  await waitFor("the key once Ada has left", async () => {
    await open(host, "flow.psf");
    await question(host).waitFor();
    if ((await keys(host)).includes("Open on tiny")) return true;
    await question(host).getByRole("button", { name: "Cancel" }).click();
    return false;
  });

  // with nobody else in it the host takes it: it is their own to save, and then live on the rig
  await question(host).getByRole("button", { name: "Open on tiny" }).click();
  await host.locator(".pg-flow .sum", { hasText: "flow.psf" }).waitFor();
  await host.locator(".pg-flow .dirty").waitFor();
  await host.keyboard.press(shortcut("s"));
  await host.locator(".toast", { hasText: "Saved flow.psf" }).waitFor();
  await live(host, 1);
  const saved = () => JSON.parse(fs.readFileSync(path.join(w.root, "flow.psf"), "utf8"));
  assert.equal(saved().station.name, "tiny");
  assert.equal(saved().station.path, "stations/rig.pst");
  assert.equal(await question(host).count(), 0);
  assert.equal(await host.locator(".pg-flow .dirty").count(), 0);
});

// #1157: closing a window ends nothing in a share. What it runs ends when the host stops sharing.
test("the last guest leaving ends nothing of the share, and stopping the share ends it all", {
  skip: skip || (!fs.existsSync(HOST) && "no replacement station (PAPERBOAT_BUILD_TESTS)"),
  timeout: 240_000,
}, async (t) => {
  const w = await lab(t);
  // the station host a share runs a guest's package with: the one beside its `paperboat`
  fs.symlinkSync(HOST, path.join(w.tmp, "paperboat-station"));
  const sha256 = packStation(w.tmp, path.join(w.root, "stations/rig.pst"), w.env);
  writeFlow(w.root, "rig.psf", { name: "tiny", version: "0.1.0", sha256, path: "stations/rig.pst" });
  const share = await w.share("--run-code");
  /** What the share runs: its page server, its station and the hosts of the packages its guests started. */
  const programs = () =>
    execFileSync("ps", ["-A", "-o", "pid=,ppid=,args="], { encoding: "utf8" })
      .split("\n")
      .map((line) => line.trim().split(/\s+/))
      .filter(
        ([, parent, program]) =>
          parent === String(share.pid) && /\/apps\/simplicial\/bin\/|station$/.test(program ?? ""),
      )
      .map(([pid]) => Number(pid))
      .sort((a, b) => a - b);
  assert.equal(programs().length, 2, "its page server and its station");
  const guest = await w.guest("Ada");
  // a share's server says no count of windows, so a guest is asked nothing when they close
  assert.equal(await guest.evaluate(() => (globalThis as { paperboatWindows?: number }).paperboatWindows), undefined);
  // the guest takes their window to the package, which the share starts
  await guest.keyboard.press(shortcut("o"));
  const picker = guest.getByRole("dialog", { name: /^Open a flow or a station/ });
  await picker.locator('[data-path="rig.psf"]').click();
  await picker.getByRole("button", { name: "Open", exact: true }).click();
  await guest.getByRole("dialog", { name: "Another station" }).getByRole("button", { name: "Switch" }).click();
  await guest.locator(".pg-flow .sum", { hasText: "rig.psf" }).waitFor();
  await waitFor("the share to run the guest's package", () => programs().length === 3);
  const before = programs();
  // the share is what lives and dies: its server is no session on the list, only the host's own page server is
  assert.equal((await running(w.env, "session.list")).length, 1);
  await guest.context().close();
  await sleep(25_000); // past the time a session is given after its last window
  assert.deepEqual(programs(), before);
  await share("SIGTERM");
  await waitFor("what the share ran to end", () => {
    const still = execFileSync("ps", ["-A", "-o", "pid="], { encoding: "utf8" }).split("\n").map(Number);
    assert.deepEqual(
      before.filter((pid) => still.includes(pid)),
      [],
    );
    return true;
  });
});
