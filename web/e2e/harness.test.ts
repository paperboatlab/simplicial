// The e2e harness's DevTools calls never wait for ever: a call the browser doesn't answer fails, naming it, and so do
// the calls in flight when it closes. A hang there kept a timed-out test's station, server and browser alive and the
// whole e2e step running until CI cancelled it (simplicial main at 4bb3783).
import assert from "node:assert/strict";
import fs from "node:fs";
import net from "node:net";
import path from "node:path";
import { test } from "node:test";
import { spawn, spawnSync } from "node:child_process";
import {
  blockOf,
  BLOCKS,
  browser,
  browserEnd,
  cdpCalls,
  knowBrowser,
  port,
  removeTemp,
  ROOT,
  sleep,
  stopAll,
  tempDir,
  waitFor,
} from "./harness.ts";

test("a call the browser answers resolves with its answer; one it doesn't fails, naming it", async () => {
  const sent: string[] = [];
  const calls = cdpCalls((m) => sent.push(m), 50);
  const answered = calls.cmd("Runtime.evaluate", { expression: "1" });
  assert.equal(calls.receive({ id: JSON.parse(sent[0]).id, result: { result: { value: 1 } } }), true);
  assert.deepEqual((await answered).result, { result: { value: 1 } });
  await assert.rejects(
    calls.cmd("Runtime.evaluate", { expression: "new Promise(() => {})" }),
    /Runtime\.evaluate got no answer in 0\.05 s/,
  );
  assert.equal(calls.receive({ id: 99 }), false, "an event or a stale answer is not a call's");
});

test("the browser closing fails every call in flight", async () => {
  const calls = cdpCalls(() => {});
  const a = calls.cmd("Page.navigate", { url: "about:blank" }),
    b = calls.cmd("Runtime.evaluate");
  calls.closed();
  await assert.rejects(a, /closed its connection/);
  await assert.rejects(b, /closed its connection/);
});

test("the message of a call the browser left says how its process ended, and what it said (#241)", async () => {
  const calls = cdpCalls(() => {});
  const a = calls.cmd("Page.navigate", { url: "about:blank" });
  calls.closed(" (it was killed by SIGKILL). It said:\nout of memory");
  await assert.rejects(a, /closed its connection \(it was killed by SIGKILL\)\. It said:\nout of memory/);
  assert.equal(await browserEnd(spawn("true")), "", "a browser it doesn't know says nothing more");
  // a process killed by a signal, and one that is still there
  const dying = spawn(process.execPath, ["-e", "setInterval(() => {}, 1000)"], { stdio: "ignore" });
  knowBrowser(dying, () => "Fatal: no memory\n");
  await sleep(200);
  const was = browserEnd(dying);
  dying.kill("SIGKILL");
  assert.equal(await was, " (it was killed by SIGKILL). It said:\nFatal: no memory");
  const alive = spawn(process.execPath, ["-e", "setInterval(() => {}, 1000)"], { stdio: "ignore" });
  knowBrowser(alive, () => "");
  assert.equal(await browserEnd(alive, 50), " (its process is still running)");
  alive.kill();
});

test("stopAll ends every process, one that ignores SIGTERM too, and returns once they have ended", async () => {
  const deaf = spawn(
    process.execPath,
    ["-e", "process.on('SIGTERM', () => {}); setInterval(() => {}, 1000); console.log('deaf')"],
    { stdio: ["ignore", "pipe", "inherit"] },
  );
  const kids = [spawn(process.execPath, ["-e", "setInterval(() => {}, 1000)"], { stdio: "ignore" }), deaf];
  await new Promise((said) => deaf.stdout.once("data", said)); // its handler is set, however slowly it started
  await stopAll(kids);
  assert.deepEqual(
    kids.map((k) => k.signalCode),
    ["SIGTERM", "SIGKILL"],
  );
});

test("waitFor returns once its check holds, takes a throw as not yet, and fails naming what it waited for", async () => {
  let n = 0;
  await waitFor("the third ask", () => {
    n++;
    if (n === 1) throw new Error("not up");
    return n >= 3;
  });
  assert.equal(n, 3);
  await assert.rejects(
    waitFor("nothing", () => false, 50, 10),
    /waited 0\.05 s for nothing/,
  );
});

test("port gives no port twice, and none that something listens on", async () => {
  const first = await port();
  const taken = net.createServer().listen(first + 1, "127.0.0.1");
  await new Promise((r) => taken.once("listening", r));
  try {
    const all = [first, await port(), await port()];
    assert.ok(!all.includes(first + 1), `${all} without the one in use, ${first + 1}`);
    assert.equal(new Set(all).size, 3, `${all} each once`);
  } finally {
    taken.close();
  }
});

test("two test files side by side never get each other's ports, not even one whose station is stopped (#671)", async () => {
  // the other file's process: told where to look first, it is given 3 ports there, none of ours, and stays till killed
  const mine = await port();
  const other = spawn(
    process.execPath,
    [
      "-e",
      `Math.random = () => ${(blockOf(mine) + 0.5) / BLOCKS};
       import(${JSON.stringify(new URL("./harness.ts", import.meta.url).href)})
         .then(async (h) => console.log("ports", await h.port(), await h.port(), await h.port()));
       setInterval(() => {}, 1000);`,
    ],
    { stdio: ["ignore", "pipe", "inherit"] },
  );
  try {
    let said = "";
    other.stdout.on("data", (d) => (said += d));
    await waitFor("the other's ports", () => /^ports( \d+){3}\n/m.test(said));
    const theirs = (said.match(/\d+/g) ?? []).map(Number);
    assert.ok(
      theirs.every((p) => blockOf(p) !== blockOf(mine)),
      `${theirs}, away from ours at ${mine}`,
    );
  } finally {
    await stopAll([other]);
  }
});

/** The processes whose arguments name `dir`: a browser's, by its profile. */
const naming = (dir: string) =>
  spawnSync("ps", ["-A", "-ww", "-o", "pid=,args="], { encoding: "utf8", maxBuffer: 1 << 26 })
    .stdout.split("\n")
    .filter((line) => line.includes(dir))
    .map((line) => Number.parseInt(line, 10));

/** Whether the process `pid` runs (one that ended and waits to be reaped doesn't). */
const runs = (pid: number) =>
  /^\s*[^Z\s]/.test(spawnSync("ps", ["-o", "stat=", "-p", String(pid)], { encoding: "utf8" }).stdout);

// A run ended from outside reaches no `finally`. A memory cap's SIGKILL takes the runner or a test file's own process.
for (const killed of ["the runner", "a test file's process"])
  test(`a browser, a station and a page server go with their run: ${killed} killed with SIGKILL`, {
    skip: process.platform === "win32" ? "no ps" : !browser() && "no Chromium",
    timeout: 90_000,
  }, async () => {
    const scratch = tempDir("harness-killed");
    const told = path.join(scratch, "held.json");
    // a run of its own, not a part of this one
    const { NODE_TEST_CONTEXT: _, ...env } = process.env;
    const fixture = path.join(import.meta.dirname, "heldBrowserFixture.ts");
    const runner = spawn(process.execPath, ["--import", path.join(ROOT, "web/scripts/kit.ts"), "--test", fixture], {
      env: { ...env, HELD: told },
      stdio: "ignore",
    });
    let held: { pid: number; dir: string; others: number[] } | undefined;
    try {
      await waitFor("the held browser", () => fs.existsSync(told), 60_000);
      held = JSON.parse(fs.readFileSync(told, "utf8")) as { pid: number; dir: string; others: number[] };
      const { dir, others } = held;
      assert.ok(naming(dir).length, "its browser runs");
      assert.ok(others.every(runs), "its station and page server run");
      process.kill(killed === "the runner" ? runner.pid! : held.pid, "SIGKILL");
      const left = () => [...naming(dir), ...others.filter(runs)];
      for (let i = 0; i < 100 && left().length; i++) await sleep(100);
      assert.deepEqual(left(), [], "no process of the browser, the station or the page server stays");
    } finally {
      runner.kill("SIGKILL");
      for (const pid of held ? [held.pid, ...held.others, ...naming(held.dir)] : [])
        try {
          process.kill(pid, "SIGKILL");
        } catch {
          /* gone already */
        }
      await sleep(300);
      for (const dir of [scratch, held?.dir]) if (dir) removeTemp(dir);
    }
  });
