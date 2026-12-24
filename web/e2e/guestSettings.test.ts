// A person of a shared hub picks a theme, then a size: both stay, also after a reload (paperboat-ui#664), and nothing of
// theirs is written into the host's settings. The gateway's headers, `paperboat` and the station are fixtures.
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

test("in a shared hub a second pick in Settings leaves the first, and both are there after a reload", {
  skip: missing,
  timeout: 120000,
}, async () => {
  const tmp = tempDir("guest-settings"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat"),
    written = path.join(tmp, "written");
  fs.mkdirSync(path.join(folder, ".paperboat"), { recursive: true });
  fs.writeFileSync(path.join(folder, ".paperboat", "hub.toml"), 'schema = 3\nid = "one"\n');
  const hubs = JSON.stringify([{ id: "one", name: "Furuta Lab", path: folder }]);
  fs.writeFileSync(
    cli,
    `#!/bin/sh
case "$*" in
  "hub list --json") echo '${hubs}';;
  "settings --json") echo '{}';;
  "settings set"*) echo "$*" >> ${written}; echo '{}';;
  "app list") echo '[]';;
  "example list"*) echo '[]';;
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
      colorScheme: "light",
      extraHTTPHeaders: {
        "X-Paperboat-Gateway": token,
        "X-Paperboat-Hub-Id": "one",
        "X-Paperboat-Hub-Name": "Furuta Lab",
        "X-Paperboat-Session-Id": "guest-settings-test",
        "X-Paperboat-Person-Id": "guest-settings-test",
        "X-Paperboat-Person-Name": "Test guest",
        "X-Paperboat-Station": String(stationPort),
      },
      viewport: { width: 1200, height: 800 },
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
    const look = () =>
      page.evaluate(() => {
        const root = document.documentElement;
        return { theme: root.dataset.theme ?? "", zoom: getComputedStyle(root).zoom };
      });
    const looks = (theme: string, zoom: string) =>
      page.waitForFunction(
        ([theme, zoom]) =>
          document.documentElement.dataset.theme === theme && getComputedStyle(document.documentElement).zoom === zoom,
        [theme, zoom],
        { timeout: 10_000 },
      );
    await page.goto(`http://127.0.0.1:${web}/`);
    await page
      .locator(".menubar .menu-title")
      .filter({ hasText: /^File$/ })
      .click();
    await page.locator(".menu .menu-item").filter({ hasText: "Settings…" }).click();
    const settings = page.getByRole("dialog", { name: "Settings" });
    await settings.getByRole("radio", { name: "Dark" }).click();
    await looks("dark", "1");
    await settings.getByRole("radio", { name: "Large" }).click();
    await looks("dark", "1.25").catch(async () => assert.deepEqual(await look(), { theme: "dark", zoom: "1.25" }));

    await page.reload();
    await page.locator(".menubar").waitFor();
    await looks("dark", "1.25").catch(async () => assert.deepEqual(await look(), { theme: "dark", zoom: "1.25" }));
    assert.ok(!fs.existsSync(written), "nothing of a guest's is written into the host's settings");
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});
