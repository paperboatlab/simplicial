// Browser test for one-key "Update and open" (reopen) across both useExampleOffer and useFileNeeds:
//   - dry-run returning `ends` -> shows "Update and open", reopen sentence, working warning (when underway), and ends
//     line before the key; pressing it runs the --reopen route.
//   - older Paperboat (no `ends` / error) -> gracefully falls back to "Open Launcher".
//   - guest in a shared hub -> no reopen/install key and no dry-run request.
import assert from "node:assert/strict";
import fs from "node:fs";
import { createServer } from "node:http";
import os from "node:os";
import path from "node:path";
import { test } from "node:test";
import { build } from "esbuild";
import { chromium, type Browser } from "playwright-core";
import { findBrowser } from "./browser.ts";

function json(response: import("node:http").ServerResponse, status: number, value: unknown) {
  response.writeHead(status, { "content-type": "application/json" });
  response.end(JSON.stringify(value));
}

const NEEDS_APP = {
  app: "simplicial",
  label: "Simplicial",
  needed: "0.20.0",
  have: "0.19.0",
  action: "update",
  example: "Pendulum",
};

const ENDS = [{ kind: "people", words: "2 people are in Lab; what runs there ends" }];

test("example offer and file needs use one-key Update and open, fall back on older Paperboat, and withhold it from guests", {
  timeout: 90_000,
  skip: !findBrowser(),
}, async () => {
  const scratch = fs.mkdtempSync(path.join(os.tmpdir(), "sim-reopen-"));
  const bundle = path.join(scratch, "fixture.js");
  const entry = path.resolve(import.meta.dirname, "reopenFixture.tsx");
  await build({
    entryPoints: [entry],
    bundle: true,
    format: "iife",
    platform: "browser",
    target: "es2022",
    outfile: bundle,
    jsx: "automatic",
    define: { __DOCS__: JSON.stringify("next") },
    loader: { ".css": "empty", ".woff2": "empty", ".woff": "empty", ".ttf": "empty" },
    logLevel: "silent",
  });

  const asked: string[] = [];
  let mode: "reopen" | "old" = "reopen";

  const server = createServer((request, response) => {
    const url = new URL(request.url ?? "/", "http://127.0.0.1");
    const shared = url.pathname.startsWith("/h/demo/simplicial");
    const route = shared ? url.pathname.slice("/h/demo/simplicial".length) || "/" : url.pathname;
    if (route === "/fixture.js") {
      response.writeHead(200, { "content-type": "text/javascript" });
      response.end(fs.readFileSync(bundle));
      return;
    }
    if (route === "/" || route === "/working" || (shared && route === "/guest")) {
      const guest = shared ? "1" : "0";
      const working = route === "/working" ? "1" : "0";
      const base = shared ? "/h/demo/simplicial" : "";
      response.writeHead(200, { "content-type": "text/html" });
      response.end(
        `<!doctype html><html data-guest="${guest}" data-working="${working}" data-base="${base}"><body><div id="root"></div><script src="/fixture.js"></script></body></html>`,
      );
      return;
    }
    if (route.startsWith("/__paperboat/")) asked.push(`${route}${url.search}`);
    if (route === "/__paperboat/example/open") {
      json(response, 409, { error: "Simplicial 0.20.0 needed", needs_app: NEEDS_APP });
      return;
    }
    if (route === "/__paperboat/app/reopen") {
      if (url.searchParams.get("dry") === "1") {
        if (mode === "old") {
          response.writeHead(502, { "content-type": "text/plain" });
          response.end("unknown flag --reopen");
          return;
        }
        json(response, 200, { app: "simplicial", ends: ENDS });
        return;
      }
      json(response, 200, { handed: true });
      return;
    }
    if (route === "/__paperboat/package/check") {
      json(response, 200, [
        {
          kind: "toolkit",
          name: "control",
          range: "^0.3.1",
          state: "missing",
          have: null,
          from: null,
          install: { package: "control", version: "0.3.1", update: false },
        },
      ]);
      return;
    }
    if (route === "/__paperboat/package/plan") {
      const appUpdates = [{ app: "simplicial", label: "Simplicial", from: "0.19.0", to: "0.20.0", needed: "0.20.0" }];
      json(response, 200, mode === "old" ? { app_updates: appUpdates } : { app_updates: appUpdates, ends: ENDS });
      return;
    }
    if (route === "/__paperboat/package/install") {
      if (url.searchParams.has("id")) {
        json(response, 200, { state: "done", line: "", error: "" });
      } else {
        json(response, 202, { id: 9 });
      }
      return;
    }
    if (route === "/__paperboat/launcher") {
      json(response, 200, {});
      return;
    }
    response.writeHead(404, { "content-type": "text/plain" });
    response.end("not found");
  });

  await new Promise<void>((resolve, reject) => {
    server.once("error", reject);
    server.listen(Number(process.env.SIMPLICIAL_E2E_PORT ?? 0), "127.0.0.1", resolve);
  });
  const address = server.address();
  assert.ok(address && typeof address !== "string");
  const base = `http://127.0.0.1:${address.port}`;
  const browserCommand = findBrowser();
  assert.ok(browserCommand);
  let browser: Browser | undefined;
  try {
    if (path.basename(browserCommand[0]) === "flatpak") {
      const launcher = path.join(scratch, "chromium-launcher");
      fs.writeFileSync(
        launcher,
        `#!/bin/sh\nexec xvfb-run -a dbus-run-session -- "${browserCommand[0]}" run --filesystem=${scratch} org.chromium.Chromium "$@"\n`,
        { mode: 0o755 },
      );
      browser = await chromium.launch({ executablePath: launcher });
    } else {
      browser = await chromium.launch({
        executablePath: browserCommand[0],
        args: browserCommand[1],
        headless: !process.env.DISPLAY,
        env: { ...process.env, NO_AT_BRIDGE: "1" },
      });
    }
    const context = await browser.newContext({ viewport: { width: 1200, height: 800 }, reducedMotion: "reduce" });
    const page = await context.newPage();

    // 1. Example offer with --reopen and working=true
    asked.length = 0;
    mode = "reopen";
    await page.goto(`${base}/working`);
    await page.getByRole("button", { name: "Open example" }).click();
    const dialog = page.locator(".dialog");
    await dialog.waitFor();
    const text = await dialog.textContent();
    assert.match(text ?? "", /Simplicial saves your work, closes, updates and opens again where you were\./);
    assert.match(
      text ?? "",
      /Simplicial is still working\. Closing now stops it; what it is doing or hasn't saved is lost\./,
    );
    assert.match(text ?? "", /2 people are in Lab; what runs there ends\./);
    await dialog.getByRole("button", { name: "Update and open" }).click();
    await dialog.waitFor({ state: "detached" });
    assert.deepEqual(asked, [
      "/__paperboat/example/open?id=Rigs%2FPendulum",
      "/__paperboat/app/reopen?action=update&app=simplicial&dry=1",
      "/__paperboat/app/reopen?action=update&app=simplicial&example=Rigs%2FPendulum",
    ]);

    // 2. Example offer with older Paperboat -> falls back to Open Launcher
    asked.length = 0;
    mode = "old";
    await page.goto(`${base}/`);
    await page.getByRole("button", { name: "Open example" }).click();
    await dialog.waitFor();
    assert.doesNotMatch((await dialog.textContent()) ?? "", /is still working/);
    await dialog.getByRole("button", { name: "Open Launcher" }).click();
    await dialog.waitFor({ state: "detached" });
    assert.ok(asked.includes("/__paperboat/launcher?page=apps"), asked.join("\n"));

    // 3. Package needs offer with --reopen and working=true
    asked.length = 0;
    mode = "reopen";
    await page.goto(`${base}/working`);
    await page.getByRole("button", { name: "Check file" }).click();
    await page.getByRole("button", { name: "Install control 0.3.1" }).click();
    await dialog.waitFor();
    const pkgText = await dialog.textContent();
    assert.match(pkgText ?? "", /Simplicial saves your work, closes, updates and opens again where you were\./);
    assert.match(
      pkgText ?? "",
      /Simplicial is still working\. Closing now stops it; what it is doing or hasn't saved is lost\./,
    );
    assert.match(pkgText ?? "", /2 people are in Lab; what runs there ends\./);
    await dialog.getByRole("button", { name: "Update and open" }).click();
    await dialog.waitFor({ state: "detached" });
    assert.ok(asked.includes("/__paperboat/package/plan?package=control&version=0.3.1&reopen=1"), asked.join("\n"));
    assert.ok(asked.includes("/__paperboat/package/install?package=control&version=0.3.1&reopen=1"), asked.join("\n"));

    // 4. Package needs offer with older Paperboat (no ends) -> falls back to Open Launcher
    asked.length = 0;
    mode = "old";
    await page.goto(`${base}/`);
    await page.getByRole("button", { name: "Check file" }).click();
    await page.getByRole("button", { name: "Install control 0.3.1" }).click();
    await dialog.waitFor();
    await dialog.getByRole("button", { name: "Open Launcher" }).click();
    await dialog.waitFor({ state: "detached" });
    assert.ok(asked.includes("/__paperboat/launcher?page=apps"), asked.join("\n"));

    // 5. Guest in a shared hub gets no reopen/install key and never requests dry run
    asked.length = 0;
    mode = "reopen";
    await page.goto(`${base}/h/demo/simplicial/guest`);
    await page.getByRole("button", { name: "Open example" }).click();
    await dialog.waitFor();
    assert.equal(
      await dialog.getByRole("button", { name: /Update and open|Install and open|Open Launcher/ }).count(),
      0,
    );
    await dialog.getByRole("button", { name: "Close" }).click();
    await dialog.waitFor({ state: "detached" });
    await page.getByRole("button", { name: "Check file" }).click();
    await page.locator(".needs-notice").waitFor();
    assert.equal(
      await page
        .locator(".needs-notice")
        .getByRole("button", { name: /Install|Update and open|Open Launcher/ })
        .count(),
      0,
    );
    assert.ok(!asked.some((u) => u.includes("/app/reopen") || u.includes("/package/plan")), asked.join("\n"));
  } finally {
    await browser?.close();
    server.closeAllConnections();
    server.close();
    fs.rmSync(scratch, { recursive: true, force: true });
  }
});
