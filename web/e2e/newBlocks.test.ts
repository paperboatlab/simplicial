// End to end: a toolkit is installed while the page is open. Its blocks are in Ctrl K at once, greyed, with what is missing
// under them: Restart station, which starts the station again, once no run goes. In a shared hub the restart is the host's, and what a guest
// finds is what the share tells them. Paperboat, paperboatd and the share are stand-ins here.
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
import { shortcut } from "./shortcuts.ts";

const block = (id: string, more: object = {}) => ({ id, kind: "block", label: id, installed: true, ...more });
const KALMAN = block("block:control/kalman", {
  label: "Kalman filter",
  description: "Estimates a state from what is measured.",
  alias: ["observer"],
  package: "control",
});

test("the blocks of a toolkit installed with the page open are in Ctrl K, and Restart station is their first step", {
  skip: missing || (process.platform === "win32" && "a Unix socket"),
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("new-blocks"),
    folder = path.join(tmp, "work"),
    run = path.join(tmp, "run"),
    list = path.join(tmp, "list.json"),
    cli = path.join(tmp, "paperboat");
  for (const dir of [folder, run]) fs.mkdirSync(dir);
  fs.writeFileSync(
    path.join(folder, "one.psf"),
    `${JSON.stringify({
      paperboat: 1,
      station: { name: "scratchpad" },
      flow: { nodes: [{ id: "sine", type: "sine", pos: [0, 0] }], edges: [] },
      run: { duration: 600, speed: 1 },
    })}\n`,
  );
  fs.writeFileSync(list, JSON.stringify([block("block:builtin/gain")])); // one the station has
  fs.writeFileSync(cli, `#!/bin/sh\n[ "$*" = "list --json" ] || exit 1\ncat '${list}'\n`, { mode: 0o755 });
  // paperboatd's place: whoever subscribes is told
  const told = new Set<net.Socket>();
  const daemon = net.createServer((s) => {
    s.on("error", () => {});
    s.on("close", () => told.delete(s));
    s.on("data", (d) => {
      answerAsPaperboatd(s, d);
      if (String(d).includes('"subscribe"')) told.add(s);
    });
  });
  await new Promise<void>((up) => daemon.listen(path.join(run, "control.sock"), up));
  const env = testEnv(tmp, { PAPERBOAT_BIN: cli, PAPERBOAT_RUNTIME_DIR: run });
  const app = await startApp(tmp, { folder, env });
  try {
    const { run: js, until, key, cmd, click, settled } = app.page;
    await cmd("Page.navigate", { url: app.url("one.psf") });
    await until("the flow", `document.querySelector(".react-flow__node")`, 40_000);
    await waitFor("the station to follow paperboatd", () => told.size > 0);
    await key("k", "KeyK", 75, 2);
    await until("the search", `document.querySelector(".search input")`);
    await cmd("Input.insertText", { text: "observer" });
    await settled();
    const find = `[...document.querySelectorAll(".search-row")].map((r) => r.textContent)`;
    assert.ok(!(await js<string[]>(find)).some((r) => r.includes("Kalman")));

    // installed now, in a terminal or the Launcher: the search that is open has it
    fs.writeFileSync(list, JSON.stringify([block("block:builtin/gain"), KALMAN]));
    for (const s of told) s.write(`${JSON.stringify({ event: "list.changed" })}\n`);
    await until(
      "the new block",
      `document.querySelector(".search-row.unavailable")?.textContent.includes("Kalman filter")`,
    );
    const rows = await js<string[]>(find);
    const at = rows.findIndex((r) => r.includes("Kalman filter"));
    assert.match(rows[at + 1], /^First: Restart station/);
    await key("Home", "Home", 36);
    await until(
      "why it can't be added yet",
      `document.querySelector(".search-help p")?.textContent === "The station loads it when it starts again."`,
    );
    await app.shot("new-block");
    const [station] = told;

    // while a run goes nothing restarts the station: here, in the Run menu and in Toolkits…, each says why
    const why = "A run is in progress",
      status = `document.querySelector(".run-state")?.dataset.status`;
    await key("Escape", "Escape", 27);
    await until("the search closed", `!document.querySelector(".search")`);
    await key("r", "KeyR", 82, 2);
    await until("the run", `${status} === "running"`, 20_000);
    await key("k", "KeyK", 75, 2);
    await until("the search", `document.querySelector(".search input")`);
    await cmd("Input.insertText", { text: "observer" });
    await until("the first step greyed", `document.querySelector(".search-step")?.closest(".search-row.unavailable")`);
    await key("ArrowDown", "ArrowDown", 40);
    await until("why it waits", `document.querySelector(".search-help p")?.textContent === "${why}."`);
    await app.shot("restart-waits");
    await key("Enter", "Enter", 13);
    await settled();
    assert.ok(await js<boolean>(`!!document.querySelector(".search")`), "Enter does nothing there");
    await key("Escape", "Escape", 27);
    await until("the search closed", `!document.querySelector(".search")`);
    const item = `[...document.querySelectorAll('.menu .menu-item')]`;
    await click(".menubar button", "Run");
    await until("the Run menu", `${item}.some((i) => i.textContent.includes("Restart station"))`);
    assert.deepEqual(
      await js<unknown[]>(
        `${item}.filter((i) => i.textContent.includes("Restart station")).map((i) => [i.ariaDisabled, i.title])`,
      ),
      [["true", why]],
    );
    await app.shot("restart-waits-menu");
    await click(".menu .menu-item", "Toolkits");
    const button = `[...document.querySelectorAll("button")].find((b) => b.textContent.trim() === "Restart station")`;
    await until("Toolkits…", button);
    assert.deepEqual(await js<unknown[]>(`[${button}.disabled, ${button}.title]`), [true, why]);
    await app.shot("restart-waits-toolkits");
    await key("Escape", "Escape", 27);
    await until("Toolkits… closed", `!${button}`);
    assert.ok(told.has(station), "the station that runs is the one there was");
    assert.equal(await js<string>(status), "running");

    // the run ended: the same row restarts it
    await key("k", "KeyK", 75, 2);
    await until("the search", `document.querySelector(".search input")`);
    await cmd("Input.insertText", { text: "cancel" });
    await until("Cancel", `document.querySelector(".search-row")?.textContent.startsWith("Cancel")`);
    await key("Enter", "Enter", 13);
    await until("the run's end", `${status} !== "running"`, 20_000);
    await key("k", "KeyK", 75, 2);
    await until("the search", `document.querySelector(".search input")`);
    await cmd("Input.insertText", { text: "observer" });
    await until("the first step", `document.querySelector(".search-step")?.closest(".search-row:not(.unavailable)")`);
    await key("Home", "Home", 36);
    await key("ArrowDown", "ArrowDown", 40);
    await key("Enter", "Enter", 13);
    await until("the search gone", `!document.querySelector(".search")`);
    // the station's process starts again: it leaves paperboatd and comes back
    await waitFor("the station to restart", () => !told.has(station) && told.size > 0, 60_000);

    // the station that started again tells the page too
    fs.writeFileSync(list, JSON.stringify([block("block:control/lift", { label: "Lift table", package: "control" })]));
    for (const s of told) s.write(`${JSON.stringify({ event: "list.changed" })}\n`);
    await key("k", "KeyK", 75, 2);
    await until("the search", `document.querySelector(".search input")`);
    await cmd("Input.insertText", { text: "lift" });
    await until(
      "the newest block",
      `document.querySelector(".search-row.unavailable")?.textContent.includes("Lift table")`,
    );
    // and the page is on the station again: it can be restarted
    await until("the station back", `document.querySelector(".search-step")?.closest(".search-row:not(.unavailable)")`);
  } finally {
    await app.stop();
    daemon.close();
    for (const s of told) s.destroy();
  }
});

test("in a shared hub Ctrl K has what the share tells, and says that the restart is the host's", {
  skip: missing,
  timeout: 90_000,
}, async () => {
  const tmp = tempDir("guest-new-blocks"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(folder, { recursive: true });
  const hubs = JSON.stringify(makeHubs([{ id: "one", name: "Shared hub", path: folder }]));
  // asked for the host's own list, this Paperboat would answer: the page must not get it
  fs.writeFileSync(
    cli,
    `#!/bin/sh
case "$*" in
  "hub list --json") echo '${hubs}';;
  "settings --json") echo '{}';;
  "list --json") echo '${JSON.stringify([block("block:thesis/secret")])}';;
  *) exit 1;;
esac
`,
    { mode: 0o755 },
  );
  const web = await port(),
    stationPort = await port(),
    token = "x".repeat(48);
  const gateway = {
    "X-Paperboat-Gateway": token,
    "X-Paperboat-Hub-Id": "one",
    "X-Paperboat-Hub-Name": "Shared hub",
    "X-Paperboat-Session-Id": "guest-list-test",
    "X-Paperboat-Person-Id": "guest-list-test",
    "X-Paperboat-Person-Name": "Test guest",
    "X-Paperboat-Station": String(stationPort),
  };
  const kids = [spawnServer(web, folder, { ...testEnv(tmp, { PAPERBOAT_BIN: cli }), PAPERBOAT_GATEWAY_TOKEN: token })];
  let chrome: Awaited<ReturnType<typeof chromium.launch>> | undefined;
  try {
    await waitForServer(web);
    const theirs = await fetch(`http://127.0.0.1:${web}/__paperboat/list`, { headers: gateway });
    assert.equal(theirs.status, 403);
    const [bin, args] = browser()!;
    chrome = await chromium.launch({ executablePath: bin, args });
    const context = await chrome.newContext({ extraHTTPHeaders: gateway, viewport: { width: 1400, height: 900 } });
    const page = await context.newPage();
    const asked: string[] = [];
    await page.route("**/api/launcher/list", (route) => route.fulfill({ json: { rows: [KALMAN] } }));
    await page.routeWebSocket("**/ws/station/*", (socket) => {
      socket.onMessage((data) => asked.push(JSON.parse(String(data)).type));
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
    await page.goto(`http://127.0.0.1:${web}/`);
    await page.waitForFunction(() => document.title.includes("scratchpad"));
    await page.locator(".menubar").waitFor();
    await page.keyboard.press(shortcut("k"));
    await page.locator(".search input").fill("observer");
    await page.locator(".search-row.unavailable").filter({ hasText: "Kalman filter" }).waitFor();
    await page.getByText("The station loads it when the host starts it again.").waitFor();
    assert.equal(await page.locator(".search-step").count(), 0, "nothing a guest can do first");
    // the command says the same
    await page.locator(".search input").fill("restart station");
    await page.locator(".search-row.unavailable").filter({ hasText: "Restart station" }).waitFor();
    await page.getByText("Only the host can restart the station.").waitFor();
    assert.ok(!asked.includes("station.restart"));
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});
