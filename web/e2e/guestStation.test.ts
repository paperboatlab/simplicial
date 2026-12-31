// A person of a shared hub on the station's page: what is the host's (toolkits, the station's restart, Podman's machine,
// the start of an unpackaged station) is greyed or said, and the page asks the station for none of it. The gateway's headers
// and the station are fixtures.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { chromium, type WebSocketRoute } from "playwright-core";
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
  makeHubs,
} from "./harness.ts";
import { shortcut } from "./shortcuts.ts";

test("in a shared hub the host's station commands are greyed with why", { skip: missing, timeout: 90000 }, async () => {
  const tmp = tempDir("guest-station"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(folder, { recursive: true });
  const hubs = JSON.stringify(makeHubs([{ id: "one", name: "Shared hub", path: folder }]));
  fs.writeFileSync(
    cli,
    `#!/bin/sh
case "$*" in
  "hub list --json") echo '${hubs}';;
  "settings --json") echo '{}';;
  "app list") echo '[]';;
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
        "X-Paperboat-Session-Id": "guest-station-test",
        "X-Paperboat-Person-Id": "guest-station-test",
        "X-Paperboat-Person-Name": "Test guest",
        "X-Paperboat-Station": String(stationPort),
      },
      viewport: { width: 1400, height: 900 },
    });
    const page = await context.newPage();
    const asked: string[] = [];
    let station: WebSocketRoute | undefined;
    const toolkit = {
      name: "meshop",
      repo: "https://example.invalid/meshop",
      installed: true,
      required: true,
      version: "1.0.0",
      versions: ["1.1.0", "1.0.0"],
    };
    await page.routeWebSocket("**/ws/station/*", (socket) => {
      station = socket;
      socket.onMessage((data) => asked.push(JSON.parse(String(data)).type));
      for (const message of [
        {
          type: "hello",
          protocol: "paperboat/0",
          engine: "scratchpad",
          station: { visible: false },
          run: { duration: 10 },
        },
        { type: "catalog", blocks: [], objects: [], connectors: {} },
        { type: "scene", entities: [] },
        { type: "graph.load", graph: { nodes: [], edges: [] } },
        { type: "variables.load", variables: [] },
        { type: "toolkits.status", toolkits: [toolkit] },
      ])
        socket.send(JSON.stringify(message));
    });
    await page.goto(`http://127.0.0.1:${web}/`);
    await page.waitForFunction(() => document.title.includes("scratchpad"));

    // Run › Toolkits…: as it is, every key of it greyed
    await page.locator(".menubar .menu-title").filter({ hasText: /^Run$/ }).click();
    await page.locator('.menu .menu-item[role="menuitem"]').filter({ hasText: "Toolkits" }).click();
    await page.getByText("Only the host can install or remove toolkits, or restart the station.").waitFor();
    for (const name of ["Restart station", "Update", "Add toolkits", "Remove meshop", "This station needs it"]) {
      const key = page.locator(".pk").getByRole("button", { name });
      if (await key.count()) assert.equal(await key.first().isDisabled(), true, name);
    }
    assert.ok((await page.locator(".pk button").count()) >= 4, "the keys stay in their places");
    assert.equal(await page.locator(".pk button:enabled").count(), 0);
    await page.keyboard.press("Escape");

    // a toolkit changed by the host: said, with no key to restart
    station!.send(
      JSON.stringify({
        type: "toolkits.status",
        toolkits: [{ ...toolkit, version: "1.1.0" }],
        changed: {
          added: [{ kind: "toolkit", name: "meshop", version: "1.1.0" }],
          removed: [],
          package: { name: "meshop", version: "1.1.0", was: "1.0.0" },
          from: "launcher",
        },
      }),
    );
    const changed = page.locator(".toast").filter({ hasText: "until the host restarts it" });
    await changed.waitFor();
    assert.equal(await changed.getByRole("button", { name: "Restart station" }).count(), 0);

    // Podman without its machine: said, with no key to make it
    station!.send(
      JSON.stringify({ type: "engine.event", event: { event: "engine.machine_missing", engine: "podman" } }),
    );
    const machine = page.locator(".toast").filter({ hasText: "Only the host can set up Podman." });
    await machine.waitFor();
    assert.equal(await machine.getByRole("button", { name: "Make the machine" }).count(), 0);

    assert.deepEqual(
      asked.filter((type) => /^(toolkit\.(un)?install|station\.restart|engine\.machine)$/.test(type)),
      [],
    );
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});

// A shared hub starts packages only: a flow whose station is unpackaged (a folder of the hub, or the hub itself) says that
// it is the host's and how to package it, not that it can't be found or that it is not started (the host may run it).
for (const [where, at, command] of [
  ["a folder of the hub", "stations/furuta/", "paperboat pack stations/furuta"],
  ["the hub itself", "", "paperboat pack ."],
])
  test(`in a shared hub a flow on an unpackaged station (${where}) says how the host shares it`, {
    skip: missing,
    timeout: 90000,
  }, async () => {
    const tmp = tempDir("guest-folder-station"),
      folder = path.join(tmp, "hub"),
      cli = path.join(tmp, "paperboat");
    fs.mkdirSync(path.join(folder, at), { recursive: true });
    fs.writeFileSync(
      path.join(folder, at, "station.toml"),
      '[station]\nformat = 0\nname = "furuta"\nversion = "0.1.0"\nlanguage = "cpp"\n',
    );
    fs.writeFileSync(path.join(folder, at, "main.cpp"), "int main() {}\n");
    fs.writeFileSync(
      path.join(folder, at, "swing.psf"),
      `${JSON.stringify({ paperboat: 1, station: { name: "furuta", path: "." }, flow: { nodes: [], edges: [] } })}\n`,
    );
    const hubs = JSON.stringify(makeHubs([{ id: "one", name: "Shared hub", path: folder }]));
    fs.writeFileSync(
      cli,
      `#!/bin/sh
case "$*" in
  "hub list --json") echo '${hubs}';;
  "settings --json") echo '{}';;
  "app list") echo '[]';;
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
        permissions: ["clipboard-read", "clipboard-write"],
        extraHTTPHeaders: {
          "X-Paperboat-Gateway": token,
          "X-Paperboat-Hub-Id": "one",
          "X-Paperboat-Hub-Name": "Shared hub",
          "X-Paperboat-Session-Id": "guest-folder-test",
          "X-Paperboat-Person-Id": "guest-folder-test",
          "X-Paperboat-Person-Name": "Test guest",
          "X-Paperboat-Station": String(stationPort),
        },
        viewport: { width: 1400, height: 900 },
      });
      const page = await context.newPage();
      // the gateway's list: the shared scratchpad, the window's station
      await page.route("**/__paperboat/stations", (route) =>
        route.fulfill({
          contentType: "application/json",
          body: JSON.stringify([{ engine: "scratchpad", port: stationPort }]),
        }),
      );
      await page.routeWebSocket("**/ws/station/*", (socket) => {
        for (const message of [
          {
            type: "hello",
            protocol: "paperboat/0",
            engine: "scratchpad",
            station: { visible: false },
            workspace: true,
          },
          { type: "catalog", blocks: [], objects: [], connectors: {} },
          { type: "scene", entities: [] },
          { type: "graph.load", graph: { nodes: [], edges: [] } },
          { type: "variables.load", variables: [] },
        ])
          socket.send(JSON.stringify(message));
      });
      await page.goto(`http://127.0.0.1:${web}/?open=${encodeURIComponent(`one:${at}swing.psf`)}`);
      await page.getByText("furuta is an unpackaged station").waitFor({ timeout: 30_000 });
      await page.getByText("Only the host can use it. To share it, the host runs:").waitFor();
      assert.equal(await page.locator(".pb-command code").textContent(), command);
      // the safe keys keep the focus, not Copy
      assert.equal(await page.evaluate(() => document.activeElement?.textContent), "Open without a station");
      await page.getByRole("button", { name: "Copy" }).click();
      assert.equal(await page.evaluate(() => navigator.clipboard.readText()), command);
      await page.getByRole("button", { name: "Copied" }).waitFor();
      assert.doesNotMatch((await page.locator("body").textContent()) ?? "", /Can't find/);
      await context.close();
    } finally {
      await chrome?.close();
      await stopAll(kids);
      removeTemp(tmp);
    }
  });

// The share runs a guest's station as WebAssembly only, and answers any other with a 422 that says nothing.
test("in a shared hub a package the share can't run says who can", { skip: missing, timeout: 90000 }, async () => {
  const tmp = tempDir("guest-no-module"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(folder, { recursive: true });
  const hubs = JSON.stringify(makeHubs([{ id: "one", name: "Shared hub", path: folder }]));
  fs.writeFileSync(
    cli,
    `#!/bin/sh
case "$*" in
  "hub list --json") echo '${hubs}';;
  "settings --json") echo '{}';;
  "app list") echo '[]';;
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
        "X-Paperboat-Session-Id": "guest-module-test",
        "X-Paperboat-Person-Id": "guest-module-test",
        "X-Paperboat-Person-Name": "Test guest",
        "X-Paperboat-Station": String(stationPort),
      },
      viewport: { width: 1400, height: 900 },
    });
    const page = await context.newPage();
    // the gateway's answers: a package it lists, and will not start
    await page.route("**/__paperboat/hub/files*", (route) =>
      route.fulfill({
        contentType: "application/json",
        body: JSON.stringify([
          { path: "tank.pst", kind: "file", station: { name: "tank", version: "1", sha256: "a".repeat(64) } },
        ]),
      }),
    );
    await page.route("**/__paperboat/station/start*", (route) => route.fulfill({ status: 422 }));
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
    await page.locator(".menubar").waitFor();
    await page.keyboard.press(shortcut("k"));
    await page.locator(".search-box input").fill("tank");
    await page.getByRole("option", { name: /Station: tank 1/ }).click();
    const toast = page.locator(".toast").filter({ hasText: "Can't start" });
    await toast.waitFor();
    assert.match((await toast.textContent()) ?? "", /Guests can start only a C\+\+ station packed with WebAssembly/);
    assert.match((await toast.textContent()) ?? "", /Only the host can run this one, on their computer\./);
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});

// The computer is the host's, and so is every install: a share gives a guest no right to it (paperboat-ui#1035).
test("a guest reads that only the host installs a missing board's package, and is offered nothing", {
  skip: missing,
  timeout: 90_000,
}, async () => {
  const tmp = tempDir("guest-board"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(folder, { recursive: true });
  fs.writeFileSync(
    path.join(folder, "uno.psf"),
    JSON.stringify({
      paperboat: 1,
      station: { name: "scratchpad" },
      flow: { nodes: [{ id: "c", type: "constant", pos: [0, 0] }], edges: [] },
      run: { duration: 1, on: "another-package/board" },
    }),
  );
  const hubs = JSON.stringify(makeHubs([{ id: "one", name: "Shared hub", path: folder }]));
  fs.writeFileSync(
    cli,
    `#!/bin/sh
case "$*" in
  "hub list --json") echo '${hubs}';;
  "settings --json") echo '{}';;
  "app list") echo '[]';;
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
        "X-Paperboat-Session-Id": "guest-board-test",
        "X-Paperboat-Person-Id": "guest-board-test",
        "X-Paperboat-Person-Name": "Test guest",
        "X-Paperboat-Station": String(stationPort),
      },
      viewport: { width: 1400, height: 900 },
    });
    const page = await context.newPage();
    const checked: string[] = [];
    page.on("request", (r) => r.url().includes("/__paperboat/package/") && checked.push(r.url()));
    await page.route("**/__paperboat/stations", (route) =>
      route.fulfill({ json: [{ engine: "scratchpad", port: stationPort }] }),
    );
    const constant = { type: "constant", label: "Constant", kind: "source", inputs: [], outputs: [], params: [] };
    await page.routeWebSocket("**/ws/station/*", (socket) => {
      for (const message of [
        { type: "hello", protocol: "paperboat/0", engine: "scratchpad", station: { visible: false }, workspace: true },
        { type: "catalog", blocks: [constant], objects: [], connectors: {} },
        { type: "scene", entities: [] },
        { type: "graph.load", graph: { nodes: [], edges: [] } },
        { type: "variables.load", variables: [] },
      ])
        socket.send(JSON.stringify(message));
    });
    await page.goto(`http://127.0.0.1:${web}/?open=one%3Auno.psf`);
    const said = "This station has no board board of the package another-package. Only the host can install it.";
    await page.locator(".pb-banner").filter({ hasText: said }).waitFor({ timeout: 30_000 });
    assert.equal(await page.getByRole("button", { name: /^Install/ }).count(), 0);
    assert.deepEqual(checked, [], "the guest's page asks nothing of the host's computer");
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});
