// A person of a shared hub copies an example into the hub and opens the hub's recent files, with the desktop's own
// Ctrl K and File menu. The gateway's headers, `paperboat` and the station are fixtures.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { chromium } from "playwright-core";
import {
  browser,
  missing,
  port,
  removeTemp,
  spawnServer,
  stopAll,
  tempDir,
  testEnv,
  waitForServer,
} from "./harness.ts";
import { shortcut } from "./shortcuts.ts";

test("in a shared hub an example is copied into it, and its recent files open", {
  skip: missing,
  timeout: 120000,
}, async () => {
  const tmp = tempDir("guest-examples"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(path.join(folder, "flows"), { recursive: true });
  fs.mkdirSync(path.join(folder, ".paperboat"));
  // a hub has one: without it nothing is written, since a package's folder couldn't be told from another
  fs.writeFileSync(path.join(folder, ".paperboat", "hub.toml"), 'schema = 3\nid = "one"\n');
  fs.writeFileSync(
    path.join(folder, "flows", "swing.psf"),
    `${JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: { nodes: [], edges: [] } })}\n`,
  );
  // the host's recent list: one file of this hub, one of the host's own, and a folder
  const recent = [
    { kind: "file", path: path.join(folder, "flows", "swing.psf"), app: "simplicial", at: 3 },
    { kind: "file", path: path.join(tmp, "private", "notes.psf"), app: "simplicial", at: 2 },
    { kind: "folder", path: folder, app: "simplicial", at: 1 },
  ];
  fs.mkdirSync(path.join(tmp, "home"), { recursive: true });
  fs.writeFileSync(path.join(tmp, "home", "recent.json"), JSON.stringify({ version: 1, recent }));
  const hubs = JSON.stringify([{ id: "one", name: "Shared hub", path: folder }]);
  const examples = JSON.stringify([
    { id: "simplicial/cart", name: "Cart", app: "simplicial", source: "bundled", package: "simplicial" },
    { id: "optimization/sweep", name: "Sweep", app: "simplicial", source: "index", package: "optimization" },
    { id: "thesis/pole", name: "Pole", app: "simplicial", source: "package", package: "thesis" },
  ]);
  const everything = JSON.stringify([
    { id: "example:simplicial/cart", kind: "example", installed: true, from: "paperboat" },
    { id: "example:optimization/sweep", kind: "example", installed: false, from: "paperboat" },
    { id: "example:thesis/pole", kind: "example", installed: true, from: "yours" },
  ]);
  fs.writeFileSync(
    cli,
    `#!/bin/sh
case "$*" in
  "hub list --json") echo '${hubs}';;
  "settings --json") echo '{}';;
  "app list") echo '[]';;
  "example list"*) echo '${examples}';;
  "list --json") echo '${everything}';;
  "example copy simplicial/cart --to "*) mkdir "$5/cart" && echo "{\\"path\\":\\"$5/cart\\"}";;
  *) exit 1;;
esac
`,
    { mode: 0o755 },
  );
  const web = await port(),
    stationPort = await port(),
    token = "x".repeat(48),
    env = testEnv(tmp, { PAPERBOAT_BIN: cli });
  const kids = [spawnServer(web, folder, { ...env, PAPERBOAT_GATEWAY_TOKEN: token })];
  let chrome: Awaited<ReturnType<typeof chromium.launch>> | undefined;
  try {
    await waitForServer(web);
    const [bin, args] = browser()!;
    chrome = await chromium.launch({ executablePath: bin, args });
    const context = await chrome.newContext({
      extraHTTPHeaders: {
        "X-Paperboat-Gateway": token,
        "X-Paperboat-Hub-Id": "one",
        "X-Paperboat-Hub-Name": "Shared hub",
        "X-Paperboat-Session-Id": "guest-examples-test",
        "X-Paperboat-Person-Id": "guest-examples-test",
        "X-Paperboat-Person-Name": "Test guest",
        "X-Paperboat-Station": String(stationPort),
      },
      viewport: { width: 1400, height: 900 },
    });
    const page = await context.newPage();
    await page.routeWebSocket("**/ws/station/*", (socket) => {
      for (const message of [
        { type: "hello", protocol: "paperboat/0", engine: "scratchpad", station: { visible: false }, workspace: true },
        { type: "catalog", blocks: [], objects: [], connectors: {} },
        { type: "scene", entities: [] },
        { type: "graph.load", graph: { nodes: [], edges: [] } },
        { type: "variables.load", variables: [] },
      ])
        socket.send(JSON.stringify(message));
    });
    await page.goto(`http://127.0.0.1:${web}/`);
    await page.waitForFunction(() => document.title.includes("scratchpad"));
    const choose = async (name: string) => {
      await page.keyboard.press(shortcut("k"));
      await page.locator(".search-box input").fill("copy example");
      await page.getByRole("option", { name }).click();
    };

    // the search has Paperboat's examples, and none of the host's own
    await page.keyboard.press(shortcut("k"));
    await page.locator(".search-box input").fill("copy example");
    await page.getByRole("option", { name: "Copy example: Cart" }).waitFor();
    assert.equal(await page.getByRole("option", { name: "Copy example: Pole" }).count(), 0);
    await page.keyboard.press("Escape");

    // one of a package the host doesn't have: its row says so, and nothing is copied
    await choose("Copy example: Sweep");
    await page.locator(".toast").filter({ hasText: "Sweep is in the package optimization" }).waitFor();

    await choose("Copy example: Cart");
    await page.locator(".toast").filter({ hasText: "Copied to cart" }).waitFor();
    assert.ok(fs.statSync(path.join(folder, "cart")).isDirectory());
    await choose("Copy example: Cart");
    await page.locator(".toast").filter({ hasText: "cart is already in the hub" }).waitFor();

    // File › Open recent: this hub's files only, and the list is the host's to clear
    await page
      .locator(".menubar .menu-title")
      .filter({ hasText: /^File$/ })
      .click();
    await page.locator('.menu .menu-item[role="menuitem"]').filter({ hasText: "Open recent" }).click();
    const item = (text: string) => page.locator(".menu .menu-item").filter({ hasText: text });
    await item("swing.psf").waitFor();
    assert.equal(await item("notes.psf").count(), 0);
    assert.ok(await item("Clear recent").isDisabled());
    await item("swing.psf").click();
    await page.waitForFunction(() => document.title.includes("swing"));
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});
