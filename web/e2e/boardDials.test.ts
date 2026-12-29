// End to end: the Board's Slider and Knob send their number to the run that goes, and its Gauge and Level read numbers:
// where they stand before a run, under the keys, a drag and a double-click, and after the run. The real engine, station
// and page. SIMPLICIAL_E2E_SHOTS=<dir> saves the Board during the run, in light and dark.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, shot, sleep, startApp, tempDir, testEnv } from "./harness.ts";

const CTRL = 2;
const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration: 120, speed: 1 },
  // the Slider's and the Gauge's end is a variable that is a formula: the faces take what the engine made of it
  variables: [
    { name: "rated", type: "number", value: 1500 },
    { name: "top", type: "number", expr: "2 * rated" },
  ],
  flow: {
    nodes: [
      { id: "speed", type: "slider", params: { from: 0, to: { var: "top" }, step: "50", initial: 1200, unit: "rpm" } },
      { id: "heading", type: "knob", params: { from: -180, to: 180, initial: 30, unit: "°" } },
      { id: "measured", type: "gauge", params: { from: 0, to: { var: "top" }, red_from: "2500" } },
      { id: "tilt", type: "level", params: { from: -100, to: 100 } },
      { id: "speed_is", type: "display" },
      { id: "heading_is", type: "display" },
    ].map((n, i) => ({ ...n, pos: [(i % 2) * 300, Math.floor(i / 2) * 200] })),
    edges: [
      { from: ["speed", "y"], to: ["measured", "in"] },
      { from: ["speed", "y"], to: ["speed_is", "in"] },
      { from: ["heading", "y"], to: ["tilt", "in"] },
      { from: ["heading", "y"], to: ["heading_is", "in"] },
    ],
  },
};

test("a Slider and a Knob set numbers during a run, and a Gauge and a Level show them", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("board-dials");
  const folder = path.join(tmp, "Furuta Lab"),
    home = path.join(tmp, "home");
  fs.mkdirSync(folder);
  fs.mkdirSync(home);
  fs.writeFileSync(path.join(folder, "drive.psf"), JSON.stringify(FLOW));
  fs.writeFileSync(path.join(home, "settings.json"), JSON.stringify({ version: 1, theme: "light", scale: 1 }));
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }) });
  const { page } = app;
  try {
    const { cmd, run, until, settled, key, mouse, still } = page;
    const card = (id: string) => `document.querySelector('.pg-board [data-card="${id}"]')`;
    const control = (id: string) => `${card(id)}.querySelector(".dial-control")`;
    const reads = (id: string) => `${card(id)}.querySelector("output")?.textContent.trim()`;
    const shows = (id: string, text: string, when: string) =>
      until(`${id} shows ${text} ${when}`, `${reads(id)} === ${JSON.stringify(text)}`);
    const needle = `${card("measured")}.querySelector('[role="meter"]')?.getAttribute("aria-valuenow")`;
    const inert = (id: string) => run<boolean>(`${control(id)}.inert`);

    await cmd("Page.navigate", { url: app.url("drive.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("drive.psf")`, 40000);
    await key("3", "Digit3", 51, 1); // Alt 3: the Board
    await until("the Board", `document.querySelector('.pg-board [data-card="tilt"]')`);
    await settled();

    // before a run: where each starts, not to be worked; nothing to read yet
    await shows("speed", "1200 rpm", "before the run");
    await shows("heading", "30 °", "before the run");
    assert.equal(await inert("speed"), true, "the Slider before a run");
    assert.equal(await inert("heading"), true, "the Knob before a run");

    await key("r", "KeyR", 82, CTRL);
    await until("the Slider to work", `!${control("speed")}.inert`, 30000);
    await shows("speed_is", "1200", "at the run's start");
    await shows("measured", "1200 rpm", "at the run's start, in the Slider's unit");

    // the keys: an arrow is one step, a Page key ten, Home and End the ends
    await mouse(`${card("speed")}.querySelector("figcaption")`);
    await run(`${control("speed")}.focus()`);
    await key("ArrowRight", "ArrowRight", 39);
    await shows("speed_is", "1250", "after an arrow");
    await shows("speed", "1250 rpm", "after an arrow");
    await key("PageUp", "PageUp", 33);
    await shows("speed_is", "1750", "after Page Up");
    await key("End", "End", 35);
    await shows("speed_is", "3000", "after End");
    await until("the needle at the end", `${needle} === "3000"`);
    await key("Home", "Home", 36);
    await shows("speed_is", "0", "after Home");

    // a drag along the Slider, to three quarters of it
    const track = `${card("speed")}.querySelector(".dial-track")`;
    const from = await still(track, 0.25),
      to = await still(track, 0.75);
    assert.ok(from && to, "the Slider's track");
    const press = (type: string, [x, y]: [number, number], buttons: number) =>
      cmd("Input.dispatchMouseEvent", { type, x, y, button: "left", buttons, clickCount: 1 });
    await press("mousePressed", from, 1);
    await shows("speed_is", "750", "pressed at a quarter");
    for (let i = 1; i <= 6; i++) await press("mouseMoved", [from[0] + ((to[0] - from[0]) * i) / 6, from[1]], 1);
    await press("mouseReleased", to, 0);
    await shows("speed_is", "2250", "dragged to three quarters");
    await shows("measured", "2250 rpm", "dragged to three quarters");

    // a double-click goes back to the start value
    await mouse(control("speed"), 2);
    await shows("speed_is", "1200", "after a double-click");

    // the Knob: dragged up it turns up, and the Level follows, to both sides of zero
    const at = await still(control("heading"));
    assert.ok(at, "the Knob");
    await press("mousePressed", at, 1);
    for (let i = 1; i <= 4; i++) await press("mouseMoved", [at[0], at[1] - 10 * i], 1);
    await press("mouseReleased", [at[0], at[1] - 40], 0);
    await until("the Knob turned up", `Number.parseFloat(${reads("heading_is")}) > 100`);
    await run(`${control("heading")}.focus()`);
    await key("Home", "Home", 36);
    await shows("heading_is", "−180", "after Home");
    await shows("tilt", "−180 °", "outside the Level's range, the number says the true value");
    await until("the Level over its range", `${card("tilt")}.querySelector(".level-instrument.over")`);
    await run(`${control("heading")}.focus()`);
    await mouse(control("heading"), 2);
    await shows("heading_is", "30", "after a double-click");
    await until("the Level in its range", `!${card("tilt")}.querySelector(".level-instrument.over")`);

    // over the red mark, for the picture
    await run(`${control("speed")}.focus()`);
    await key("End", "End", 35);
    await key("PageDown", "PageDown", 34);
    await shows("speed_is", "2500", "a page below the end");
    await key("ArrowUp", "ArrowUp", 38);
    await key("ArrowUp", "ArrowUp", 38);
    await shows("speed_is", "2600", "two steps up");
    await run(`document.activeElement.blur()`);
    if (process.env.SIMPLICIAL_E2E_SHOTS)
      for (const theme of ["light", "dark"]) {
        await run(`document.documentElement.dataset.theme = "${theme}"`);
        await run(`document.querySelectorAll(".toast").forEach((t) => t.remove())`);
        await settled();
        await sleep(300);
        await shot(page, `board-dials-${theme}`);
      }

    // the run stopped: the controls are back where they start and not to be worked
    if (await run<boolean>(`!!document.querySelector(".notch[data-open]")`)) await key("Escape", "Escape", 27);
    await key("Escape", "Escape", 27);
    await until("the run stopped", `document.querySelector(".run-state").dataset.status === "cancelled"`);
    await until("the Slider still", `${control("speed")}.inert`);
    await shows("speed", "1200 rpm", "after the run");
    await shows("heading", "30 °", "after the run");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
