// What the window keeps of a station that waits for a person's first run (src/waits.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import {
  againForPort,
  askRun,
  changedFiles,
  forgetRun,
  keepAsked,
  keepWhy,
  takeRun,
  waitsShort,
  wasAsked,
  whyFor,
} from "../src/waits.ts";

const store = () => {
  const kept = new Map<string, string>();
  return {
    getItem: (k: string) => kept.get(k) ?? null,
    setItem: (k: string, v: string) => void kept.set(k, v),
    removeItem: (k: string) => void kept.delete(k),
  };
};
const flow = { path: "flows/tank.psf" },
  other = { path: "flows/other.psf" };

test("Run pressed on a waiting station runs that flow once, on the page it starts for", () => {
  const s = store();
  assert.equal(takeRun(s, flow), false); // opening a flow never runs it
  askRun(s, flow);
  assert.equal(takeRun(s, flow), true);
  assert.equal(takeRun(s, flow), false);
  askRun(s, flow);
  assert.equal(takeRun(s, other), false); // another flow, and the ask is gone
  assert.equal(takeRun(s, flow), false);
  askRun(s, flow);
  forgetRun(s); // the start failed
  assert.equal(takeRun(s, flow), false);
});

test("the changed files are said for the flow they were found for, a few by name", () => {
  const s = store();
  keepWhy(s, flow, { changed: ["CMakeLists.txt"] });
  assert.deepEqual(whyFor(s, flow), { changed: ["CMakeLists.txt"] });
  assert.deepEqual(whyFor(s, other), { changed: [] });
  assert.equal(waitsShort({ changed: [] }), "starts with your first run");
  assert.equal(waitsShort({ changed: ["a", "b"] }), "Station changed: a, b");
  assert.equal(changedFiles(["a", "b", "c", "d", "e"]), "a, b, c and 2 more");
});

test("a link that leads out of the station's folder is named", () => {
  const s = store();
  keepWhy(s, flow, { changed: [], out: "domain/model.hpp" });
  assert.deepEqual(whyFor(s, flow), { changed: [], out: "domain/model.hpp" });
  assert.equal(waitsShort(whyFor(s, flow)), "domain/model.hpp leads out of the station's folder");
});

test("a start whose port was taken goes again by itself, three times in a minute at most", () => {
  const s = store();
  assert.equal(againForPort(s, 1_000), true);
  assert.equal(againForPort(s, 2_000), true);
  assert.equal(againForPort(s, 3_000), true);
  assert.equal(againForPort(s, 4_000), false); // the wait screen says why, with its Retry
  assert.equal(againForPort(s, 61_500), true); // a minute after the first, one more
  assert.equal(againForPort(s, 61_600), false);
  assert.equal(againForPort(store(), 4_000), true); // another window counts its own
});

test("a start made again is a person's only when theirs was that station on that port", () => {
  const s = store();
  const start = { folder: "/work/lab", path: "." };
  assert.equal(wasAsked(s, 51301, start), false);
  keepAsked(s, 51301, start);
  assert.equal(wasAsked(s, 51301, { path: ".", folder: "/work/lab" }), true);
  assert.equal(wasAsked(s, 51302, start), false);
  assert.equal(wasAsked(s, 51301, { folder: "/work/other", path: "." }), false);
});
