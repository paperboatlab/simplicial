// End to end: a To series block's tile on the Board says its name, its last value with its unit and how many samples are
// kept, and its file is written when the run ends. SIMPLICIAL_E2E_SHOTS=<dir> saves its pictures, light and dark.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, shot, startApp, tempDir, testEnv, waitFor } from "./harness.ts";

const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      { id: "ramp", type: "ramp", pos: [0, 0] },
      {
        id: "speed",
        type: "to_series",
        pos: [240, 0],
        params: { name: "w_meas", unit: "rad/s", file: "runs/w_meas.pbr" },
      },
    ],
    edges: [{ from: ["ramp", "y"], to: ["speed", "u"] }],
  },
  run: { duration: 1 },
};
const CARD = `document.querySelector(".pg-board .board-grid > .board-cell")`;

for (const theme of ["light", "dark"]) {
  test(`To series' tile and its file, ${theme}`, { skip: missing, timeout: 120_000 }, async () => {
    const tmp = tempDir(`to-series-${theme}`);
    const folder = path.join(tmp, "flows"),
      home = path.join(tmp, "home");
    fs.mkdirSync(folder);
    fs.mkdirSync(home);
    fs.writeFileSync(path.join(folder, "series.psf"), JSON.stringify(FLOW));
    const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }) });
    const { page } = app;
    try {
      await page.cmd("Page.navigate", { url: app.url("series.psf") });
      await page.until(
        "the flow",
        `document.querySelector(".pg-flow .sum")?.textContent.startsWith("series.psf")`,
        40000,
      );
      // the page's own switch, as board.test does: the settings file is read through the CLI, which tests leave out
      await page.run(`document.documentElement.dataset.theme = ${JSON.stringify(theme)}`);
      await page.key("3", "Digit3", 51, 1); // Alt 3: the Board
      await page.until("the Board in view", `!document.querySelector(".pg-board").inert`);
      await page.key("r", "KeyR", 82, 2); // Ctrl R: run
      await page.until("the samples kept", `/101 samples/.test(${CARD}?.textContent ?? "")`, 30000);
      const file = path.join(folder, "runs", "w_meas.pbr");
      await waitFor("the file", () => fs.statSync(file).size > 0, 30000);
      await page.settled();
      const text = await page.run<string>(`${CARD}.textContent`);
      assert.match(text, /w_meas/);
      assert.match(text, /rad\/s/);
      const whole = `[...${CARD}.querySelectorAll("figcaption > *")].every((e) => e.scrollWidth <= e.clientWidth)`;
      assert.ok(await page.run<boolean>(whole), "the compact tile's caption is not cut");
      await page.run(`document.querySelectorAll(".toast").forEach((t) => t.remove())`);
      await page.settled();
      await shot(page, `to-series-${theme}`);
      assert.deepEqual(page.errors, []);
    } finally {
      await app.stop();
    }
  });
}
