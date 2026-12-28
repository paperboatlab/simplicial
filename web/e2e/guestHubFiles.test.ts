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
  makeHubs,
} from "./harness.ts";

test("a shared hub's name shows and hides the files; its icon's hub window has what the hub holds and Sign out", {
  skip: missing,
  timeout: 90000,
}, async () => {
  const tmp = tempDir("guest-hub-files"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(path.join(folder, "packages"), { recursive: true });
  fs.writeFileSync(
    path.join(folder, "one.psf"),
    `${JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: { nodes: [], edges: [] } })}\n`,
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
    token = "x".repeat(48),
    env = testEnv(tmp, { PAPERBOAT_BIN: cli });
  const kids = [spawnServer(web, folder, { ...env, PAPERBOAT_GATEWAY_TOKEN: token })];
  let chrome: Awaited<ReturnType<typeof chromium.launch>> | undefined;
  try {
    await waitForServer(web);
    const [bin, args] = browser()!;
    chrome = await chromium.launch({ executablePath: bin, args });
    const headers = {
      "X-Paperboat-Gateway": token,
      "X-Paperboat-Hub-Id": "one",
      "X-Paperboat-Hub-Name": "Shared hub",
      "X-Paperboat-Session-Id": "guest-files-test",
      "X-Paperboat-Person-Id": "guest-files-test",
      "X-Paperboat-Person-Name": "Test guest",
      "X-Paperboat-Page": "1",
    };
    const context = await chrome.newContext({ extraHTTPHeaders: headers, viewport: { width: 1440, height: 900 } });
    try {
      const page = await context.newPage();
      await page.goto(`http://127.0.0.1:${web}/?open=one%3Aone.psf&nostation=1`);
      const well = page.locator(".ws-well");
      await well.waitFor();

      await well.click();
      await page.locator(".hub-fly .file-row").first().waitFor();
      await well.click();
      await page.locator(".hub-fly").waitFor({ state: "detached" });

      await well.click();
      await page.locator(".hub-fly .file-row").first().waitFor();
      await page.keyboard.press("Escape");
      await page.locator(".hub-fly").waitFor({ state: "detached" });
      await page.waitForFunction(() => document.activeElement?.classList.contains("ws-well"));
      assert.match(
        String(await page.evaluate(() => (document.activeElement as HTMLElement)?.className)),
        /\bws-well\b/,
      );

      // the icon opens the page's own hub window: this hub, what the gateway says it holds, Sign out, no Close hub
      await page.route("**/api/launcher/overview", (route) =>
        route.fulfill({
          json: { holds: { notes: 0, runs: 0, models: 0, files: 7, bytes: 10 }, fileTypes: {}, recent: [] },
        }),
      );
      await page.getByRole("button", { name: "Hub: Shared hub · sign out" }).click();
      const win = page.getByRole("dialog", { name: "Hub" });
      await win.getByText("Shared hub").first().waitFor();
      await win.getByText("files").first().waitFor();
      assert.equal(await win.getByRole("button", { name: "Close hub" }).count(), 0);
      assert.equal(await page.locator(".hub-fly").count(), 0, "the window's key shows no files");
      // the gateway keeps the sign-in: signing out posts to it
      await page.route("**/auth/sign-out", (route) =>
        route.fulfill({ contentType: "text/html", body: "<!doctype html><p>Signed out</p>" }),
      );
      const signedOut = page.waitForRequest((r) => r.url().endsWith("/auth/sign-out") && r.method() === "POST");
      await win.getByRole("button", { name: "Sign out" }).click();
      await signedOut;
      await page.getByText("Signed out").waitFor();
    } finally {
      await context.close();
    }
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});
