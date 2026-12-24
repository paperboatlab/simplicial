// End to end: the 3D view's `grid` setting on the Board. Two views of one Station, side by side, one with it off.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { BUILD, missing, shot, startApp, tempDir } from "./harness.ts";

const SOLVER = path.join(BUILD, "tests/paperboat_solver_station");
const FLOW = {
  paperboat: 1,
  station: { name: "solver-station" },
  flow: {
    nodes: [
      { id: "with", type: "view3d", pos: [0, 0], params: { grid: true } },
      { id: "without", type: "view3d", pos: [200, 0], params: { grid: false } },
    ],
    edges: [],
  },
};
const skip = missing || (!fs.existsSync(SOLVER) && "no solver station (PAPERBOAT_BUILD_TESTS)");

test("the 3D view's grid setting shows and hides its floor grid", { skip, timeout: 120_000 }, async () => {
  const tmp = tempDir("view3d");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(path.join(folder, "views.psf"), JSON.stringify(FLOW));
  const app = await startApp(tmp, { folder, station: { bin: SOLVER } });
  const { page } = app;
  try {
    await page.cmd("Page.navigate", { url: app.url("views.psf") });
    await page.until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("views.psf")`, 40000);
    await page.key("3", "Digit3", 51, 1); // Alt 3: the Board
    await page.until("both views", `document.querySelectorAll(".pg-board .view3d canvas").length === 2`, 30000);
    await page.settled();
    await shot(page, "view3d-grid");
    // how many pixels of each picture are not its background (the corner's colour)
    const drawn = await page.run<number[]>(`[...document.querySelectorAll(".pg-board .view3d canvas")].map((c) => {
      const flat = document.createElement("canvas");
      [flat.width, flat.height] = [c.width, c.height];
      const g = flat.getContext("2d");
      g.drawImage(c, 0, 0);
      const { data } = g.getImageData(0, 0, c.width, c.height);
      let n = 0;
      for (let i = 0; i < data.length; i += 4)
        if (Math.abs(data[i] - data[0]) + Math.abs(data[i + 1] - data[1]) + Math.abs(data[i + 2] - data[2]) > 12) n++;
      return n;
    })`);
    assert.ok(drawn[1] > 0, "the view without the grid shows the Station");
    assert.ok(drawn[0] > drawn[1] * 1.3, `the grid is drawn in one view only: ${drawn}`);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
