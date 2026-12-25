// End to end: what the canvas once lost without a word. The wires of a block whose text decides its ports, while that
// text is typed, and a block dropped near the canvas's edge.
import assert from "node:assert/strict";
import { test } from "node:test";
import type { StationFlow } from "../src/protocol.ts";
import { missing, waitFor } from "./harness.ts";
import { node, ordinary, pairFlow, wires } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

const summed: StationFlow = {
  ...pairFlow,
  flow: {
    nodes: [
      { id: "x", type: "constant", params: { value: 12 }, pos: [0, 0] },
      { id: "y", type: "constant", params: { value: 34 }, pos: [0, 160] },
      { id: "s", type: "sum", params: { signs: "++" }, pos: [220, 60] },
      { id: "u", type: "display", pos: [420, 60] },
    ],
    edges: [
      { from: ["x", "y"], to: ["s", "a"] },
      { from: ["y", "y"], to: ["s", "b"] },
      { from: ["s", "y"], to: ["u", "in"] },
    ],
  },
};

test("a wired Sum keeps its wires while its signs are typed", { skip: missing }, async (t) => {
  const { a, at, disk } = await ordinary(t, summed);
  const signs = node(a, "s").locator('[aria-label="signs"]');
  const type = async (text: string) => {
    await node(a, "s").locator(".plate").first().dblclick();
    await signs.selectText();
    await signs.pressSequentially(text, { delay: 80 });
  };
  assert.equal(await wires(a).count(), 3);
  await type("+-");
  await signs.press("Enter");
  assert.equal(await wires(a).count(), 3);
  await a.keyboard.press("Escape");

  // a press outside takes it too
  await type("--");
  await a.locator(".pg-flow .react-flow__pane").click({ position: { x: 20, y: 200 } });
  assert.equal(await wires(a).count(), 3);
  await a.keyboard.press(shortcut("s"));
  await waitFor("the file", () => at("s").params?.signs === "--");
  assert.deepEqual(disk().flow.edges, summed.flow.edges);
});

test("a block dropped near the edge of the Flow lands there", { skip: missing }, async (t) => {
  const { a } = await ordinary(t, pairFlow);
  const panel = a.locator(".pg-flow .panel-body").first();
  const box = (await panel.boundingBox())!;
  for (const [i, [right, up]] of [
    [60, 300],
    [60, 10],
  ].entries()) {
    await a.locator(".pg-flow").getByRole("button", { name: "Add block" }).click();
    await a.locator(".block-library input").first().fill("Discrete integrator");
    await a.locator(".tk-block[aria-selected=true]").getByText("Discrete integrator").hover();
    const to = { x: box.x + box.width - right, y: box.y + box.height - up };
    await a.mouse.down();
    await a.mouse.move(to.x - 300, to.y - 40, { steps: 5 });
    await a.mouse.move(to.x, to.y, { steps: 5 });
    const says = a.locator(".drop-label");
    assert.equal(await says.textContent(), "Place Discrete integrator here");
    // all of it is in sight, and the panel stays as it is under the pointer
    const words = (await says.boundingBox())!;
    assert.ok(words.x + words.width <= box.x + box.width && words.y + words.height <= box.y + box.height);
    assert.deepEqual(
      await panel.evaluate((el) => [el.scrollWidth - el.clientWidth, el.scrollHeight - el.clientHeight]),
      [0, 0],
    );
    await a.mouse.up();
    const block = node(a, `discrete_integrator-${i + 1}`);
    await block.waitFor();
    const at = (await block.locator(".plate").boundingBox())!;
    assert.ok(Math.abs(at.x + at.width / 2 - to.x) < 40, `dropped at ${to.x}, it is at ${at.x}`);
  }
});
