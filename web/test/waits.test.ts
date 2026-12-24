// What the window keeps of a station that waits for a person's first run (src/waits.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import { askRun, changedFiles, forgetRun, keepWhy, takeRun, waitsShort, whyFor } from "../src/waits.ts";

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
