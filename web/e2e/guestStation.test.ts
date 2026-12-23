// A person of a shared hub on the station's page: what is the host's (toolkits, the station's restart, Podman's machine,
// the start of a station folder) is greyed or said, and the page asks the station for none of it. The gateway's headers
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
} from "./harness.ts";

test("in a shared hub the host's station commands are greyed with why", { skip: missing, timeout: 90000 }, async () => {
  const tmp = tempDir("guest-station"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(folder, { recursive: true });
  const hubs = JSON.stringify([{ id: "one", name: "Shared hub", path: folder }]);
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
        "X-Paperboat-Station": "51301",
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
          added: [{ name: "meshop", version: "1.1.0" }],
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

// A shared hub starts packages only: a flow whose station is a folder of the hub says so, not that it can't be found.
test("in a shared hub a flow on a station folder says only the host can start it", {
  skip: missing,
  timeout: 90000,
}, async () => {
  const tmp = tempDir("guest-folder-station"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(path.join(folder, "stations/furuta"), { recursive: true });
  fs.writeFileSync(
    path.join(folder, "stations/furuta/station.toml"),
    '[station]\nformat = 0\nname = "furuta"\nversion = "0.1.0"\n',
  );
  fs.writeFileSync(
    path.join(folder, "stations/furuta/swing.psf"),
    `${JSON.stringify({ paperboat: 1, station: { name: "furuta", path: "." }, flow: { nodes: [], edges: [] } })}\n`,
  );
  const hubs = JSON.stringify([{ id: "one", name: "Shared hub", path: folder }]);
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
        "X-Paperboat-Session-Id": "guest-folder-test",
        "X-Paperboat-Person-Id": "guest-folder-test",
        "X-Paperboat-Person-Name": "Test guest",
        "X-Paperboat-Station": "51301",
      },
      viewport: { width: 1400, height: 900 },
    });
    const page = await context.newPage();
    // the gateway's list: the shared scratchpad, the window's station
    await page.route("**/__paperboat/stations", (route) =>
      route.fulfill({
        contentType: "application/json",
        body: JSON.stringify([{ engine: "scratchpad", port: 51301 }]),
      }),
    );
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
    await page.goto(`http://127.0.0.1:${web}/?open=${encodeURIComponent("one:stations/furuta/swing.psf")}`);
    await page.getByText("furuta is not started").waitFor({ timeout: 30_000 });
    await page.getByText("Only the host can start it.").waitFor();
    await page.getByRole("button", { name: "Open without a station" }).waitFor();
    assert.doesNotMatch((await page.locator("body").textContent()) ?? "", /Can't find/);
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});
