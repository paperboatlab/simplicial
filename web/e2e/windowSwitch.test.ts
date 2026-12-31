// A window of Simplicial turned into another app by the switcher's morph (#1157): its server, its scratchpad and the
// station it started stay for Settings' "Keep the previous app running", and past it while a run still goes. Coming
// back ends the wait; after it, all of them end.
import assert from "node:assert/strict";
import http from "node:http";
import type net from "node:net";
import { test } from "node:test";
import { sleep } from "./harness.ts";
import { shortcut } from "./shortcuts.ts";
import { opened, skip } from "./windowFixture.ts";

/** A stand-in Malachite page, and a window on the station turned into it by the switcher's morph (a click on a .md with
 *  Settings' "Straight to the app"), with Settings keeping the app left for `keepMinutes`; `run`: with a run going,
 *  which the switch asks nothing about, of `seconds`. */
async function switchedAway(tag: string, keepMinutes: number, run = false, seconds = 120) {
  const flow = {
    paperboat: 1,
    station: { name: "scratchpad" },
    flow: {
      nodes: [
        { id: "c1", type: "constant", params: {}, pos: [0, 0] },
        { id: "d1", type: "display", params: {}, pos: [200, 0] },
      ],
      edges: [{ from: ["c1", "y"], to: ["d1", "in"] }],
    },
    run: { duration: seconds, speed: 1 },
  };
  const other = http.createServer((_q, r) => r.end("<!doctype html><title>Malachite</title>"));
  await new Promise<void>((done) => other.listen(0, "127.0.0.1", done));
  const there = `http://127.0.0.1:${(other.address() as net.AddressInfo).port}`;
  const apps = [
    { name: "malachite", label: "Malachite", installed: {}, opens: ["md"] },
    { name: "simplicial", label: "Simplicial", installed: {}, opens: ["psf", "pst"] },
  ];
  const win = await opened(
    tag,
    `  "settings --json") echo '${JSON.stringify({ version: 1, otherFiles: "app", keepMinutes })}' ;;
  "app list"*) echo '${JSON.stringify(apps)}' ;;
  "app open "*) echo '{"url":"${there}"}' ;;`,
    { "step.md": "# Step\n", "loop.psf": JSON.stringify(flow) }, // another app's file, and a flow that runs a while
  );
  const asked: string[] = [];
  win.page.on("dialog", (d) => {
    asked.push(d.type());
    void d.accept();
  });
  const pick = async (name: string) => {
    const row = win.page.locator(".hub-fly .file-row", { hasText: name });
    if (!(await row.isVisible())) await win.page.locator(".ws-well").click();
    await row.click();
  };
  if (run) {
    await pick("loop.psf");
    await win.page.locator('.run-player button[aria-label="Run"]:enabled').waitFor();
    await win.page.keyboard.press(shortcut("r"));
    await win.page.locator(".run-status.status-running").waitFor();
  }
  await pick("step.md");
  await win.page.waitForURL((u) => u.href.startsWith(there));
  assert.deepEqual(asked, []);
  const end = async () => {
    other.closeAllConnections();
    other.close();
    await win.end();
  };
  return { ...win, end };
}

test("a window switched to another app keeps its server and stations, and coming back ends the wait", {
  skip,
  timeout: 240_000,
}, async () => {
  const { page, ports, up, gone, end } = await switchedAway("switched", 10, true);
  try {
    await sleep(25_000); // past the time a session is given after its last window
    assert.equal(await up(), 1 + ports.length);
    await page.goBack();
    await page.getByRole("region", { name: /the station$/ }).waitFor();
    await page.close(); // back before its ten minutes: nothing of them is left
    await gone();
  } finally {
    await end();
  }
});

test("a window that doesn't come back from another app ends its server after the time Settings keeps it", {
  skip,
  timeout: 240_000,
}, async () => {
  const { ports, up, gone, end } = await switchedAway("left", 0.5);
  try {
    await sleep(25_000);
    assert.equal(await up(), 1 + ports.length);
    await gone(60); // 30 s of keeping, then the 20 s after a session's last window
  } finally {
    await end();
  }
});

test("a run that is still going when the time is over goes on, and the server ends after it", {
  skip,
  timeout: 240_000,
}, async () => {
  const { ports, up, gone, end } = await switchedAway("calculating", 0.25, true, 60);
  try {
    await sleep(40_000); // past the 15 s it is kept and the 20 s after a session's last window
    assert.equal(await up(), 1 + ports.length, "the run keeps its server");
    await gone(60); // the run's last 20 s, and the 20 s after it
  } finally {
    await end();
  }
});
