import assert from "node:assert/strict";
import { test } from "node:test";
import { initial, reduce, runWord, type EngineState } from "../src/engine.ts";
import type { ServerMsg } from "../src/protocol.ts";

const play = (messages: ServerMsg[], from: EngineState = initial) => messages.reduce(reduce, from);
const sets = (s: EngineState) => ({
  active: new Set(s.active),
  failed: new Set(s.failed),
  queued: new Set(s.queued),
  cached: new Set(s.cached),
});
const state = (node: string, value: "queued" | "running" | "done" | "cached" | "failed"): ServerMsg => ({
  type: "node.state",
  node,
  state: value,
});

test("node.state: queued, then running, then done or cached; one at a time per block", () => {
  const s1 = play([
    { type: "run.started", run: "r1" },
    state("a", "queued"),
    state("b", "queued"),
    state("c", "queued"),
  ]);
  assert.deepEqual(s1.queued, ["a", "b", "c"]);
  const s2 = play([state("a", "cached"), state("b", "running")], s1);
  assert.deepEqual(s2.queued, ["c"]);
  assert.deepEqual(s2.active, ["b"]);
  assert.deepEqual(s2.cached, ["a"]);
  assert.equal(runWord(sets(s2), "a"), "cached");
  assert.equal(runWord(sets(s2), "b"), "running");
  assert.equal(runWord(sets(s2), "c"), "queued");
  const s3 = play([state("b", "done")], s2);
  assert.equal(runWord(sets(s3), "b"), undefined); // done says nothing
  // A block that fails: failed wins over what it was; what never ran is no longer waiting once the run ends.
  const s4 = play(
    [state("c", "running"), state("c", "failed"), { type: "run.finished", run: "r1", status: "failed" }],
    s3,
  );
  assert.equal(runWord(sets(s4), "c"), "failed");
  assert.deepEqual(s4.queued, []);
  assert.deepEqual(s4.cached, ["a"]); // what the run reused stays said until the next one
  const s5 = play([{ type: "run.finished", run: "r1", status: "cancelled" }], play([state("x", "queued")], s4));
  assert.deepEqual(s5.queued, []);
  const s6 = play([{ type: "run.started", run: "r2" }], s5);
  assert.deepEqual([s6.queued, s6.cached, s6.failed, s6.active], [[], [], [], []]);
});

test("metric and monitor.state change nothing, and are not unknown messages", () => {
  const started = play([{ type: "run.started", run: "r" }]);
  const s = play(
    [
      { type: "metric", node: "solve", series: "residual", x: 0, y: 1 },
      { type: "monitor.state", node: "lamp", state: "trip", t: 1.1, v: 1.1 },
    ],
    started,
  );
  assert.equal(s, started);
});

test("run.sample_times: the run's resolved sample times, by node, for View › Sample times (#126)", () => {
  const nodes = {
    sine: { kind: "continuous" as const },
    pd: { kind: "discrete" as const, period: 0.01 },
    k: { kind: "constant" as const },
  };
  const s = play([
    { type: "run.started", run: "r1" },
    { type: "run.sample_times", run: "r1", nodes },
  ]);
  assert.deepEqual(s.sampleTimes, nodes);
  assert.deepEqual(
    play([{ type: "run.sample_times", run: "old", nodes: {} }], s).sampleTimes,
    nodes,
    "another run's are ignored",
  );
  assert.deepEqual(
    play([{ type: "run.started", run: "r2" }], s).sampleTimes,
    {},
    "a new run starts without the last one's",
  );
});

test("a run's error: its host's (run.finished.error), and the last error it logged that names no block", () => {
  const s = play([
    { type: "run.started", run: "r1" },
    { type: "log", level: "error", text: "pid1: diverged", node: "pid1" },
    { type: "log", level: "warn", text: "slow" },
    { type: "log", level: "error", text: "run setting dt must be more than 0" },
    { type: "run.finished", run: "r1", status: "failed" },
  ]);
  assert.equal(s.run?.status, "failed");
  assert.equal(s.run?.logged, "run setting dt must be more than 0");
  assert.equal(s.run?.error, undefined);
  // an error after the run says nothing of it; the next run starts without it
  assert.equal(play([{ type: "log", level: "error", text: "bad message" }], s).run?.logged, s.run?.logged);
  assert.equal(play([{ type: "run.started", run: "r2" }], s).run?.logged, undefined);
  const oom = "the station ran out of memory: a station may use 1 GiB";
  const host = play([
    { type: "run.started", run: "r3" },
    { type: "run.finished", run: "r3", status: "failed", error: oom },
  ]);
  assert.equal(host.run?.error, oom);
});
