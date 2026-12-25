// The run notch at rest (simplicial#204): the run's state as its key visual, and the fidelity in words.
import assert from "node:assert/strict";
import { test } from "node:test";
import { aheadOf, failureShown, fidelity, ownerOf, peekOf, runTakes, stopsIn } from "../src/runNotch.ts";
import type { RunState } from "../src/engine.ts";

const run = (status: RunState["status"], progress: number, simTime?: number): RunState => ({
  id: "r1",
  status,
  progress,
  simTime,
});

test("none yet: ▶ Run, an empty grabber", () => {
  assert.deepEqual(peekOf(null, 6, null), { icon: "play", progress: 0, tone: "accent", text: "Run" });
});

test("running: a ring and the grabber fill with its progress, and its time", () => {
  assert.deepEqual(peekOf(run("running", 0.4), 6, null), {
    ring: 0.4,
    progress: 0.4,
    tone: "accent",
    text: "2.4",
    unit: "s",
  });
  // until cancelled: no end, so a full ring, no grabber, the run's own clock
  assert.deepEqual(peekOf(run("running", 0, 12.34), 0, null), {
    ring: 1,
    progress: null,
    tone: "accent",
    text: "12.3",
    unit: "s",
  });
});

test("a replay: the playhead in the grabber; done: ✓ and its length; failed: ⚠ in red; cancelled: where it stopped", () => {
  const replay = { active: true, playing: true, time: 1.5, from: 0, to: 6 };
  assert.deepEqual(peekOf(run("done", 1), 6, replay), {
    icon: "debug-pause",
    progress: 0.25,
    tone: "accent",
    text: "1.5",
    unit: "s",
  });
  assert.deepEqual(peekOf(run("done", 1), 6, null), {
    icon: "check",
    progress: 1,
    tone: "accent",
    text: "6.0",
    unit: "s",
  });
  assert.deepEqual(peekOf(run("failed", 0.5), 6, null), {
    icon: "error",
    progress: 0.5,
    tone: "danger",
    text: "failed",
  });
  assert.deepEqual(peekOf(run("cancelled", 0.5, 3), 6, null), {
    icon: "debug-stop",
    progress: 0.5,
    tone: "accent",
    text: "3.0",
    unit: "s",
  });
});

test("the fidelity: the solver the run uses and its clock step", () => {
  assert.equal(fidelity({}, { solver: "rk45", dt: 0.01 }), "RK45 · dt 0.01 s");
  assert.equal(fidelity({ solver: "euler", dt: 0.001 }, { solver: "rk45", dt: 0.01 }), "Euler · dt 0.001 s");
});

test("the fidelity's clock step is rounded as the app's other numbers are: four significant digits", () => {
  // example 08's camera at 60 frames a second: its station says dt = 1/60
  assert.equal(fidelity({}, { solver: "rk45", dt: 1 / 60 }), "RK45 · dt 0.01667 s");
  assert.equal(fidelity({ dt: 1 / 3 }, { solver: "rk45", dt: 0.01 }), "RK45 · dt 0.3333 s");
  assert.equal(fidelity({}, { solver: "rk45", dt: 0.1 + 0.2 }), "RK45 · dt 0.3 s");
  assert.equal(fidelity({}, { solver: "rk45", dt: 1e-5 }), "RK45 · dt 0.00001 s");
});

test("a failed run's replay: the playhead and the line take the place of its error while it replays (#289)", () => {
  const replay = { active: true, playing: false, time: 1, from: 0, to: 1.25 };
  assert.equal(failureShown(run("failed", 0.5), false, null), true);
  assert.equal(failureShown(run("failed", 0.5), false, replay), false);
  assert.equal(failureShown(run("failed", 0.5), true, null), false, "a new run is running");
  assert.equal(failureShown(run("done", 1), false, null), false);
});

test("a station reservation can be cancelled before the run starts", async () => {
  const { initial, reduce } = await import("../src/engine.ts");
  const waiting = reduce(initial, { type: "run.queued", run: "next" });
  assert.equal(waiting.run?.waiting, true);
  const cancel = reduce(waiting, { type: "run.finished", run: "next", status: "cancelled" });
  assert.equal(cancel.run?.status, "cancelled");
  assert.ok(!cancel.run?.waiting);
  const running = reduce(waiting, { type: "run.started", run: "next" });
  assert.ok(!running.run?.waiting);
  assert.equal(running.run?.status, "running");
});

const ada = { person: "p1", name: "Ada", color: 2 };

test("a run knows its own length, and one a Stop block ended shows where its results end", async () => {
  const { initial, reduce } = await import("../src/engine.ts");
  const started = reduce(initial, { type: "run.started", run: "theirs", duration: 60, by: ada });
  assert.equal(started.run?.duration, 60);
  // a run-once has none, nor has a run of an engine that doesn't say
  assert.equal(reduce(started, { type: "run.started", run: "next" }).run?.duration, undefined);
  const now = 0;
  assert.equal(peekOf(run("done", 1), 20, null, undefined, now, 6).text, "6.0");
  assert.equal(peekOf(run("cancelled", 0.1), 20, null, undefined, now, 3.2).text, "3.2");
  assert.equal(peekOf(run("done", 1), 20, null, undefined, now).text, "20.0");
});

test("a watched run leads with its starter's disc; your own window's says nothing", () => {
  assert.equal(ownerOf(run("running", 0.4), "p2"), undefined);
  const theirs = { ...run("running", 0.4), by: ada };
  assert.deepEqual(ownerOf(theirs, "p2"), { name: "Ada", color: 2, label: "Ada's run" });
  assert.deepEqual(peekOf(theirs, 6, null, "p2").owner?.name, "Ada");
  assert.equal(ownerOf(theirs, "p1")?.label, "Your run in another window");
  // a station that isn't shared names nobody: the other window is yours
  assert.equal(ownerOf({ ...theirs, by: { person: "p1" } }, "p1")?.name, "You");
});

test("a run that waits says after whose it comes", () => {
  const waiting = { ...run("running", 0), waiting: true, after: ada };
  assert.equal(aheadOf(waiting, "p2")?.label, "Ada's run");
  assert.equal(aheadOf(waiting, "p1")?.label, "Your run");
  const peek = peekOf(waiting, 6, null, "p2");
  assert.equal(peek.text, "after");
  assert.equal(peek.owner?.name, "Ada");
});

test("a run whose starter is gone counts down, their disc as for a lost connection", () => {
  const lost = { ...run("running", 0.4), by: ada, stopsAt: 100_000 };
  assert.equal(stopsIn(lost, 76_500), 24);
  assert.equal(stopsIn(lost, 101_000), 0);
  const peek = peekOf(lost, 6, null, "p2", 76_500);
  assert.deepEqual([peek.text, peek.unit, peek.owner?.state], ["in 24", "s", "lost"]);
});

test("an edit counts for the next run; a place or a tunable value doesn't", () => {
  const graph = { nodes: [{ id: "g", type: "gain", params: { k: 2 }, pos: [0, 0] as [number, number] }], edges: [] };
  const kp = { name: "Kp", type: "number" as const, value: 4, tunable: true };
  const was = runTakes(graph, [kp]);
  assert.equal(runTakes({ ...graph, nodes: [{ ...graph.nodes[0], pos: [9, 9] }] }, [{ ...kp, value: 12 }]), was);
  assert.notEqual(runTakes({ ...graph, nodes: [{ ...graph.nodes[0], params: { k: 3 } }] }, [kp]), was);
  assert.notEqual(runTakes(graph, [{ ...kp, tunable: false }]), was);
});
