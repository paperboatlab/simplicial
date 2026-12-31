// A window turned into another app keeps its page server, its scratchpad and its station for Settings' "Keep the previous
// app running", and past it while a run still goes; coming back ends that wait.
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
async function switchedAway(tag: string, keepMinutes: number, run = false, seconds?: number) {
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
    seconds,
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
