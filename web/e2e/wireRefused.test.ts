// End to end: a wire let go on a port that doesn't take it says why, in a toast that stays, and makes nothing.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, startApp, tempDir, testEnv } from "./harness.ts";

const n = (id: string, type: string, x: number, y: number, params: object = {}) => ({ id, type, params, pos: [x, y] });
const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      n("a", "constant", 0, 160, { value: 5 }),
      n("larger", "compare", 0, 0, { op: ">=", form: "step" }),
      n("d", "display", 400, 40),
    ],
    edges: [{ from: ["a", "y"], to: ["d", "in"] }],
  },
};

test("a wire let go on a port that doesn't take it says why and makes nothing", {
  skip: missing,
  timeout: 90_000,
}, async () => {
  const tmp = tempDir("refused");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(path.join(folder, "refused.psf"), JSON.stringify(FLOW));
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { cmd, run, until, key, still, settled, errors } = app.page;
  const port = (node: string, id: string) =>
    `document.querySelector('.react-flow__node[data-id="${node}"] .react-flow__handle[data-handleid="${id}"]')`;
  const wires = `document.querySelectorAll(".react-flow__edge").length`;
  try {
    await cmd("Page.navigate", { url: app.url("refused.psf") });
    await until("the flow", `document.querySelectorAll(".react-flow__node").length === 3 && ${wires} === 1`, 40_000);
    await key("2", "Digit2", 50, 1); // Alt 2: the Flow
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    await settled();

    // a step out of the comparison onto the display's input, which takes a value
    const from = await still(port("larger", "yes"));
    const to = await still(port("d", "in"));
    assert.ok(from && to, "the two ports");
    const at = (type: string, [x, y]: number[], buttons: number) =>
      cmd("Input.dispatchMouseEvent", { type, x, y, button: "left", buttons, clickCount: 1 });
    await at("mouseMoved", from, 0);
    await at("mousePressed", from, 1);
    for (const part of [0.3, 0.7, 1])
      await at(
        "mouseMoved",
        from.map((v, i) => v + (to[i] - v) * part),
        1,
      );
    await at("mouseReleased", to, 0);

    const toast = `[...document.querySelectorAll(".toast")].find((t) => t.textContent.includes("Couldn't wire those ports"))`;
    await until("why", toast);
    assert.match(String(await run(`${toast}.textContent`)), /joins a step port to .+ port/);
    await settled();
    assert.equal(await run(wires), 1);
    assert.deepEqual(errors, []);
  } finally {
    await app.stop();
  }
});

test("a drag of a wire's end is given up anywhere but over the empty canvas: the wire stays", {
  skip: missing,
  timeout: 90_000,
}, async () => {
  const tmp = tempDir("given-up");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(path.join(folder, "refused.psf"), JSON.stringify(FLOW));
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { cmd, run, until, key, still, settled, errors } = app.page;
  const wires = `document.querySelectorAll(".react-flow__edge").length`;
  const at = (type: string, [x, y]: number[], buttons: number) =>
    cmd("Input.dispatchMouseEvent", { type, x, y, button: "left", buttons, clickCount: 1 });
  /** The wire's start, at the constant's output, dragged to `to`. */
  const drag = async (to: number[], escape = false) => {
    const from = await still(`document.querySelector(".react-flow__edgeupdater-source")`);
    assert.ok(from, "the wire's start");
    await at("mouseMoved", from, 0);
    await at("mousePressed", from, 1);
    for (const part of [0.3, 0.7, 1])
      await at(
        "mouseMoved",
        from.map((v, i) => v + (to[i] - v) * part),
        1,
      );
    if (escape) await key("Escape", "Escape", 27);
    await at("mouseReleased", to, 0);
    await settled();
  };
  try {
    await cmd("Page.navigate", { url: app.url("refused.psf") });
    await until("the flow", `document.querySelectorAll(".react-flow__node").length === 3 && ${wires} === 1`, 40_000);
    await key("2", "Digit2", 50, 1); // Alt 2: the Flow
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    await settled();
    const step = await still(
      `document.querySelector('.react-flow__node[data-id="larger"] .react-flow__handle[data-handleid="yes"]')`,
    );
    assert.ok(step, "the step port");
    const empty = [step[0] + 40, step[1] + 260];

    await drag(step);
    assert.equal(await run(wires), 1, "a port that refuses it");
    await drag(empty, true);
    assert.equal(await run(wires), 1, "Escape");
    await drag(empty);
    await until("the wire gone", `${wires} === 0`);
    assert.deepEqual(errors, []);
  } finally {
    await app.stop();
  }
});
