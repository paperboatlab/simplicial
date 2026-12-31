// End to end: Arrange, the view and the file. A drawing that was all in view and no longer is after a press is fitted
// again, else the view stays. Only the drawing changes: the saved flow runs as before.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import { missing, removeTemp, STATION, testEnv, waitFor } from "./harness.ts";
import { node, ordinary, pairFlow } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

/** A chain of blocks standing on one another: arranged, it is many times as wide. */
const gains = Array.from({ length: 12 }, (_, i) => `g${i}`);
const stacked: StationFlow = {
  ...pairFlow,
  flow: {
    nodes: [
      { id: "x", type: "constant", params: { value: 1 }, pos: [0, 0] },
      ...gains.map((id, i) => ({ id, type: "gain", params: { k: 1 }, pos: [8 * i + 8, 0] as [number, number] })),
    ],
    edges: ["x", ...gains.slice(0, -1)].map((from, i) => ({ from: [from, "y"], to: [gains[i]!, "u"] })),
  },
};

const view = (p: Page) =>
  p.locator(".pg-flow .react-flow__viewport").evaluate((v) => (v as HTMLElement).style.transform);
const place = (p: Page) => node(p, "g11").evaluate((n) => (n as HTMLElement).style.transform);
const whole = (p: Page) =>
  p.locator(".pg-flow .react-flow").evaluate((canvas) => {
    const of = canvas.getBoundingClientRect();
    return [...canvas.querySelectorAll(".react-flow__node")].every((n) => {
      const r = n.getBoundingClientRect();
      return r.left >= of.left - 1 && r.right <= of.right + 1 && r.top >= of.top - 1 && r.bottom <= of.bottom + 1;
    });
  });

/** Waits until `at` moved from `was`, then for a fit, which takes 200 ms, to be over. */
async function moved(p: Page, was: string) {
  await waitFor("the blocks move", async () => (await place(p)) !== was);
  await p.waitForTimeout(600);
}
async function press(p: Page) {
  const was = await place(p);
  // the Flow panel's: the Board has a key of the same name
  await p.getByRole("region", { name: "Flow" }).getByRole("button", { name: "Arrange", exact: true }).click();
  await moved(p, was);
}
async function undo(p: Page) {
  const was = await place(p);
  await p.keyboard.press(shortcut("z"));
  await moved(p, was);
}

test("Arrange fits the drawing again only where it was all in view and isn't any more", {
  skip: missing,
}, async (t) => {
  const { a } = await ordinary(t, stacked);
  await a.waitForTimeout(600); // the opening fit
  assert.ok(await whole(a), "it opens with everything in view");
  const opened = await view(a);
  await press(a);
  assert.ok(await whole(a), "pushed out of view, the drawing is fitted again");
  const fitted = await view(a);
  assert.notEqual(fitted, opened);

  await undo(a);
  assert.equal(await view(a), fitted, "undo takes back the drawing, not the view");
  await press(a);
  assert.equal(await view(a), fitted, "it all stays in view: the view stays");

  await undo(a);
  // dragged along, until the first block is half out of the canvas
  const box = (await a.locator(".pg-flow .react-flow").boundingBox())!;
  const first = (await node(a, "x").boundingBox())!;
  const [fromX, fromY] = [box.x + box.width * 0.8, box.y + 80];
  await a.mouse.move(fromX, fromY);
  await a.mouse.down();
  await a.mouse.move(fromX - (first.x + first.width / 2 - box.x), fromY, { steps: 8 });
  await a.mouse.up();
  await a.waitForTimeout(600);
  assert.ok(!(await whole(a)), "dragged: not all of it is in view");
  const near = await view(a);
  await press(a);
  assert.equal(await view(a), near, "a view of a part of the drawing is the user's: it stays");
});

/** The chain with something to read at its end. */
const read: StationFlow = {
  ...stacked,
  flow: {
    nodes: [
      ...stacked.flow.nodes,
      { id: "i", type: "integrator", pos: [104, 0] },
      { id: "out", type: "graph", pos: [112, 0] },
    ],
    edges: [...stacked.flow.edges, { from: ["g11", "y"], to: ["i", "u"] }, { from: ["i", "y"], to: ["out", "in"] }],
  },
};

/** The flow without how it is drawn: where each block stands, and the side each of its ports is on. */
const undrawn = (d: StationFlow) => ({
  ...d,
  flow: { ...d.flow, nodes: d.flow.nodes.map(({ pos, ports, mirror, ...n }) => n) },
});

test("Arrange changes the drawing alone: the saved flow runs as before", { skip: missing }, async (t) => {
  const { a, disk, file } = await ordinary(t, read);
  const tmp = fs.mkdtempSync(path.join(os.tmpdir(), "arrange-run-"));
  t.after(() => removeTemp(tmp));
  /** A headless run of the file as it is: every sample and message, but how far it is. */
  const ran = () => {
    const copy = path.join(tmp, "flow.psf");
    fs.copyFileSync(file, copy);
    const r = spawnSync(STATION, ["--run", "--psf", copy, "--duration", "1"], {
      env: testEnv(tmp),
      encoding: "utf8",
      timeout: 60_000,
    });
    assert.equal(r.status, 0, r.stderr);
    return r.stdout.split("\n").filter((line) => line && !line.includes('"run.progress"'));
  };
  const before = disk();
  const said = ran();
  assert.ok(said.some((line) => line.includes('"type":"signal"')));
  await press(a);
  await a.keyboard.press(shortcut("s"));
  await waitFor("the file is written", () => JSON.stringify(disk()) !== JSON.stringify(before));
  assert.deepEqual(undrawn(disk()), undrawn(before));
  assert.deepEqual(ran(), said);
});
