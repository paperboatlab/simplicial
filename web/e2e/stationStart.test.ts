// A waiting flow reads the existing station status record. Drive that record through a slow
// Podman and runtime start without starting or changing a host VM.
import assert from "node:assert/strict";
import fs from "node:fs";
import net from "node:net";
import path from "node:path";
import { test } from "node:test";
import { sleep, spawnStation, startApp, tempDir, testEnv } from "./harness.ts";

test("a slow station start shows Podman and runtime phases, then clears on failure, retry and ready", async () => {
  const tmp = tempDir("station-start");
  const folder = path.join(tmp, "project");
  const runtime = path.join(tmp, "runtime");
  fs.mkdirSync(folder);
  const env = testEnv(tmp, { PAPERBOAT_RUNTIME_DIR: runtime });
  const app = await startApp(tmp, { folder, env, station: false });
  const record = path.join(runtime, `starting-${process.pid}.json`);
  const save = (state: "building" | "starting" | "failed", stage: string, error?: string) => {
    fs.mkdirSync(runtime, { recursive: true });
    const now = Date.now();
    const doc = {
      name: "station-start-fixture",
      dir: folder,
      port: app.station,
      pid: process.pid,
      state,
      stage,
      started_at_ms: now,
      updated_at_ms: now,
      ...(error ? { error } : {}),
    };
    const tmpFile = `${record}.tmp`;
    fs.writeFileSync(tmpFile, `${JSON.stringify(doc)}\n`);
    fs.renameSync(tmpFile, record);
  };

  try {
    await app.page.run(`location.href = ${JSON.stringify(app.url())}`);
    await app.page.until("idle retry text", `document.body.innerText.includes("retrying")`);

    // the stages before a runtime is named have no words of their own, and are a start all the same
    save("starting", "prepare");
    await app.page.until("a start with no words yet", `!document.body.innerText.includes("retrying")`);
    save("building", "compile");
    await sleep(1500);
    assert.equal(await app.page.run(`document.body.innerText.includes("retrying")`), false);

    save("starting", "podman");
    await app.page.until("Podman startup text", `document.body.innerText.includes("Starting Podman")`);
    assert.equal(await app.page.run(`document.body.innerText.includes("retrying")`), false);

    save("starting", "runtime:python@3.12");
    await app.page.until("Python runtime startup text", `document.body.innerText.includes("Starting Python 3.12")`);
    assert.equal(await app.page.run(`document.body.innerText.includes("retrying")`), false);

    fs.rmSync(record);
    await app.page.until("cancelled start to clear", `document.body.innerText.includes("retrying")`);
    save("starting", "runtime:julia@1.11.9");
    await app.page.cmd("Page.reload", { ignoreCache: true });
    await app.page.until(
      "reloaded Julia runtime startup text",
      `document.body.innerText.includes("Starting Julia 1.11.9")`,
    );
    assert.equal(await app.page.run(`document.body.innerText.includes("retrying")`), false);

    save("failed", "podman", "the Podman machine is missing");
    await app.page.until(
      "missing-machine failure text",
      `document.body.innerText.includes("station-start-fixture didn't start") && document.body.innerText.includes("the Podman machine is missing")`,
    );
    assert.equal(await app.page.run(`document.body.innerText.includes("retrying")`), false);

    save("starting", "runtime:python@3.12");
    await app.page.until("recovered startup text", `document.body.innerText.includes("Starting Python 3.12")`);
    // the station's own record takes the start's place a moment before the window is connected to it
    const up = net.createServer((socket) => socket.destroy());
    await new Promise<void>((done) => up.listen(app.station, "127.0.0.1", done));
    const running = path.join(runtime, `station-${app.station}.json`);
    fs.writeFileSync(running, JSON.stringify({ port: app.station, pid: process.pid, station_dir: folder }));
    fs.rmSync(record);
    await sleep(2500); // the status is read each second
    assert.equal(await app.page.run(`document.body.innerText.includes("retrying")`), false);
    fs.rmSync(running);
    await new Promise((done) => up.close(done));
    const station = spawnStation(app.station, folder, env);
    app.kids.push(station);
    await app.page.until(
      "station ready",
      `document.body.innerText.includes("Flow") && !document.body.innerText.includes("Starting Python 3.12")`,
    );
  } finally {
    await app.stop();
  }
});

test("a station that didn't start: the way on without it lies under Retry and Show log, not on them", async () => {
  const tmp = tempDir("station-failed-layout");
  const folder = path.join(tmp, "project");
  const runtime = path.join(tmp, "runtime");
  fs.mkdirSync(folder);
  fs.mkdirSync(runtime);
  fs.writeFileSync(path.join(folder, "a.psf"), "{}");
  const env = testEnv(tmp, { PAPERBOAT_RUNTIME_DIR: runtime });
  const app = await startApp(tmp, { folder, env, station: false });
  try {
    await app.page.cmd("Emulation.setDeviceMetricsOverride", {
      width: 900,
      height: 705,
      deviceScaleFactor: 1,
      mobile: false,
    });
    const error = "cannot listen on the port: SocketServer::listen() error calling bind at address 127.0.0.1 : ";
    const now = Date.now();
    fs.writeFileSync(
      path.join(runtime, `starting-${process.pid}.json`),
      JSON.stringify({
        name: "station-start-fixture",
        dir: folder,
        port: app.station,
        pid: process.pid,
        state: "failed",
        stage: "starting",
        started_at_ms: now,
        updated_at_ms: now,
        error: `${error}Address already in use`,
      }),
    );
    const url = new URL(app.url());
    url.searchParams.set("open", ":a.psf");
    url.searchParams.set("start", JSON.stringify({ folder, path: "." }));
    await app.page.run(`location.href = ${JSON.stringify(url.href)}`);
    await app.page.until(
      "the failure and its keys",
      `[...document.querySelectorAll(".splash-stage .key, .splash-more .key")].length === 3`,
    );
    // whichever of the three keys another one lies over
    const covered = await app.page.run(`(() => {
      const keys = [...document.querySelectorAll(".splash-stage .key, .splash-more .key")];
      const boxes = keys.map((k) => [k.textContent.trim(), k.getBoundingClientRect()]);
      return boxes.filter(([name, a]) =>
        boxes.some(([other, b]) => name !== other && a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom),
      ).map(([name]) => name);
    })()`);
    assert.deepEqual(covered, []);
  } finally {
    await app.stop();
  }
});

test("Choose a station stays open, with the address typed so far, while the page asks for a station again", async () => {
  const tmp = tempDir("station-asks");
  const folder = path.join(tmp, "project");
  fs.mkdirSync(folder);
  const app = await startApp(tmp, { folder, env: testEnv(tmp), station: false });
  try {
    await app.page.run(`location.href = ${JSON.stringify(app.url())}`);
    const field = `document.querySelector('input[aria-label="Station address"]')`;
    await app.page.until("Choose a station", `!!${field}`);
    await app.page.run(`(window.typedIn = ${field}).focus()`);
    await app.page.cmd("Input.insertText", { text: "51399" });
    await sleep(3000); // it asks each second
    assert.equal(await app.page.run(`window.typedIn.isConnected && window.typedIn.value`), "51399");
  } finally {
    await app.stop();
  }
});
