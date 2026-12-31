// End to end: Ctrl K finds what is not installed. "kalman" offers the block of a package you don't have: Enter shows what
// the package adds, installs it, starts the station again and puts the block on the flow, whose own blocks stay. The
// other rows of Paperboat's list are there too: an app that is installed, a setting, a page of the guide. With a
// Paperboat that has no such list the search is what it was. In a shared hub nothing installs, and nothing of the host's
// is named. Paperboat, paperboatd and the share are stand-ins; the toolkit is a real plugin.
import assert from "node:assert/strict";
import fs from "node:fs";
import net from "node:net";
import path from "node:path";
import { test } from "node:test";
import { chromium } from "playwright-core";
import {
  answerAsPaperboatd,
  browser,
  missing,
  port,
  removeTemp,
  spawnServer,
  startApp,
  stopAll,
  tempDir,
  testEnv,
  waitFor,
  waitForServer,
  makeHubs,
} from "./harness.ts";
import { skipScratch, TOOLKITS } from "./solverStation.ts";
import { shortcut } from "./shortcuts.ts";

const row = (id: string, more: object = {}) => ({
  id,
  kind: id.split(":")[0],
  label: id,
  description: "",
  alias: [],
  installed: false,
  from: "built-in",
  ...more,
});
const KALMAN = row("block:control/kalman", {
  label: "Kalman filter",
  description: "Estimates a state from what is measured.",
  alias: ["observer"],
  package: "control",
});
const CONTROL = row("package:control", { label: "control", description: "Control blocks.", package: "control" });
const LIST = [
  row("app:simplicial", { label: "Simplicial", installed: true }),
  row("app:julix", { label: "Julix", description: "Notebooks.", alias: ["notebook"], installed: true }),
  row("app:articula", { label: "Articula", description: "Models.", alias: ["modelica"] }),
  CONTROL,
  KALMAN,
];
const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      { id: "sine", type: "sine", pos: [0, 0] },
      { id: "gain", type: "gain", pos: [760, 0] }, // the middle is free
    ],
    edges: [],
  },
  run: { duration: 1 },
};
const PLAN = {
  dry_run: true,
  ok: true,
  package: { name: "control", version: "0.3.1" },
  addons: [{ kind: "toolkit", name: "control", state: "install", handler: { label: "Simplicial toolkit" } }],
};

/** A folder with a flow, and `paperboat` standing in for the real one: `cases` are its commands (a shell `case`). */
function stage(tag: string, cases: string) {
  const tmp = tempDir(tag),
    folder = path.join(tmp, "work"),
    run = path.join(tmp, "run"),
    cli = path.join(tmp, "paperboat"),
    said = path.join(tmp, "said");
  for (const dir of [folder, run]) fs.mkdirSync(dir);
  fs.writeFileSync(path.join(folder, "one.psf"), `${JSON.stringify(FLOW)}\n`);
  fs.writeFileSync(cli, `#!/bin/sh\necho "$*" >> '${said}'\ncase "$*" in\n${cases}\n  *) exit 1;;\nesac\n`, {
    mode: 0o755,
  });
  return { tmp, folder, run, cli, asked: () => fs.readFileSync(said, "utf8").trim().split("\n") };
}
const ROWS = `[...document.querySelectorAll(".search-row")].map((r) => r.textContent)`;
/** A picture in light and in dark, with SIMPLICIAL_E2E_SHOTS set. */
async function inBoth(app: Awaited<ReturnType<typeof startApp>>, name: string) {
  if (!process.env.SIMPLICIAL_E2E_SHOTS) return;
  for (const theme of ["dark", "light"]) {
    await app.page.run(`document.documentElement.dataset.theme = "${theme}"`);
    await new Promise((r) => setTimeout(r, 500)); // the colours fade
    await app.shot(`${name}-${theme}`);
  }
}
const NODES = `[...document.querySelectorAll(".react-flow__node")].map((n) => n.dataset.id).sort()`;

test("kalman offers the control package, installs it and adds the block", {
  skip: skipScratch || (process.platform === "win32" && "a Unix socket"),
  timeout: 240_000,
}, async () => {
  const tmp0 = tempDir("search-install-files"),
    list = path.join(tmp0, "list.json"),
    after = path.join(tmp0, "after.json");
  fs.writeFileSync(list, JSON.stringify(LIST));
  fs.writeFileSync(after, JSON.stringify(LIST.map((r) => ("package" in r ? { ...r, installed: true } : r))));
  const s = stage(
    "search-install",
    `  "list --json") cat '${list}';;
  "package install control --dry-run --json") echo '${JSON.stringify(PLAN)}';;
  "package install control@0.3.1") echo "Fetching control 0.3.1"; mkdir -p "$PAPERBOAT_HOME/toolkits"
    cp -r '${path.join(TOOLKITS, "continuoustest")}' "$PAPERBOAT_HOME/toolkits/control"; cp '${after}' '${list}';;
  "app open julix "*) echo '{"url":"http://127.0.0.1:9/"}';;`,
  );
  // paperboatd's place: whoever subscribes is told
  const told = new Set<net.Socket>();
  const daemon = net.createServer((c) => {
    c.on("error", () => {});
    c.on("close", () => told.delete(c));
    c.on("data", (d) => {
      answerAsPaperboatd(c, d);
      if (String(d).includes('"subscribe"')) told.add(c);
    });
  });
  await new Promise<void>((up) => daemon.listen(path.join(s.run, "control.sock"), up));
  const env = testEnv(s.tmp, { PAPERBOAT_BIN: s.cli, PAPERBOAT_RUNTIME_DIR: s.run });
  const app = await startApp(s.tmp, { folder: s.folder, env });
  try {
    const { run: js, until, key, cmd, settled } = app.page;
    const lists = () => s.asked().filter((c) => c === "list --json").length;
    const type = async (text: string) => {
      await key("k", "KeyK", 75, 2);
      await until("the search", `document.querySelector(".search input")`);
      for (const c of text) await cmd("Input.insertText", { text: c });
      await settled();
    };
    const shut = async () => {
      await key("Escape", "Escape", 27);
      await until("the search closed", `!document.querySelector(".search")`);
    };
    await cmd("Page.navigate", { url: app.url("one.psf") });
    await until("the flow", `document.querySelector(".react-flow__node")`, 40_000);
    await waitFor("the station to follow paperboatd", () => told.size > 0);
    await waitFor("the list asked for", () => lists() === 1);

    // what isn't this app's own: another app, one that is not installed, a setting, the guide
    await type("notebook");
    await until("Julix, from the list", `document.querySelector(".search-row")?.textContent.includes("Julix")`);
    // a search opened before the list's answer is there asks once more (the kit's doing): counted from its rows on
    const start = lists();
    await shut();
    await type("modelica");
    assert.match((await js<string[]>(ROWS)).join("\n"), /Articula/);
    await until("what a click does", `document.querySelector(".search-help")?.textContent.includes("Opens Paperboat")`);
    await shut();
    await type("keep running");
    assert.match((await js<string[]>(ROWS)).join("\n"), /General/);
    await shut();
    await type("getting started");
    assert.match((await js<string[]>(ROWS)).join("\n"), /Getting started with Simplicial/);
    await shut();
    assert.equal(lists(), start, "no question on a key, nor each time the search opens");

    // Enter on the block: the window with what comes
    await type("kalman");
    await until("the block", `document.querySelector(".search-row")?.textContent.includes("Kalman filter")`);
    await until(
      "what a click does",
      `document.querySelector(".search-help")?.textContent.includes("Installs the package control, then adds the block")`,
    );
    await inBoth(app, "search-kalman");
    await key("Enter", "Enter", 13);
    await until("the offer", `document.querySelector(".offer-adds")?.textContent.includes("control")`);
    await inBoth(app, "search-kalman-offer");
    assert.match(await js<string>(`document.querySelector(".dialog p").textContent`), /control 0\.3\.1/);
    const [before] = told;
    await js(`document.querySelector(".dialog-actions button.primary").click()`);
    await waitFor("the install", () => s.asked().includes("package install control@0.3.1"));
    await until("the block on the flow", `${NODES}.some((id) => id.startsWith("kalman"))`, 60_000);
    assert.equal((await js<string[]>(NODES)).length, 3, "one of it, and the flow's own blocks");
    await until("the window closed", `!document.querySelector(".dialog")`);
    assert.ok(!told.has(before), "the station started again");
    await inBoth(app, "search-kalman-added");

    // as this page installed, and as its station came back: what was said meanwhile it did not hear
    await waitFor("the list asked for again", () => lists() === start + 2);

    // paperboatd says that the list changed: the block is the station's own now
    await waitFor("the station to follow paperboatd again", () => told.size > 0);
    for (const c of told) c.write(`${JSON.stringify({ event: "list.changed" })}\n`);
    await waitFor("the list asked for once more", () => lists() === start + 3);
    await type("kalman");
    const now = await js<string[]>(ROWS);
    assert.equal(now.filter((r) => r.includes("Kalman filter")).length, 1);
    assert.ok(!now.some((r) => r.includes("install")), now.join("\n"));
    await shut();
    assert.deepEqual(app.page.errors, []);
  } finally {
    await app.stop();
    removeTemp(tmp0);
    daemon.close();
    for (const c of told) c.destroy();
  }
});

test("with a Paperboat that has no list, the search is what it was", { skip: missing, timeout: 120_000 }, async () => {
  const s = stage(
    "search-older",
    `  "list --json") echo '{"error": "no command (list) · paperboat help lists them", "msg": "paperboat.msg.no-command"}'; exit 2;;`,
  );
  const app = await startApp(s.tmp, { folder: s.folder, env: testEnv(s.tmp, { PAPERBOAT_BIN: s.cli }) });
  try {
    const { run: js, until, key, cmd, settled } = app.page;
    await cmd("Page.navigate", { url: app.url("one.psf") });
    await until("the flow", `document.querySelector(".react-flow__node")`, 40_000);
    await key("k", "KeyK", 75, 2);
    await until("the search", `document.querySelector(".search input")`);
    await cmd("Input.insertText", { text: "gain" });
    await until("its own block", `document.querySelector(".search-row")?.textContent.startsWith("Gain")`);
    await waitFor("the list asked for", () => s.asked().includes("list --json"));
    await settled();
    const said = await js<string[]>(`[...document.querySelectorAll(".toast")].map((t) => t.textContent)`);
    assert.deepEqual(
      said.filter((t) => !t.startsWith("Opened one.psf")),
      [],
      "nothing is said of it",
    );
    assert.ok(!(await js<string[]>(ROWS)).some((r) => r.includes("install")));
    await js(`document.querySelector(".search input").select()`);
    await cmd("Input.insertText", { text: "kalman" });
    await until("nothing by that name", `!document.querySelector(".search-row")`);
    await inBoth(app, "search-kalman-older");
    assert.deepEqual(app.page.errors, []);
  } finally {
    await app.stop();
  }
});

// a guest may edit a hub, and only look at a shared example: neither installs, nor finds what the host has
for (const access of ["edit", "look"] as const)
  test(`a guest who may ${access === "edit" ? "edit" : "only look"} finds nothing to install and nothing of the host's`, {
    skip: missing,
    timeout: 90_000,
  }, async () => {
    const s = stage(
      `search-guest-${access}`,
      `  "hub list --json") echo '${JSON.stringify([{ id: "one", name: "Shared hub", path: "HUB" }])}' | sed "s|HUB|$HUB|";;
  "settings --json") echo '{}';;
  "list --json") echo '${JSON.stringify([row("package:thesis-secret", { installed: true, package: "thesis-secret" })])}';;`,
    );
    const web = await port(),
      stationPort = await port(),
      token = "x".repeat(48);
    const gateway = {
      "X-Paperboat-Gateway": token,
      "X-Paperboat-Hub-Id": "one",
      "X-Paperboat-Hub-Name": "Shared hub",
      "X-Paperboat-Session-Id": `guest-search-${access}`,
      "X-Paperboat-Person-Id": `guest-search-${access}`,
      "X-Paperboat-Person-Name": "Test guest",
      "X-Paperboat-Station": String(stationPort),
    };
    const env = testEnv(s.tmp, {
      PAPERBOAT_BIN: s.cli,
      HUB: s.folder,
      PAPERBOAT_GATEWAY_TOKEN: token,
      ...(access === "look" ? { PAPERBOAT_EXAMPLE: "lab/one" } : {}),
    });
    makeHubs([{ id: "one", name: "Shared hub", path: s.folder }]);
    const kids = [spawnServer(web, s.folder, env)];
    let chrome: Awaited<ReturnType<typeof chromium.launch>> | undefined;
    try {
      await waitForServer(web);
      for (const at of ["app/open?app=julix", "package/install?package=control&version=0.3.1", "launcher?page=apps"]) {
        const r = await fetch(`http://127.0.0.1:${web}/__paperboat/${at}`, {
          method: "POST",
          headers: { ...gateway, "X-Paperboat-Page": "1" },
        });
        assert.equal(r.status, 403, at);
      }
      const [bin, args] = browser()!;
      chrome = await chromium.launch({ executablePath: bin, args });
      const context = await chrome.newContext({ extraHTTPHeaders: gateway, viewport: { width: 1400, height: 900 } });
      const page = await context.newPage();
      // a share that told more than it must would still get no row
      await page.route("**/api/launcher/list", (route) => route.fulfill({ json: { rows: LIST } }));
      await page.routeWebSocket("**/ws/station/*", (socket) => {
        for (const message of [
          {
            type: "hello",
            protocol: "paperboat/0",
            engine: "scratchpad",
            workspace: true,
            station: { visible: false },
            run: { duration: 10 },
          },
          { type: "catalog", blocks: [], objects: [], connectors: {} },
          { type: "scene", entities: [] },
          { type: "graph.load", graph: { nodes: [], edges: [] } },
          { type: "variables.load", variables: [] },
        ])
          socket.send(JSON.stringify(message));
      });
      const listed = page.waitForResponse("**/api/launcher/list");
      await page.goto(`http://127.0.0.1:${web}/`);
      await page.waitForFunction(() => document.title.includes("scratchpad"));
      await page.locator(".menubar").waitFor();
      await listed;
      await page.keyboard.press(shortcut("k"));
      for (const word of ["kalman", "control", "articula", "thesis", "install"]) {
        await page.locator(".search input").fill(word);
        await page.waitForTimeout(100);
        // a page of the guide may name them, and one of its headings is "Articula": it is the rows of the list that
        // aren't there
        const rows = await page.locator('.search-row:not([id*="guide:"])').allTextContents();
        const told = (r: string) => /thesis/.test(r) || LIST.slice(2).some((l) => r.startsWith(l.label));
        assert.ok(!rows.some(told), rows.join("\n"));
        assert.equal(await page.getByText("Not installed", { exact: true }).count(), 0, word);
      }
      // what is a guest's as well: a setting, a page of the guide
      await page.locator(".search input").fill("getting started");
      await page.locator(".search-row").filter({ hasText: "Getting started with Simplicial" }).first().waitFor();
      await page.locator(".search input").fill("minimap");
      await page.locator(".search-row").filter({ hasText: "Simplicial" }).first().waitFor();
      assert.ok(!s.asked().includes("list --json"), "the host's own list is never asked for a guest");
      await context.close();
    } finally {
      await chrome?.close();
      await stopAll(kids);
      removeTemp(s.tmp);
    }
  });
