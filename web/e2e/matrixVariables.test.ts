// End to end: a flow saved when a matrix setting was a text setting binds a text variable. It opens with that variable
// as a matrix, says once that it is an older file, runs to the same numbers, and the next save writes the variable so.
// A text another block reads stays a text. SIMPLICIAL_E2E_SHOTS=<dir> saves pictures.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, startApp, tempDir, testEnv, waitFor } from "./harness.ts";

const n = (id: string, type: string, x: number, y: number, params: object = {}) => ({ id, type, params, pos: [x, y] });
const OLD = {
  paperboat: 1,
  station: { name: "scratchpad" },
  variables: [
    { name: "K", type: "text", value: "1 2; 3 4" },
    { name: "who", type: "text", value: "ready" },
  ],
  flow: {
    nodes: [
      n("m", "constant", 0, 0, { form: "matrix", value: { var: "K" } }),
      n("det", "determinant", 220, 0),
      n("d", "display", 440, 0),
      n("t", "constant", 0, 160, { form: "text", value: { var: "who" } }),
      n("d2", "display", 440, 160),
    ],
    edges: [
      { from: ["m", "y"], to: ["det", "a"] },
      { from: ["det", "det"], to: ["d", "in"] },
      { from: ["t", "y"], to: ["d2", "in"] },
    ],
  },
  run: { duration: 0.1 },
};
const says = `document.querySelector(".pg-flow .sum")?.textContent ?? ""`;
const dirty = `!!document.querySelector(".pg-flow .dirty")`;
const shown = (id: string) => `document.querySelector('[data-card="${id}"] output')?.textContent.trim()`; // on the Board

test("a flow with a text variable in a matrix setting opens, runs and is saved with a matrix variable", {
  skip: missing,
  timeout: 120_000,
}, async () => {
  const tmp = tempDir("matrix");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  const file = path.join(folder, "old.psf");
  fs.writeFileSync(file, JSON.stringify(OLD));
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  try {
    const { cmd, run, until, key, click, mouse, settled, errors } = app.page;
    await cmd("Page.navigate", { url: app.url("old.psf") });
    await until("the flow", `(${says}).startsWith("old.psf")`, 40_000);
    await until(
      "what it says",
      `[...document.querySelectorAll(".toast")].some((t) => t.textContent.includes("an older flow file"))`,
    );
    await key("2", "Digit2", 50, 1); // Alt 2: the Flow
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    await settled();
    assert.equal(await run(dirty), false, "opening an old flow is no edit");

    await key(".", "Period", 190, 2);
    await click(".notch-full .key", "Run");
    await until("the run done", `document.querySelector('.run-state[data-status="done"]')`, 30_000);
    await until("the Displays", `${shown("d2")} === "ready"`);
    assert.equal((await run<string>(shown("d"))).replace("−", "-"), "-2");
    await key(".", "Period", 190, 2);
    await app.shot("matrix-old");

    await mouse(`document.querySelector('.react-flow__node[data-id="det"] .plate')`);
    await key("ArrowRight", "ArrowRight", 39);
    await until("an edit", dirty);
    await key("s", "KeyS", 83, 2);
    await until("saved", `!(${dirty})`);
    await waitFor("the file", () => fs.readFileSync(file, "utf8").includes('"matrix"'));
    assert.deepEqual(JSON.parse(fs.readFileSync(file, "utf8")).variables, [
      { name: "K", type: "matrix", value: "1 2; 3 4" },
      { name: "who", type: "text", value: "ready" },
    ]);
    assert.deepEqual(errors, []);
  } finally {
    await app.stop();
  }
});
