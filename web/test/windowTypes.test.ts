// The windows are the kit's types (paperboat-ui's Dialog): none of Simplicial's sets a size or a scroll of its own, and
// each of its own (windowTypes.page.tsx), with more in it than fits, keeps its corners and keys and has nothing cut at a
// text size of 125 % in 960 by 600 and in a narrow window. In a browser; skipped without a Chrome.
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { after, before, test } from "node:test";
import { pathToFileURL } from "node:url";
import { windowFaults, windowRules } from "@paperboatlab/ui/window-rules";
import { build } from "esbuild";
import { type Browser, chromium, type Page } from "playwright-core";
import { findBrowser } from "../e2e/browser.ts";

const found = findBrowser();
const options = { skip: !found && "no Chrome (set CHROME)", timeout: 120_000 };
const dir = fs.mkdtempSync(path.join(os.tmpdir(), "windows-"));
let browser: Browser | undefined, page: Page, url: string;

test("no window of Simplicial's sets a size or a scroll of its own", () => {
  assert.deepEqual(windowRules(path.join(import.meta.dirname, "../src")), []);
});

before(async () => {
  if (!found) return;
  await build({
    entryPoints: [path.join(import.meta.dirname, "windowTypes.page.tsx")],
    outfile: path.join(dir, "page.js"),
    bundle: true,
    format: "iife",
    jsx: "automatic",
    loader: { ".woff2": "file", ".woff": "file", ".ttf": "file" },
    define: { __VERSION__: '"0"' },
    logLevel: "error",
  });
  fs.writeFileSync(
    path.join(dir, "page.html"),
    '<!doctype html><meta charset="utf-8"><link rel="stylesheet" href="page.css"><body><div id="root"></div><script src="page.js"></script>',
  );
  url = pathToFileURL(path.join(dir, "page.html")).href;
  browser = await chromium.launch({ executablePath: found[0], args: found[1] });
  page = await browser.newPage();
});
after(async () => {
  await browser?.close();
  fs.rmSync(dir, { recursive: true, force: true });
});

for (const [say, width, height, scale] of [
  ["at a text size of 125 % in 960 by 600", 960, 600, 1.25],
  ["in a narrow window", 640, 640, 1],
] as const)
  test(`every window keeps its corners and keys, and nothing is cut, ${say}`, options, async () => {
    await page.setViewportSize({ width, height });
    await page.goto(url);
    await page.waitForFunction("!!window.windows");
    const names = await page.evaluate(() => (window as unknown as { windows: string[] }).windows);
    const faults: string[] = [];
    for (const name of names) {
      // a new load each time: the address differs before its #, so that the page is built anew
      await page.goto(`${url}?w=${name}#${name}`);
      await page.waitForFunction("!!window.windows");
      await page.evaluate((s) => window.applyScale(s), scale);
      await page.locator(".dialog").waitFor();
      await page.evaluate(
        () => new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(() => setTimeout(r, 200)))),
      );
      for (const fault of await page.evaluate(windowFaults)) faults.push(`${name}: ${fault}`);
    }
    assert.deepEqual(faults, []);
  });
