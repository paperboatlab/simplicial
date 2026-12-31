// End to end: a block dragged is drawn again by itself; the other blocks, their wires and their squares of the overview
// stay as they were drawn.
import assert from "node:assert/strict";
import { test } from "node:test";
import type { StationFlow } from "../src/protocol.ts";
import { missing } from "./harness.ts";
import { node, pairFlow, taken, windows } from "./liveFixture.ts";

const flow: StationFlow = {
  ...pairFlow,
  flow: {
    nodes: [
      { id: "x", type: "constant", params: { value: 12 }, pos: [0, 0] },
      { id: "y", type: "constant", params: { value: 34 }, pos: [0, 160] },
      { id: "s", type: "sum", params: { signs: "++" }, pos: [220, 60] },
      { id: "m", type: "constant", params: { value: 1 }, pos: [220, 240] }, // wired to nothing: it is the one dragged
    ],
    edges: [
      { from: ["x", "y"], to: ["s", "a"] },
      { from: ["y", "y"], to: ["s", "b"] },
    ],
  },
};

// React tells its devtools of every commit. Counted from there, by the ids of the blocks and wires, which a built page
// keeps: an element of a block or a wire whose props are new, and a square of the overview that was drawn again.
const DRAWINGS = `
  window.drawn = [];
  const walk = (f) => {
    for (; f; f = f.sibling) {
      const was = f.alternate, p = f.memoizedProps;
      if (was && p !== was.memoizedProps) {
        const c = typeof p?.className === "string" ? p.className : "";
        if (/(^| )react-flow__(node|edge)( |$)/.test(c)) window.drawn.push(p["data-id"]);
      }
      if (was && p?.nodeColorFunc && f.flags & 1) window.drawn.push("overview " + p.id);
      if (!was || f.child !== was.child) walk(f.child);
    }
  };
  window.__REACT_DEVTOOLS_GLOBAL_HOOK__ = {
    supportsFiber: true, renderers: new Map(), inject: () => 1, checkDCE() {}, onScheduleFiberRoot() {},
    onCommitFiberUnmount() {}, onPostCommitFiberRoot() {}, onCommitFiberRoot: (_, root) => walk(root.current),
  };
`;

test("a dragged block leaves the other blocks, their wires and the overview's other squares as they were drawn", {
  skip: missing,
}, async (t) => {
  const { a, url, errors } = await windows(t, flow);
  await a.addInitScript(DRAWINGS);
  await a.goto(url);
  await node(a, "x").waitFor();
  await taken(a);
  await a.locator(".react-flow__minimap-node").first().waitFor({ state: "attached" });
  await a.waitForTimeout(1000); // the blocks measured, the wires routed, the view fitted
  const box = (await node(a, "m").locator(".plate").first().boundingBox())!;
  const [x, y] = [box.x + box.width / 2, box.y + box.height / 2];
  await a.mouse.move(x, y);
  await a.mouse.down();
  await a.mouse.move(x, y + 30, { steps: 2 }); // the drag begins, and the block is picked
  await a.waitForTimeout(500);
  await a.evaluate(() => {
    (window as unknown as { drawn: string[] }).drawn.length = 0;
  });
  await a.mouse.move(x, y + 90, { steps: 8 });
  await a.waitForTimeout(500);
  const drawn = await a.evaluate(() => [...new Set((window as unknown as { drawn: string[] }).drawn)].sort());
  await a.mouse.up();
  assert.deepEqual(drawn, ["m", "overview m"]);
  assert.deepEqual(errors, []);
});
