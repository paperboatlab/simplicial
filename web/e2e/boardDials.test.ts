// End to end: the Board's Slider and Knob send their number to the run that goes, and its Gauge and Level read numbers:
// where they stand before a run, under the keys, a drag and a double-click, after the run and in its replay. And the
// same inside a subsystem that gives them their range. The real engine, station and page.
// SIMPLICIAL_E2E_SHOTS=<dir> saves the Board during the run, in light and dark.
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

    // the run stopped: the controls stand where it left them, and are not to be worked
    await run(`${control("heading")}.focus()`);
    await key("End", "End", 35);
    await shows("heading_is", "180", "turned to the end"); // the run has it: the Knob itself says so at once
    await run(`document.activeElement.blur()`);
    if (await run<boolean>(`!!document.querySelector(".notch[data-open]")`)) await key("Escape", "Escape", 27);
    await key("Escape", "Escape", 27);
    await until("the run stopped", `document.querySelector(".run-state").dataset.status === "cancelled"`);
    await until("the Slider still", `${control("speed")}.inert`);
    await shows("speed", "2600 rpm", "after the run");
    await shows("heading", "180 °", "after the run");

    // its replay: where each stood at the time looked at. The run panel goes to its first key a frame after it opens;
    // here that frame comes late, as on a busy computer, with the focus on the line already: it stays there, so Home
    // reaches the line (paperboat-ui#963)
    const playhead = `document.querySelector('[aria-label="Replay position, s"]')`;
    await run(`window.held = []; window.realFrame = window.requestAnimationFrame;
      window.requestAnimationFrame = (f) => window.held.push(f)`);
    if (!(await run<boolean>(`!!document.querySelector(".notch[data-open]")`))) await key(".", "Period", 190, CTRL);
    await until("the replay's line", `!!${playhead}`);
    await run(`${playhead}.focus()`);
    await run(`window.requestAnimationFrame = window.realFrame; for (const f of window.held) f(performance.now())`);
    await key("Home", "Home", 36);
    await shows("speed", "1200 rpm", "at the replay's start");
    await shows("heading", "30 °", "at the replay's start");
    assert.equal(await inert("speed"), true, "the Slider in a replay");
    await run(`${playhead}.focus()`);
    await key("End", "End", 35);
    await shows("speed", "2600 rpm", "at the replay's end");
    await shows("heading", "180 °", "at the replay's end");
    assert.equal(await inert("heading"), true, "the Knob in a replay");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

// a subsystem with a parameter for its Slider's and its Gauge's end, and one for where the Slider starts
const MOTOR = {
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration: 120, speed: 1 },
  flow: {
    nodes: [
      {
        id: "speed",
        type: "slider",
        params: { from: 0, to: { var: "rated" }, step: "50", initial: { var: "home" }, unit: "rpm" },
        pos: [0, 0],
      },
      { id: "measured", type: "gauge", params: { from: 0, to: { var: "rated" } }, pos: [300, 0] },
    ],
    edges: [{ from: ["speed", "y"], to: ["measured", "in"] }],
    groups: [
      {
        id: "motor",
        kind: "subsystem",
        nodes: ["speed", "measured"],
        pos: [0, 0],
        mask: [
          { name: "rated", type: "number", value: 1500 },
          { name: "home", type: "number", value: 300 },
        ],
        values: { rated: 2000 },
      },
    ],
  },
};

test("in a subsystem a control and a Gauge have the range its parameters give them", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("board-dials-subsystem");
  const folder = path.join(tmp, "Furuta Lab"),
    home = path.join(tmp, "home");
  fs.mkdirSync(folder);
  fs.mkdirSync(home);
  fs.writeFileSync(path.join(folder, "motor.psf"), JSON.stringify(MOTOR));
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }) });
  const { page } = app;
  try {
    const { cmd, run, until, settled, key } = page;
    const card = (id: string) => `document.querySelector('.pg-board [data-card="${id}"]')`;
    const control = `${card("speed")}.querySelector(".dial-control")`;
    const reads = (id: string) => `${card(id)}.querySelector("output")?.textContent.trim()`;
    const shows = (id: string, text: string, when: string) =>
      until(`${id} shows ${text} ${when}`, `${reads(id)} === ${JSON.stringify(text)}`);
    const end = `${card("measured")}.querySelector('[role="meter"]')?.getAttribute("aria-valuemax")`;

    await cmd("Page.navigate", { url: app.url("motor.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("motor.psf")`, 40000);
    await key("3", "Digit3", 51, 1); // Alt 3: the Board
    await until("the Board", `document.querySelector('.pg-board [data-card="speed"]')`);
    await settled();
    await shows("speed", "300 rpm", "before the run, at the parameter's default");
    await until("the Gauge's end", `${end} === "2000"`);

    await key("r", "KeyR", 82, CTRL);
    await until("the Slider to work", `!${control}.inert`, 30000);
    await run(`${control}.focus()`);
    await key("End", "End", 35);
    await shows("speed", "2000 rpm", "after End");
    await shows("measured", "2000 rpm", "after End");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

// a range and a start typed as formulas into the blocks' own settings: only the engine works them out
const FORMULAS = {
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration: 120, speed: 1 },
  variables: [
    { name: "rated", type: "number", value: 1500 },
    { name: "home", type: "number", value: 30 },
  ],
  flow: {
    nodes: [
      {
        id: "speed",
        type: "slider",
        params: { from: 0, to: { expr: "2 * rated" }, step: "50", initial: { expr: "rated / 5" }, unit: "rpm" },
        pos: [0, 0],
      },
      { id: "measured", type: "gauge", params: { from: 0, to: { expr: "2 * rated" } }, pos: [300, 0] },
      { id: "heading", type: "knob", params: { from: -180, to: 180, initial: { var: "home" } }, pos: [0, 200] },
      { id: "heading_is", type: "display", pos: [300, 200] },
    ],
    edges: [
      { from: ["speed", "y"], to: ["measured", "in"] },
      { from: ["heading", "y"], to: ["heading_is", "in"] },
    ],
  },
};

test("a formula's range is the engine's, and a start or range changed after a run wins over what it left", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("board-dials-formulas");
  const folder = path.join(tmp, "Furuta Lab"),
    home = path.join(tmp, "home");
  fs.mkdirSync(folder);
  fs.mkdirSync(home);
  fs.writeFileSync(path.join(folder, "formulas.psf"), JSON.stringify(FORMULAS));
  fs.writeFileSync(path.join(home, "settings.json"), JSON.stringify({ version: 1, theme: "light", scale: 1 }));
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }) });
  const { page } = app;
  try {
    const { cmd, run, until, settled, key, mouse } = page;
    const card = (id: string) => `document.querySelector('.pg-board [data-card="${id}"]')`;
    const control = `${card("speed")}.querySelector(".dial-control")`;
    const reads = (id: string) => `${card(id)}.querySelector("output")?.textContent.trim()`;
    const shows = (id: string, text: string, when: string) =>
      until(`${id} shows ${text} ${when}`, `${reads(id)} === ${JSON.stringify(text)}`);
    const end = `${card("measured")}.querySelector('[role="meter"]')?.getAttribute("aria-valuemax")`;
    /** `name`, in the Variables card, to `text`. */
    const set = async (name: string, text: string) => {
      await mouse(
        `[...document.querySelectorAll(".var-row-head")].find((h) => h.querySelector("b").textContent === "${name}")`,
      );
      await settled(); // one row is open at a time
      const value = `[...document.querySelectorAll(".vedit label")].find((l) => l.querySelector("span")?.textContent === "value")?.querySelector("input")`;
      await until(`${name}'s value`, value);
      await run(`${value}.focus(), ${value}.select()`);
      await cmd("Input.insertText", { text });
      await key("Enter", "Enter", 13);
    };
    const unworked = async (when: string) => {
      for (const id of ["speed", "measured"])
        await until(
          `no range on ${id} ${when}`,
          `${card(id)}.querySelector(".instrument-hint")?.textContent === "Run to work out its formula"`,
        );
    };

    await cmd("Page.navigate", { url: app.url("formulas.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("formulas.psf")`, 40000);
    await key("3", "Digit3", 51, 1); // Alt 3: the Board
    await until("the Board", `document.querySelector('.pg-board [data-card="speed"]')`);
    await settled();
    await unworked("before a run");

    await key("r", "KeyR", 82, CTRL);
    await until("the Slider to work", `${control} && !${control}.inert`, 30000);
    await shows("speed", "300 rpm", "at the start the engine worked out");
    await until("the Gauge's end", `${end} === "3000"`);
    await run(`${control}.focus()`);
    await key("End", "End", 35);
    await shows("speed", "3000 rpm", "at the end of the range");
    await shows("measured", "3000 rpm", "at the end of the range");
    await run(`${card("heading")}.querySelector(".dial-control").focus()`);
    await key("End", "End", 35);
    await shows("heading_is", "180", "turned to the end");

    // the run stopped: the numbers hold while the variable they were worked out from does
    await run(`document.activeElement.blur()`);
    if (await run<boolean>(`!!document.querySelector(".notch[data-open]")`)) await key("Escape", "Escape", 27);
    await key("Escape", "Escape", 27);
    await until("the run stopped", `document.querySelector(".run-state").dataset.status === "cancelled"`);
    await shows("speed", "3000 rpm", "after the run");
    await until("the Gauge's end after the run", `${end} === "3000"`);

    // the variable changed: the range and the start are others now, which no run has said; the Knob's are as they were
    await set("rated", "1000");
    await unworked("after the variable changed");
    await shows("heading", "180", "another block's variable changed");
    // its start changed after the run: the newer of the two wins
    await set("home", "60");
    await shows("heading", "60", "after its start changed");

    await key("r", "KeyR", 82, CTRL);
    await until("the Slider to work again", `${control} && !${control}.inert`, 30000);
    await shows("speed", "200 rpm", "at the new start");
    await until("the Gauge's new end", `${end} === "2000"`);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

// a Slider and a Knob with a step of one, to count what arrives
const COUNTED = {
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration: 120, speed: 1 },
  flow: {
    nodes: [
      { id: "speed", type: "slider", params: { from: 0, to: 270, step: "1", initial: 0 }, pos: [0, 0] },
      { id: "heading", type: "knob", params: { from: 0, to: 270, step: "1", initial: 0 }, pos: [0, 200] },
      { id: "speed_is", type: "display", pos: [300, 0] },
      { id: "heading_is", type: "display", pos: [300, 200] },
    ],
    edges: [
      { from: ["speed", "y"], to: ["speed_is", "in"] },
      { from: ["heading", "y"], to: ["heading_is", "in"] },
    ],
  },
};

test("a key held or tapped 30 times a second during a run moves a step for each press", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("board-dials-counted");
  const folder = path.join(tmp, "Furuta Lab"),
    home = path.join(tmp, "home");
  fs.mkdirSync(folder);
  fs.mkdirSync(home);
  fs.writeFileSync(path.join(folder, "counted.psf"), JSON.stringify(COUNTED));
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }) });
  const { page } = app;
  try {
    const { cmd, run, until, settled, key } = page;
    const card = (id: string) => `document.querySelector('.pg-board [data-card="${id}"]')`;
    const control = (id: string) => `${card(id)}.querySelector(".dial-control")`;
    const reads = (id: string) => `${card(id)}.querySelector("output")?.textContent.trim()`;

    await cmd("Page.navigate", { url: app.url("counted.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("counted.psf")`, 40000);
    await key("3", "Digit3", 51, 1); // Alt 3: the Board
    await until("the Board", `document.querySelector('.pg-board [data-card="heading"]')`);
    await settled();
    await key("r", "KeyR", 82, CTRL);
    await until("the Knob to work", `!${control("heading")}.inert`, 30000);

    /** 27 presses of an arrow on `id`, 33 ms apart: the one key held, or 27 taps. */
    const press = async (id: string, arrow: "ArrowUp" | "ArrowDown", held: boolean) => {
      await run(`${control(id)}.focus()`);
      const event = { key: arrow, code: arrow, windowsVirtualKeyCode: arrow === "ArrowUp" ? 38 : 40 };
      const start = performance.now();
      for (let i = 0; i < 27; i++) {
        await sleep(Math.max(0, start + i * 33 - performance.now()));
        await cmd("Input.dispatchKeyEvent", { type: "rawKeyDown", ...event, autoRepeat: held && i > 0 });
        if (!held) await cmd("Input.dispatchKeyEvent", { type: "keyUp", ...event });
      }
      if (held) await cmd("Input.dispatchKeyEvent", { type: "keyUp", ...event });
    };
    const arrived: string[] = [];
    for (const [id, arrow, held, to] of [
      ["heading", "ArrowUp", true, 27],
      ["heading", "ArrowDown", false, 0],
      ["speed", "ArrowUp", true, 27],
      ["speed", "ArrowDown", false, 0],
    ] as const) {
      await press(id, arrow, held);
      await sleep(1000); // what the run answers last is in
      const got = await run<string>(reads(`${id}_is`));
      arrived.push(
        `${id} ${held ? "held" : "tapped"} to ${to}: the run has ${got}, the control shows ${await run<string>(reads(id))}`,
      );
    }
    assert.deepEqual(arrived, [
      "heading held to 27: the run has 27, the control shows 27",
      "heading tapped to 0: the run has 0, the control shows 0",
      "speed held to 27: the run has 27, the control shows 27",
      "speed tapped to 0: the run has 0, the control shows 0",
    ]);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
