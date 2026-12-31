// A shared hub's guest opens a flow whose .pss needs toolkits the station hasn't (paperboat#1254): the needs notice says
// the host has to install them, with no key, from the station's own list: the host's `paperboat` is not asked. The
// gateway's headers, `paperboat` and the station are fixtures.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { chromium } from "playwright-core";
import {
  browser,
  makeHubs,
  missing,
  port,
  removeTemp,
  spawnServer,
  stopAll,
  tempDir,
  testEnv,
  waitForServer,
} from "./harness.ts";

test("in a shared hub a flow's missing toolkits are the host's to install: the rows say it and offer nothing", {
  skip: missing,
  timeout: 90000,
}, async () => {
  const tmp = tempDir("guest-needs"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat"),
    said = path.join(tmp, "said");
  fs.mkdirSync(folder);
  const flow = {
    paperboat: 1,
    station: { name: "scratchpad" },
    flow: {
      nodes: [],
      edges: [],
      groups: [{ id: "lift", kind: "subsystem", nodes: [], pos: [0, 0], source: { path: "lift-control.pss" } }],
    },
  };
  const pss = {
    paperboat: 1,
    kind: "subsystem",
    name: "lift-control",
    toolkits: [{ name: "control", version: "^0.3.1" }, { name: "meshop" }],
    flow: { nodes: [{ id: "k", type: "lqr", pos: [0, 0] }], edges: [] },
  };
  fs.writeFileSync(path.join(folder, "lift.psf"), JSON.stringify(flow));
  fs.writeFileSync(path.join(folder, "lift-control.pss"), JSON.stringify(pss));
  const hubs = JSON.stringify(makeHubs([{ id: "one", name: "Shared hub", path: folder }]));
  fs.writeFileSync(
    cli,
    `#!/bin/sh
printf '%s\\n' "$*" >> '${said}'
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
        "X-Paperboat-Session-Id": "guest-needs-test",
        "X-Paperboat-Person-Id": "guest-needs-test",
        "X-Paperboat-Person-Name": "Test guest",
        "X-Paperboat-Station": String(stationPort),
      },
      viewport: { width: 1400, height: 900 },
    });
    const page = await context.newPage();
    await page.route("**/__paperboat/stations", (route) =>
      route.fulfill({
        contentType: "application/json",
        body: JSON.stringify([{ engine: "scratchpad", port: stationPort }]),
      }),
    );
    let station: { send: (text: string) => void } | undefined;
    const toolkits = [
      { name: "builtin", repo: "", installed: true, builtin: true },
      { name: "control", repo: "", installed: false, builtin: false, blocks: ["lqr"] },
    ];
    await page.routeWebSocket("**/ws/station/*", (socket) => {
      station = socket;
      for (const message of [
        { type: "hello", protocol: "paperboat/0", engine: "scratchpad", station: { visible: false }, workspace: true },
        { type: "catalog", blocks: [], objects: [], connectors: {} },
        { type: "scene", entities: [] },
        { type: "graph.load", graph: { nodes: [], edges: [] } },
        { type: "variables.load", variables: [] },
        { type: "toolkits.status", toolkits },
      ])
        socket.send(JSON.stringify(message));
    });
    await page.goto(`http://127.0.0.1:${web}/?open=one%3Alift.psf`);
    const notice = page.locator(".needs-notice");
    await notice.waitFor();
    assert.equal(await notice.getAttribute("aria-label"), "lift-control.pss needs 2 packages.");
    await notice.getByText("its block lqr").waitFor();
    assert.equal(await notice.getByText("isn't installed. The host has to install it.").count(), 2);
    assert.equal(await notice.getByRole("button", { name: /^(Install|Update|Find in Packages)/ }).count(), 0);
    // SIMPLICIAL_E2E_SHOTS=<folder>: what the guest sees, light and dark
    if (process.env.SIMPLICIAL_E2E_SHOTS)
      for (const colorScheme of ["light", "dark"] as const) {
        await page.emulateMedia({ colorScheme, reducedMotion: "reduce" });
        await page.waitForTimeout(500);
        await page.screenshot({ path: path.join(process.env.SIMPLICIAL_E2E_SHOTS, `guest-needs-${colorScheme}.png`) });
      }
    // once the host has installed them the station says so, and the notice goes
    station!.send(
      JSON.stringify({
        type: "toolkits.status",
        toolkits: [
          toolkits[0],
          { ...toolkits[1], installed: true, version: "0.3.1" },
          { name: "meshop", repo: "", installed: true, builtin: false },
        ],
      }),
    );
    await notice.waitFor({ state: "detached" });
    assert.ok(!fs.readFileSync(said, "utf8").includes("package check"), "the host's paperboat was asked for a guest");
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});
