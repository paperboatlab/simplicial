// Save results in a shared hub: one person signed in through Paperboat's gateway runs a flow and saves its results, and
// another finds the file in Files and opens it. The share's run is not kept among the host's own. An installed suite
// test, as sharedWorkspace.test.ts: it runs with SIMPLICIAL_SHARE_GATEWAY set to the gateway bundle and the matching
// apps in the sandbox's Paperboat home; the gateway is one that names a share's folder for its runs.
import assert from "node:assert/strict";
import { spawn, spawnSync } from "node:child_process";
import { once } from "node:events";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { pathToFileURL } from "node:url";
import { chromium, type Page } from "playwright-core";
import { browser, endsWithUs, port, ROOT, tempDir, removeTemp, waitFor } from "./harness.ts";
import { shortcut } from "./shortcuts.ts";

if (process.env.SIMPLICIAL_E2E_TMP) process.env.TMPDIR = process.env.SIMPLICIAL_E2E_TMP;
const gateway = process.env.SIMPLICIAL_SHARE_GATEWAY;

const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      { id: "step", type: "step", pos: [0, 0] },
      { id: "arm", type: "transfer_fn", params: { num: "9", den: "1 1.2 9" }, pos: [240, 0] },
      { id: "scope", type: "scope", pos: [520, 0] },
    ],
    edges: [
      { from: ["step", "y"], to: ["scope", "a"] },
      { from: ["step", "y"], to: ["arm", "u"] },
      { from: ["arm", "y"], to: ["scope", "b"] },
    ],
  },
  run: { duration: 3, speed: 0 },
};

test("a person in a shared hub saves a run's results, and another finds the file in Files and opens it", {
  skip: !gateway || !browser(),
  timeout: 100000,
}, async (t) => {
  const root = tempDir("shared-results"),
    id = crypto.randomUUID();
  const home = process.env.PAPERBOAT_HOME!;
  const codes = await import(pathToFileURL(path.join(home, "apps/malachite/server/shareCode.ts")).href);
  fs.mkdirSync(path.join(root, ".paperboat"));
  fs.writeFileSync(path.join(root, ".paperboat/hub.toml"), `schema = 3\nid = "${id}"\nname = "Lab"\n`);
  fs.writeFileSync(path.join(root, "response.psf"), JSON.stringify(FLOW));
  const registry = path.join(home, "hubs.toml");
  const entry = `\n[[hub]]\nid = "${id}"\npath = ${JSON.stringify(root)}\nplace = "local"\n`;
  fs.appendFileSync(registry, entry);
  const web = await port();
  const url = `http://127.0.0.1:${web}/h/${id}/simplicial/`;
  const child = endsWithUs(
    spawn(process.execPath, [gateway!, root], {
      env: { ...process.env, PAPERBOAT_SHARE_PORT: String(web) },
      stdio: ["ignore", "ignore", "inherit"],
    }),
  );
  const exit = once(child, "exit");
  const [bin, args] = browser()!;
  const chrome = await chromium.launch({ executablePath: bin, args });
  t.after(async () => {
    await chrome.close();
    if (child.exitCode === null) child.kill();
    await exit;
    fs.rmSync(codes.codeFile(root), { force: true });
    fs.writeFileSync(registry, fs.readFileSync(registry, "utf8").replace(entry, ""));
    removeTemp(root);
  });
  await waitFor("gateway", async () => (await fetch(url)).status === 401);
  const login = async (name: string) => {
    const p = await (await chrome.newContext({ viewport: { width: 1350, height: 860 } })).newPage();
    await p.goto(url);
    await p.locator("input[name=name]").fill(name);
    await p.locator("input[name=code]").fill(codes.readCode(root));
    await p.locator("input[name=code]").press("Enter");
    await p.locator(".ws-well").waitFor();
    return p;
  };
  const row = (p: Page, name: string) => p.locator(".hub-fly .file-row").filter({ hasText: name });
  const hostRuns = () => {
    const spool = path.join(home, "cache/pbr/spool/simplicial");
    return fs.existsSync(spool) ? fs.readdirSync(spool).sort() : [];
  };
  const kept = hostRuns();

  const a = await login("Ada");
  await a.locator(".ws-well").click();
  await row(a, "response.psf").click();
  await a.locator(".pg-flow .sum").filter({ hasText: "response.psf" }).waitFor();
  await a.keyboard.press(shortcut("r"));
  await a.locator('.run-state[data-status="done"]').waitFor();
  await a.keyboard.press(shortcut("Alt+s"));
  assert.equal(await a.locator('.save-run input[aria-label="Name"]').inputValue(), "runs/response.pbr");
  await a.locator(".save-run").getByRole("button", { name: "Save", exact: true }).click();
  await a.getByText("Saved runs/response.pbr", { exact: true }).waitFor();
  assert.deepEqual(hostRuns(), kept);

  const b = await login("Bo");
  await b.locator(".ws-well").click();
  await row(b, "runs").click();
  await row(b, "response.pbr").click();
  await b.getByText("response.pbr", { exact: true }).first().waitFor();
  await b.waitForURL(/\/malachite\//);

  // what Bo opened is Ada's run: every sample of the Scope's two signals
  const read = spawnSync(
    process.execPath,
    ["--import", "./web/scripts/kit.ts", "web/scripts/results-read.ts", "--json", path.join(root, "runs/response.pbr")],
    { cwd: ROOT, encoding: "utf8" },
  );
  assert.equal(read.status, 0, read.stderr);
  const results = JSON.parse(read.stdout.trim().split("\n").at(-1)!);
  assert.deepEqual([results.signals, results.start, results.stop], [["scope.a", "scope.b"], 0, 3]);
});
