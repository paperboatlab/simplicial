// A person of a shared hub makes a package of the hub's subsystems and packs it, with the desktop's own menu and dialog.
// The host gave no permission to run code. The gateway's headers, `paperboat` and the station are fixtures.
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
import { shortcutModifier } from "./shortcuts.ts";

test("in a shared hub a package of .pss files is made into it and packed, and the rest is the host's", {
  skip: missing,
  timeout: 120000,
}, async () => {
  const tmp = tempDir("guest-package"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(path.join(folder, "lib"), { recursive: true });
  fs.mkdirSync(path.join(folder, ".paperboat"));
  fs.writeFileSync(path.join(folder, ".paperboat", "hub.toml"), 'schema = 3\nid = "one"\n');
  const pss = JSON.stringify({
    paperboat: 1,
    kind: "subsystem",
    name: "tank",
    flow: { nodes: [], edges: [] },
    toolkits: [{ name: "lab-blocks", version: "^0.1.0" }],
  });
  fs.writeFileSync(path.join(folder, "lib", "tank.pss"), pss);
  fs.writeFileSync(path.join(folder, "lib", "tank.runtime.toml"), "[runtime]\n");
  const hubs = JSON.stringify([{ id: "one", name: "Shared hub", path: folder }]);
  // the stand-in CLI: what make and pack write and answer
  fs.writeFileSync(
    cli,
    `#!/usr/bin/env node
const fs = require("node:fs"), path = require("node:path");
const a = process.argv.slice(2), all = a.join(" ");
if (all === "hub list --json") console.log(${JSON.stringify(hubs)});
else if (all === "settings --json") console.log("{}");
else if (all === "app list") console.log("[]");
else if (all.startsWith("package make ")) {
  const name = a[2], at = a.indexOf("--hub"), files = a.slice(3, at), dir = path.join(a[at + 1], "packages", name);
  const unpackaged = [{ kind: "toolkit", name: "lab-blocks", why: name + " needs toolkit lab-blocks, which is in no package" }];
  if (a.includes("--dry-run"))
    console.log(JSON.stringify({ name, folder: dir,
      files: files.map((file) => ({ file, kind: "subsystem-library", label: "Subsystems", by: "app simplicial" })),
      addons: [{ kind: "subsystem-library", name, files }], unpackaged }));
  else {
    fs.mkdirSync(path.join(dir, "subsystem-library"), { recursive: true });
    for (const f of files) fs.copyFileSync(f, path.join(dir, "subsystem-library", path.basename(f)));
    fs.writeFileSync(path.join(dir, "paperboat-package.toml"), '[package]\\nname = "' + name + '"\\nversion = "0.1.0"\\n');
    console.log(JSON.stringify({ name, version: "0.1.0", folder: dir, unpackaged }));
  }
} else if (all.startsWith("package pack ")) {
  fs.writeFileSync(path.join(a[4], path.basename(a[2]) + "-0.1.0.pbpkg"), "");
  console.log("{}");
} else process.exit(1);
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
        "X-Paperboat-Session-Id": "guest-package-test",
        "X-Paperboat-Person-Id": "guest-package-test",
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

    // Show files: both chosen, then Make a package from these…
    await page.locator(".ws-well").click();
    const row = (name: string) => page.locator(".hub-fly .file-row").filter({ hasText: name });
    await row("lib").click();
    for (const name of ["tank.pss", "tank.runtime.toml"])
      await row(name).click({ modifiers: [shortcutModifier().key] });
    await row("tank.pss").click({ button: "right" });
    await page.locator(".file-menu .menu-item").filter({ hasText: "Make a package from these…" }).click();

    // the desktop's dialog: what is the host's is greyed with why
    const dialog = page.locator(".make-package");
    const held = dialog.locator(".choice-row").filter({ hasText: "tank.runtime.toml" });
    await held.filter({ hasText: "needs host permission" }).waitFor();
    assert.ok(await held.locator("input").isDisabled());
    assert.ok(await dialog.getByRole("switch", { name: "Install it for me now" }).isDisabled());
    await dialog.getByText("Only the host can install it.").waitFor();
    await dialog.getByText("Only the host can choose another folder.").waitFor();
    // where the host's home folder and the hub are is the host's to know
    const told = await page.evaluate(async () => (await fetch("/__paperboat/workspace")).json());
    assert.deepEqual([told.home, told.workspace.root], ["", "Shared hub"]);
    assert.ok(!(await page.content()).includes(tmp));

    await dialog.getByRole("textbox", { name: "Name" }).fill("tools");
    await dialog.getByRole("button", { name: "Make package" }).click();
    const made = page.locator(".toast").filter({ hasText: "Shared hub/packages/tools" });
    await made.waitFor();
    // what it needs that is in no package, told where it was made
    const lacks = page.locator(".toast").filter({ hasText: "tools lacks a toolkit it needs" });
    await lacks.getByText("tools needs toolkit lab-blocks, which is in no package").waitFor();
    assert.ok(fs.existsSync(path.join(folder, "packages", "tools", "subsystem-library", "tank.pss")));
    assert.ok(!fs.existsSync(path.join(folder, "packages", "tools", "subsystem-library", "tank.runtime.toml")));
    assert.equal(await made.getByRole("button", { name: "Show in Packages" }).count(), 0);

    // Save as .pbpkg…: to the hub's top, never over the file of that name, and the toast names the one written
    fs.writeFileSync(path.join(folder, "tools-0.1.0.pbpkg"), "kept");
    await made.getByRole("button", { name: "Save as .pbpkg…" }).click();
    await page.locator(".toast").filter({ hasText: "Saved tools-0.1.0-2.pbpkg" }).waitFor();
    assert.ok(fs.existsSync(path.join(folder, "tools-0.1.0-2.pbpkg")));
    assert.equal(fs.readFileSync(path.join(folder, "tools-0.1.0.pbpkg"), "utf8"), "kept");
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});
