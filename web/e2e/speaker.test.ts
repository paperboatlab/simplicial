// End to end: the Speaker plays every clock step's vector, in order and once, to the last of the run. The page's own
// Web Audio is used; what it is given to play is written down.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, startApp, tempDir } from "./harness.ts";

const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      { id: "ramp", type: "ramp", pos: [0, 0], params: { slope: 0.4 } },
      { id: "mux", type: "mux", pos: [200, 0], params: { names: "p q" } },
      { id: "speaker", type: "speaker", pos: [400, 0], params: { volume: 1 } },
    ],
    edges: [
      { from: ["ramp", "y"], to: ["mux", "p"] },
      { from: ["ramp", "y"], to: ["mux", "q"] },
      { from: ["mux", "y"], to: ["speaker", "in"] },
    ],
  },
  run: { duration: 2, dt: 0.01 },
};
const HEAR = `window.heard = [];
const start = AudioBufferSourceNode.prototype.start;
AudioBufferSourceNode.prototype.start = function (...args) {
  window.heard.push(...this.buffer.getChannelData(0));
  return start.apply(this, args);
};`;

test("the Speaker plays every step of a run, without gaps", { skip: missing, timeout: 120_000 }, async () => {
  const tmp = tempDir("speaker");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(path.join(folder, "sound.psf"), JSON.stringify(FLOW));
  const app = await startApp(tmp, { folder });
  const { page } = app;
  try {
    await page.cmd("Page.addScriptToEvaluateOnNewDocument", { source: HEAR });
    await page.cmd("Page.navigate", { url: app.url("sound.psf") });
    await page.until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("sound.psf")`, 40000);
    await page.key("3", "Digit3", 51, 1); // Alt 3: the Board
    await page.until("the Board in view", `!document.querySelector(".pg-board").inert`);
    const key = `document.querySelector(".pg-board .speaker-face button")`;
    await page.until("the Speaker", `!!${key}`);
    await page.mouse(key);
    await page.until("the sound on", `${key}.getAttribute("aria-pressed") === "true"`);
    for (const run of ["the first run", "the next run"]) {
      await page.run("window.heard = []");
      await page.key("r", "KeyR", 82, 2); // Ctrl R
      await page.until(`${run}'s last step`, "window.heard.at(-1) > 0.7999", 30000);
      await page.settled();
      const heard = await page.run<number[]>("window.heard");
      const wanted = Array.from({ length: 201 }, (_, k) => 0.4 * k * 0.01).flatMap((v) => [v, v]);
      assert.equal(heard.length, wanted.length, `${run}: 201 steps of two samples`);
      const off = heard.findIndex((v, i) => Math.abs(v - wanted[i]) > 1e-6);
      assert.equal(off, -1, `${run}: sample ${off} is ${heard[off]}, not ${wanted[off]}`);
    }
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
