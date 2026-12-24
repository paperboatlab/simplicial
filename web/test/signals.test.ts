// A `signals` batch (every sample of 30 ms) makes one new state (engine.ts, #187): the same as its samples one by one.
import assert from "node:assert/strict";
import { test } from "node:test";
import { initial, reduce, type EngineState, type SignalMsg } from "../src/engine.ts";
import { ReplayStore } from "../src/replay.ts";
import { TraceStore } from "../src/traces.ts";

const running = (): EngineState =>
  reduce({ ...initial, traces: new TraceStore(), sceneHistory: new ReplayStore() }, { type: "run.started", run: "r1" });

test("a batch of samples is folded once: each monitor's last value and labels, and how far the run is", () => {
  let read = 0; // how often a sample was taken on its own, as a message of its own type
  const sample = (node: string, t: number, v: number | number[], labels?: string[]): SignalMsg =>
    ({
      get type() {
        read++;
        return "signal" as const;
      },
      node,
      t,
      v,
      ...(labels ? { components: labels.map((label) => ({ label })) } : {}),
    }) as SignalMsg;
  const list = [
    sample("scope", 0.01, 1),
    sample("vector", 0.01, [1, 2], ["x", "y"]),
    sample("scope", 0.02, 2),
    sample("vector", 0.02, [3, 4], ["x", "y"]),
    sample("display", 0.015, 7), // an earlier time doesn't take the run back
  ];
  const before = running();

  const after = reduce(before, { type: "signals", list });
  assert.equal(read, 0);
  assert.deepEqual(after.latest, { scope: 2, vector: [3, 4], display: 7 });
  assert.deepEqual(after.vectorComponents, { vector: [{ label: "x" }, { label: "y" }] });
  assert.equal(after.run?.simTime, 0.02);
  assert.equal(after.traceVersion, before.traceVersion + 1);
  // the state before is left as it was
  assert.deepEqual(before.latest, {});
  assert.deepEqual(before.vectorComponents, {});
  assert.equal(before.run?.simTime, 0);

  const one = list.reduce((s, m) => reduce(s, m), before);
  assert.deepEqual({ ...after, traceVersion: before.traceVersion }, one);
});
