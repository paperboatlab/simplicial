// End to end: the time the run controls show is the run's own, folded and open: another window's run, with a length this
// window's next run doesn't have, and a run that a Stop block ends early.
import assert from "node:assert/strict";
import { test } from "node:test";
import type { Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import { missing, waitFor } from "./harness.ts";
import { ordinary, pairFlow, run, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

const folded = (p: Page) => p.locator(".notch-peek .notch-text");
/** The open controls' time: "12.3" and "/ 60 s". */
const open = async (p: Page) => {
  if (!(await p.locator(".notch[data-open]").count())) await p.keyboard.press(shortcut("."));
  return p.locator(".run-time");
};
const seconds = async (at: ReturnType<Page["locator"]>) => Number.parseFloat((await at.textContent()) ?? "");

test("a run watched from another window shows its own length and time", { skip: missing }, async (t) => {
  const minute: StationFlow = {
    ...pairFlow,
    run: { duration: 60, speed: 1 },
    flow: {
      nodes: [
        { id: "sine", type: "sine", pos: [0, 0] },
        { id: "scope", type: "scope", pos: [260, 0], params: { inputs: 1 } },
      ],
      edges: [{ from: ["sine", "y"], to: ["scope", "a"] }],
    },
  };
  const { a, b, url, errors } = await windows(t, minute);
  for (const p of [a, b]) {
    await p.goto(url);
    await taken(p);
  }
  // the next run of the window that watches is a third as long
  await open(b);
  await b.getByRole("button", { name: /^More: the run's length/ }).click();
  const length = b.getByLabel(/^Run length/);
  await length.fill("20");
  await length.press("Enter");
  await b.locator(".run-time").filter({ hasText: "/ 20 s" }).waitFor();
  await b.keyboard.press("Escape");

  await a.keyboard.press(shortcut("r"));
  await (await open(b)).filter({ hasText: "/ 60 s" }).waitFor();
  await waitFor("a second of the run", async () => (await seconds(await open(a))) > 1);
  const [theirs, here] = await Promise.all([seconds(await open(a)), seconds(await open(b))]);
  assert.ok(Math.abs(theirs - here) < 1, `${theirs} s where it runs, ${here} s where it is watched`);
  assert.deepEqual(errors, []);
});

test("a run that a Stop block ends shows the time it took, folded and open", { skip: missing }, async (t) => {
  const { a } = await ordinary(t, {
    ...pairFlow,
    run: { duration: 20 },
    flow: {
      nodes: [
        ...pairFlow.flow.nodes,
        { id: "scope", type: "scope", pos: [360, 220], params: { inputs: 1 } },
        { id: "start", type: "start", pos: [0, 440] },
        { id: "wait", type: "wait", pos: [220, 440], params: { seconds: 6 } },
        { id: "stop", type: "stop", pos: [440, 440] },
      ],
      edges: [
        ...pairFlow.flow.edges,
        { from: ["y", "y"], to: ["scope", "a"] },
        { from: ["start", "next"], to: ["wait", "in"] },
        { from: ["wait", "next"], to: ["stop", "in"] },
      ],
    },
  });
  await run(a);
  await (await open(a)).filter({ hasText: "/ 6 s" }).waitFor();
  assert.match((await folded(a).textContent()) ?? "", /^6\.0/);
});
