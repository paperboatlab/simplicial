// A shared hub for the tests of a real `paperboat share` beside the host's own window (hostShare.test.ts,
// hostShareEnd.test.ts, guestShare.test.ts): the hub with its flow, the host's page server and station, a browser,
// and what two or more of those files use. The share is the one in the Paperboat source the engine is built from
// (engine/cmake/pins.cmake), with its dependencies installed; Malachite is not under test.
import assert from "node:assert/strict";
import { type ChildProcess, execFileSync, spawn } from "node:child_process";
import fs from "node:fs";
import http from "node:http";
import os from "node:os";
import path from "node:path";
import type { TestContext } from "node:test";
import { pathToFileURL } from "node:url";
import { chromium, type Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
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
  spawnServer,
  spawnStation,
  stopAll,
  tempDir,
  testEnv,
  waitFor,
  waitForServer,
} from "./harness.ts";
import { live, node, taken } from "./liveFixture.ts";

/** The Paperboat source the engine was built from: the checkout the configure was told to take, or the pinned one. */
function source() {
  const cache = path.join(BUILD, "CMakeCache.txt");
  const told =
    fs.existsSync(cache) &&
    /^FETCHCONTENT_SOURCE_DIR_PAPERBOAT_SRC:\w+=(.+)$/m.exec(fs.readFileSync(cache, "utf8"))?.[1];
  return told || path.join(BUILD, "_deps/paperboat_src-src");
}
export const skip =
  missing ||
  (fs.existsSync(path.join(source(), "node_modules/@paperboat/client"))
    ? false
    : `no paperboat share (npm ci --workspace=@paperboat/share in ${source()})`);

export const HUB = { id: "h_lab", name: "Furuta Lab" };
export const CODE = "j".repeat(25);
export const seed: StationFlow = {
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
export async function lab(t: TestContext, more: NodeJS.ProcessEnv = {}) {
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

export const shows = (p: Page, id: string, value: number) =>
  waitFor(`${id} to read ${value}`, async () => (await node(p, id).innerText()).split(/\s+/).includes(String(value)));
export const inFile = (what: () => object, expected: object) =>
  waitFor(`the file to have ${JSON.stringify(expected)}`, () => {
    assert.deepEqual(what(), expected);
    return true;
  });
/** A value typed into `id`'s field and not yet entered: what enters it, where the field wasn't left for the window
 *  already (a window that changes servers takes what is typed). */
export async function typing(p: Page, id: string, value: string) {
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
export const blocks = (p: Page) => p.locator(".pg-flow .react-flow__node");
export async function addBlock(p: Page) {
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

export const drop = async (p: Page, id: string) => {
  await node(p, id).locator(".plate").click();
  await p.keyboard.press("Delete");
};
/** As the host renames a file in Malachite: the file, and the hub's log of it. */
export function renameFlow(root: string, to: string) {
  fs.renameSync(path.join(root, "flow.psf"), path.join(root, to));
  const event = { time: new Date().toISOString(), actor: "Host", action: "file.moved", target: to };
  const log = path.join(root, ".paperboat/log/host", `${event.time.slice(0, 7)}.jsonl`);
  fs.mkdirSync(path.dirname(log), { recursive: true });
  fs.appendFileSync(log, `${JSON.stringify({ ...event, details: { from: "flow.psf" } })}\n`);
}
/** From now on the host page's live requests that `held` picks wait for `release()`. With `lost`, the first `steps` among
 *  them reaches the share first, and its answer never reaches the page. */
export async function holding(p: Page, held: (route: string) => boolean, lost = false) {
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
export async function together(w: Awaited<ReturnType<typeof lab>>) {
  const end = await w.share();
  const host = await w.host();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await Promise.all([host, ada, bo].map((p) => live(p, 3)));
  return { end, host, ada, bo };
}
