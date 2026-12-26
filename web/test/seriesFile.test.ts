// The glyph a From series draws of its signal, from the samples the results service thins for it.
import assert from "node:assert/strict";
import { test } from "node:test";
import { inRoot, seriesIcon } from "../src/flow/seriesFile.ts";

const thin = (t: number[], v: number[]) => ({ t: Float64Array.from(t), v: Float64Array.from(v) });
const lines = (icon: ReturnType<typeof seriesIcon>) =>
  icon?.g.slice(1).map((g) => (g as unknown as { p: [number, number][] }).p);

test("a sample stands where its time is, however many the service gives of it", () => {
  assert.deepEqual(lines(seriesIcon([thin([0, 9, 9.5, 10], [0, 0, 1, 1])], false)), [
    [
      [10, 70],
      [80, 70],
      [85, 20],
      [90, 20],
    ],
  ]);
});

test("a held signal goes in steps, and one that has no numbers draws nothing", () => {
  assert.deepEqual(lines(seriesIcon([thin([0, 5, 10], [0, 2, 1])], true)), [
    [
      [10, 70],
      [50, 70],
      [50, 20],
      [90, 20],
      [90, 45],
    ],
  ]);
  assert.equal(seriesIcon([thin([0, 1], [Number.NaN, Number.NaN])], false), undefined);
  assert.equal(seriesIcon([thin([], [])], false), undefined);
});

test("a file's path is the flow's folder's, and none out of its hub", () => {
  assert.equal(inRoot("runs/a.psf", "../inputs/u.pbr"), "inputs/u.pbr");
  assert.equal(inRoot("a.psf", "../u.pbr"), null);
  assert.equal(inRoot("a.psf", "/tmp/u.pbr"), null);
});
