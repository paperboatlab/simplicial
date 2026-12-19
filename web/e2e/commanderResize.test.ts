// Commander keeps the Board below the editing pages; its kit Split gutter resizes that drawer without changing the
// Station/Flow layout, and the saved height remains available when the Board is hidden or no station is connected.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { startApp, tempDir, testEnv } from "./harness.ts";
import { SOLVER, skip } from "./solverStation.ts";

const KEY = "paperboat.height:simplicial.commander.board";
const METRICS = `(() => {
  const box = (el) => { const r = el.getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height }; };
  const handle = document.querySelector(".commander-board-split .split-handle");
  return {
    size: Number(handle?.getAttribute("aria-valuenow")),
    min: Number(handle?.getAttribute("aria-valuemin")),
    max: Number(handle?.getAttribute("aria-valuemax")),
    board: box(document.querySelector(".pg-board > .panel")),
    pages: box(document.querySelector(".commander-pages")),
    station: document.querySelector(".pg-station") ? box(document.querySelector(".pg-station")) : null,
    flow: box(document.querySelector(".pg-flow")),
    vars: box(document.querySelector('.main > .panel[aria-label="Variables"]')),
  };
})()`;

test("Commander resizes the Board with the shared gutter with and without a station", {
  skip,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("commander-resize");
  const folder = path.join(tmp, "work"),
    home = path.join(tmp, "home");
  fs.mkdirSync(home);
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "one.psf"),
    `${JSON.stringify({ paperboat: 1, station: { name: "solver-station" }, flow: { nodes: [], edges: [] } })}\n`,
  );
  fs.writeFileSync(path.join(home, "settings.json"), JSON.stringify({ version: 1, theme: "light", scale: 1 }));
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }), station: { bin: SOLVER } });
  const { page } = app;
  try {
    const { cmd, run, until, settled, key, mouse } = page;
    const drag = async (selector: string, dx: number, dy: number) => {
      const at = await page.still(selector);
      assert.ok(at, `the divider is visible: ${selector}`);
      await cmd("Input.dispatchMouseEvent", { type: "mouseMoved", x: at[0], y: at[1] });
      await cmd("Input.dispatchMouseEvent", {
        type: "mousePressed",
        x: at[0],
        y: at[1],
        button: "left",
        buttons: 1,
      });
      await cmd("Input.dispatchMouseEvent", {
        type: "mouseMoved",
        x: at[0] + dx,
        y: at[1] + dy,
        button: "left",
        buttons: 1,
      });
      await cmd("Input.dispatchMouseEvent", {
        type: "mouseReleased",
        x: at[0] + dx,
        y: at[1] + dy,
        button: "left",
      });
    };
    await cmd("Emulation.setDeviceMetricsOverride", {
      width: 1440,
      height: 900,
      deviceScaleFactor: 1,
      mobile: false,
    });
    await cmd("Page.navigate", { url: app.url("one.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("one.psf")`);
    await until("the Station page", `!!document.querySelector(".pg-station")`);
    await key("m", "KeyM", 77, 1);
    await until("Commander", `document.querySelector(".win").dataset.mode === "commander"`);
    await settled();
    await until(
      "the Board's available height",
      `Number(document.querySelector(".commander-board-split .split-handle")?.getAttribute("aria-valuemax")) > 330`,
    );

    const before = await run<{
      size: number;
      min: number;
      max: number;
      board: { h: number };
      pages: { h: number };
      station: { w: number } | null;
      flow: { w: number };
      vars: { w: number };
    }>(METRICS);
    assert.equal(before.size, 330, "the Board starts at its default height");
    assert.ok(before.station && before.station.w > 0, "the Station page is shown beside Flow");
    assert.ok(before.max > before.size, "the mounted Station page lets the Board grow beyond its default height");
    const variableHandle = `document.querySelector('.panel-handle[aria-label="Variables width"]')`;
    assert.ok(await run<boolean>(`!!${variableHandle}`), "the Variables panel has its kit width handle");
    await drag(variableHandle, 48, 0);
    await settled();
    assert.equal(
      await run<number>(
        `Number(document.querySelector('.panel[aria-label="Variables"]').getBoundingClientRect().width)`,
      ),
      before.vars.w - 48,
      "the Variables width still follows its kit handle",
    );
    await mouse(variableHandle, 2);
    await settled();
    const beforeBoard = await run<typeof before>(METRICS);
    assert.equal(beforeBoard.vars.w, before.vars.w, "double-click restores the Variables width");

    const handle = `document.querySelector(".commander-board-split .split-handle")`;
    const growBy = Math.min(96, beforeBoard.max - beforeBoard.size);
    assert.ok(growBy > 0, "the Board has room to grow");
    await drag(handle, 0, -growBy);
    await settled();

    const resized = await run<typeof beforeBoard>(METRICS);
    assert.equal(
      resized.size,
      beforeBoard.size + growBy,
      "dragging the gutter grows the Board by the pointer distance",
    );
    assert.equal(resized.board.h, resized.size, "the Board panel follows the divider");
    assert.ok(resized.pages.h < beforeBoard.pages.h, "the editing pages give room to the Board");
    assert.equal(resized.station?.w, beforeBoard.station?.w, "the Station and Flow split keeps its layout");
    assert.equal(resized.flow.w, beforeBoard.flow.w, "the Station and Flow split keeps its layout");
    assert.equal(JSON.parse(await run<string>(`localStorage.getItem(${JSON.stringify(KEY)})`)), resized.size);

    await run(`${handle}.focus()`);
    await key("Home", "Home", 36);
    await settled();
    const minimum = await run<typeof resized>(METRICS);
    assert.equal(minimum.size, minimum.min, "Home reaches the minimum height");
    assert.equal(minimum.board.h, minimum.size, "the Board follows its minimum");
    await key("End", "End", 35);
    await settled();
    const maximum = await run<typeof resized>(METRICS);
    assert.equal(maximum.size, maximum.max, "End reaches the available maximum height");
    assert.equal(maximum.board.h, maximum.size, "the Board follows its maximum");

    await mouse(`document.querySelector('.pg-board .hide-key')`);
    await settled();
    assert.ok(await run<boolean>(`document.querySelector(".win").classList.contains("hide-bd")`));
    assert.equal(await run<number>(`document.querySelector(".pg-board > .panel").getBoundingClientRect().height`), 36);
    await mouse(`document.querySelector('.pg-board .hide-key')`);
    await settled();
    assert.equal((await run<typeof before>(METRICS)).board.h, maximum.board.h, "showing the Board restores its size");

    // The no-station address shares the saved layout and still gives the Board its divider.
    await cmd("Page.navigate", { url: `${app.base}/?open=:one.psf&nostation=1` });
    await until(
      "the flow without a station",
      `document.querySelector(".pg-flow .sum")?.textContent.startsWith("one.psf")`,
    );
    await until("Commander without a station", `document.querySelector(".win").dataset.mode === "commander"`);
    await settled();
    const guest = await run<typeof before>(METRICS);
    assert.equal(guest.size, maximum.size, "the no-station window keeps the chosen Board height");
    assert.ok(guest.flow.w > 0 && guest.board.h === guest.size, "Flow and the Board still fill the Commander split");
    assert.ok(await run<boolean>(`new URL(location.href).searchParams.has("nostation")`));
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
