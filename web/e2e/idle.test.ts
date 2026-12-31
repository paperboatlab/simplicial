// End to end: a window nobody touches changes nothing on its page. It asks its server every second (who else is in the
// hub, the variables Julix shares), and each answer, the same as the last, redrew the whole window: React writes an
// input's name and type again with every draw, so the page never stood still.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { makeHubs, missing, sleep, startApp, tempDir, testEnv } from "./harness.ts";

/** What the page changed in the last three seconds, by element. The app's mark folds by itself now and then. */
const CHANGES = `new Promise((done) => {
  const changed = new Set();
  const watch = new MutationObserver((records) => {
    for (const { target, type, attributeName } of records) {
      const at = target.nodeType === 1 ? target : target.parentElement;
      if (!at.closest(".app-mark")) changed.add(at.tagName.toLowerCase() + "." + at.getAttribute("class") + " " + (attributeName ?? type));
    }
  });
  watch.observe(document, { subtree: true, childList: true, attributes: true, characterData: true });
  setTimeout(() => { watch.disconnect(); done([...changed]); }, 3000);
})`;

test("an idle window on a hub, its files open, changes nothing on its page", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("idle");
  const folder = path.join(tmp, "hub");
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "idle.psf"),
    `${JSON.stringify({
      paperboat: 1,
      station: { name: "scratchpad" },
      flow: { nodes: [{ id: "c", type: "constant", params: { value: 2 }, pos: [0, 0] }], edges: [] },
    })}\n`,
  );
  // a `paperboat` that lists this one hub
  const cli = path.join(tmp, "paperboat");
  const hubs = JSON.stringify(makeHubs([{ id: "idle", name: "Idle hub", path: folder }]));
  fs.writeFileSync(cli, `#!/bin/sh\n[ "$*" = "hub list --json" ] || exit 1\necho '${hubs}'\n`, { mode: 0o755 });
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { PAPERBOAT_BIN: cli }) });
  const { page } = app;
  try {
    const { cmd, run, until, key } = page;
    await cmd("Page.navigate", { url: app.url("idle.psf") });
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40_000);
    await key("E", "KeyE", 69, 2 | 8); // Ctrl Shift E: Files
    await until("the files", `document.body.innerText.includes("idle.psf")`);
    // it settles: toasts leave, the canvas stops gliding
    let changed = await run<string[]>(CHANGES);
    for (const end = Date.now() + 30_000; changed.length && Date.now() < end; await sleep(500))
      changed = await run<string[]>(CHANGES);
    assert.deepEqual(changed, []);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
