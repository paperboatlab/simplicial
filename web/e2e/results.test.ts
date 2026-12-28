// End to end: Save results (simplicial#466, the results format's stage 11). A flow on the scratchpad with a Scope and
// a Display, its Board layout saved before stage 11 with the Scope's settings in it (a 2 s window, no grid, input b
// hidden): the Scope keeps them; its cursors, zoom tool and trigger work on the Board; Run › Save results (Ctrl Alt S)
// writes every monitor's results into the folder; the Scope's ⋯ › Export › Save results… writes its own monitor's,
// over the time it shows, without the flow's variables and the station's props. Each file is read back by the kit's
// reader (web/scripts/results-read.ts --json).
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missingService, ROOT, type Page, shot, startApp, STATION, tempDir, testEnv, waitFor } from "./harness.ts";
import { shortcutModifier } from "./shortcuts.ts";

const ALT = 1,
  CTRL = shortcutModifier().mask;

const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      { id: "wave", type: "sine", pos: [0, 0] },
      { id: "ramp", type: "ramp", pos: [0, 160] },
      { id: "scope", type: "scope", pos: [300, 0] },
      { id: "time", type: "display", pos: [300, 200] },
    ],
    edges: [
      { from: ["wave", "y"], to: ["scope", "a"] },
      { from: ["ramp", "y"], to: ["scope", "b"] },
      { from: ["ramp", "y"], to: ["time", "in"] },
    ],
  },
  // a layout as Simplicial saved it before stage 11: the Scope's settings as they were
  board: {
    columns: 6,
    instruments: [
      {
        block: "scope",
        size: "large",
        at: [0, 0],
        settings: { timeSpanMode: "tracking", window: 2, grid: false, hidden: ["b"] },
      },
      { block: "time", at: [4, 0] },
    ],
  },
  run: { duration: 3, speed: 1 },
};

type Read = { signals: string[]; rows: number; start?: number; stop?: number; parameters: string[] };
/** The file as the kit's reader reads it: it fails on a wrong hash, a short row or a missing stop. */
function readBack(file: string): Read {
  const r = spawnSync(
    process.execPath,
    ["--import", "./web/scripts/kit.ts", "web/scripts/results-read.ts", "--json", file],
    { cwd: ROOT, encoding: "utf8" },
  );
  assert.equal(r.status, 0, `the kit reads ${file}: ${r.stderr}`);
  return JSON.parse(r.stdout.trim().split("\n").at(-1)!) as Read;
}

const SCOPE = `document.querySelector(".pg-board figure.scope")`;
/** The Scope's plot with the run drawn to its end (`end` s): a run says done before the plot is there, and the plot is
 *  made before the samples are in it. */
const drawn = (end: number) =>
  `${SCOPE}?.querySelector(".u-over") && Number(${SCOPE}.querySelector(".pb-results")?.dataset.span?.split(" ")[1]) >= ${end}`;
const setName = (page: Page, value: string) =>
  page.run(`(() => { const i = document.querySelector('.save-run input[aria-label="Name"]');
    Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, "value").set.call(i, ${JSON.stringify(value)});
    i.dispatchEvent(new Event("input", { bubbles: true })); })()`);
/** A switch of the dialog by its name: on or off, null when it isn't there. */
const checked = (page: Page, label: string) =>
  page.run<boolean | null>(
    `(() => { const s = document.querySelector('.save-run [role="switch"][aria-label=${JSON.stringify(label)}]'); return s ? s.getAttribute("aria-checked") === "true" : null; })()`,
  );
const flip = (page: Page, label: string) =>
  page.run(`document.querySelector('.save-run [role="switch"][aria-label=${JSON.stringify(label)}]').click()`);
const THEMES = JSON.stringify({ version: 1, theme: "light", scale: 1 });

test("Save results: the run's results saved and read back; the Scope's settings, zoom, cursors and trigger", {
  skip: missingService,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("results");
  const folder = path.join(tmp, "flows"),
    home = path.join(tmp, "home");
  fs.mkdirSync(folder);
  fs.mkdirSync(home);
  fs.writeFileSync(path.join(folder, "motor.psf"), JSON.stringify(FLOW));
  fs.writeFileSync(path.join(home, "settings.json"), THEMES);
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }), service: true });
  const { page } = app;
  const { run, until, click } = page;
  try {
    await page.cmd("Page.navigate", { url: app.url("motor.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("motor.psf")`, 40000);
    await page.key("3", "Digit3", 51, ALT); // the Board
    await until("the Board in view", `!document.querySelector(".pg-board").inert`);
    await until("the Scope", SCOPE);

    // before a run Save results says why it can't
    await page.key("s", "KeyS", 83, CTRL | ALT);
    assert.equal(await run<boolean>(`!!document.querySelector(".save-run")`), false, "no dialog without a run");

    await page.key("r", "KeyR", 82, CTRL);
    await until("the run's end", `document.querySelector(".run-state")?.dataset.status === "done"`, 60000);
    await until("the Scope's plot of the run", drawn(FLOW.run.duration));

    // the layout's Scope settings, read as they were saved: input b hidden, no grid, a 2 s window
    await until("the Scope's legend", `${SCOPE}.querySelector(".scope-legend .scope-entry")`);
    assert.equal(await run<number>(`${SCOPE}.querySelectorAll(".scope-legend .scope-entry.off").length`), 1);
    await click(".pg-board .scope-keys button", "⋯");
    await until("the Scope's ⋯", `document.querySelector(".scope-pop")`);
    assert.equal(await run<string>(`document.querySelector('.scope-pop input[type="number"]').value`), "2");
    assert.equal(
      await run<boolean>(
        `[...document.querySelectorAll(".scope-pop label")].find((l) => l.textContent.trim() === "grid").querySelector("input").checked`,
      ),
      false,
    );
    // its Export is the kit's, with Save results… in place of the plot's Results items
    const items = await run<string[]>(
      `[...document.querySelectorAll(".scope-pop .opt")].map((b) => b.textContent.trim())`,
    );
    const mac = shortcutModifier().key === "Meta";
    for (const item of [
      mac ? "Save results… ⌘ Option S" : "Save results… Ctrl Alt S",
      "CSV, all",
      "MAT…",
      "Picture, PNG",
      mac ? "Copy picture ⌘ Shift C" : "Copy picture Ctrl Shift C",
    ])
      assert.ok(items.includes(item), `${item} in the Scope's Export (${items})`);
    assert.equal(
      items.some((i) => i.startsWith("Results")),
      false,
    );
    await click(".pg-board .scope-keys button", "⋯");
    await until("the Scope's ⋯ closed", `!document.querySelector(".scope-pop")`);

    // the Scope on the Board: C its cursors and readout, Z the zoom tool (Esc back), T its trigger
    const press = async (key: string, code: string, vk: number) => {
      await run(`${SCOPE}.focus()`);
      await page.key(key, code, vk);
    };
    await press("c", "KeyC", 67);
    await until("the cursors' readout", `${SCOPE}.querySelector(".scope-readout")`);
    await press("c", "KeyC", 67);
    await until("no readout", `!${SCOPE}.querySelector(".scope-readout")`);
    await press("z", "KeyZ", 90);
    await until("the zoom tool", `${SCOPE}.querySelector(".scope-plot.tool-zoom")`);
    await press("Escape", "Escape", 27);
    await until("back to pan", `!${SCOPE}.querySelector(".scope-plot.tool-zoom")`);
    // the trigger key, or (a narrow caption folds it) ⋯'s trigger: on or not
    const triggerKey = `[...${SCOPE}.querySelectorAll(".scope-keys button")].find((b) => b.textContent.trim() === "trigger")`;
    const triggerOn = async () => {
      if (await run<boolean>(`!!${triggerKey}`))
        return run<boolean>(`${triggerKey}.getAttribute("aria-pressed") === "true"`);
      await click(".pg-board .scope-keys button", "⋯");
      await until("the Scope's ⋯", `document.querySelector(".scope-pop")`);
      const on = await run<boolean>(
        `[...document.querySelectorAll(".scope-pop .opt")].find((b) => b.textContent.trim() === "trigger").classList.contains("on")`,
      );
      await click(".pg-board .scope-keys button", "⋯");
      await until("the Scope's ⋯ closed", `!document.querySelector(".scope-pop")`);
      return on;
    };
    const triggerMenu = async () => {
      await press("t", "KeyT", 84);
      await until("the trigger's menu", `document.querySelector('.scope-pop[aria-label="Trigger"]')`);
    };
    await triggerMenu();
    await click(".scope-pop .opt", "rising");
    await waitFor("the trigger on", () => triggerOn());
    if (!(await run<boolean>(`!!document.querySelector('.scope-pop[aria-label="Trigger"]')`))) await triggerMenu();
    await click(".scope-pop .opt", "No trigger");
    await waitFor("the trigger off", async () => !(await triggerOn()));

    // Run › Save results (Ctrl Alt S): every monitor, the whole run, into the folder
    await page.key("s", "KeyS", 83, CTRL | ALT);
    await until("Save results", `document.querySelector(".save-run")`);
    assert.equal(
      await run<string>(`document.querySelector('.save-run input[aria-label="Name"]').value`),
      "runs/motor.pbr",
    );
    assert.equal(await checked(page, "Every monitor"), true);
    assert.equal(await checked(page, "Only the visible range"), null, "no range from the notch");
    await click(".save-run .key", "Save");
    const whole = path.join(folder, "runs", "motor.pbr");
    await waitFor("the results file", () => fs.existsSync(whole), 20000);
    await until("the dialog closed", `!document.querySelector(".save-run")`);
    await until(
      "the toast",
      `[...document.querySelectorAll(".toast")].some((t) => t.textContent.includes("Saved runs/motor.pbr"))`,
    );
    const all = readBack(whole);
    assert.deepEqual(all.signals.filter((s) => s.startsWith("scope")).sort(), ["scope.a", "scope.b"]);
    assert.ok(
      all.signals.some((s) => s.startsWith("time")),
      `the Display's too (${all.signals})`,
    );
    assert.ok(all.rows > 10, `every sample (${all.rows} rows)`);

    // the Scope's ⋯ › Export › Save results…, zoomed in: its monitor, the time it shows, no variables or props
    const box = await run<{ x: number; y: number; w: number; h: number }>(
      `(() => { const r = ${SCOPE}.querySelector(".u-over").getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height }; })()`,
    );
    await page.cmd("Input.dispatchMouseEvent", {
      type: "mouseWheel",
      x: box.x + box.w / 2,
      y: box.y + box.h / 2,
      deltaX: 0,
      deltaY: -200,
      modifiers: CTRL,
    });
    await click(".pg-board .scope-keys button", "⋯");
    await until("the Scope's ⋯", `document.querySelector(".scope-pop")`);
    await click(".scope-pop .opt", "Save results…");
    await until("Save results", `document.querySelector(".save-run")`);
    assert.equal(await checked(page, "Every monitor"), false);
    assert.deepEqual(
      await run<string[]>(
        `[...document.querySelectorAll('.save-run [aria-label="Monitors"] label')].filter((l) => l.querySelector("input").checked).map((l) => l.textContent.trim())`,
      ),
      ["scope"],
    );
    await setName(page, "runs/motor-detail.pbr");
    const shown = await run<string>(
      `[...document.querySelectorAll(".save-run .set-row")].find((r) => r.textContent.startsWith("Only the visible range")).querySelector("small").textContent`,
    );
    await flip(page, "Only the visible range");
    await flip(page, "Parameters");
    assert.equal(await checked(page, "Only the visible range"), true);
    assert.equal(await checked(page, "Parameters"), false);
    await click(".save-run .key", "Save");
    const detail = path.join(folder, "runs", "motor-detail.pbr");
    await waitFor("the detail file", () => fs.existsSync(detail), 20000);
    await until("the dialog closed", `!document.querySelector(".save-run")`);
    const some = readBack(detail);
    assert.deepEqual(some.signals, ["scope.a", "scope.b"]);
    assert.ok(some.rows < all.rows, `the time shown only (${some.rows} of ${all.rows} rows)`);
    assert.ok(typeof some.start === "number" && typeof some.stop === "number" && some.stop - some.start < 3);
    // the file keeps the range the dialog said, not the plot's own noise in it (0.4 as 0.3999999999999999)
    assert.equal(shown, `${some.start} – ${some.stop} s`, "the saved range is the one the dialog says");
    assert.equal(
      some.parameters.some((k) => k === "variable" || k === "prop"),
      false,
    );

    // a results file is drawn in the preview window: clicked in the folder's files, and as Paperboat's Launcher opens
    // one (the app that wrote it, with ?open=; paperboat#512)
    const inWindow = (name: string) =>
      `document.querySelector(".pb-preview h2")?.textContent === "${name}" && document.querySelector(".pb-preview .pb-results-figure canvas")`;
    const said = `[...document.querySelectorAll(".toast")].map((t) => t.textContent).join(" | ")`;
    await click(".ws-well");
    await until("the folder's files", `document.querySelector('.hub-fly [data-path="runs"]')`);
    await click('.hub-fly [data-path="runs"]');
    await until("its results", `document.querySelector('.hub-fly [data-path="runs/motor.pbr"]')`);
    await click('.hub-fly [data-path="runs/motor.pbr"]');
    await until("the file in the window", inWindow("motor.pbr"));
    assert.ok(await run<boolean>(`!!document.querySelector(".hub-fly")`), "the list stays beside it");
    assert.match(
      await run<string>(`document.querySelector(".pb-preview .pb-results-facts").textContent`),
      /Simplicial/,
    );
    assert.doesNotMatch(await run<string>(said), /No app opens/);
    await shot(page, "results-window");

    await page.cmd("Page.navigate", { url: app.url("runs/motor-detail.pbr") });
    await until("the file the address names, in the window", inWindow("motor-detail.pbr"));
    assert.doesNotMatch(await run<string>(said), /Can't open/);
    assert.doesNotMatch(await run<string>(`location.search`), /open=/, "asked once");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

const DIALOG = `document.querySelector(".save-run")`;
/** Where focus is, as a word: the dialog's field or key by its name, "a toast" (they stand over a dialog, and Tab goes
 *  on to their keys after its own), or "outside". */
const focused = (page: Page) =>
  page.run<string>(
    `(() => { const a = document.activeElement; return a?.closest(".toasts") ? "a toast" : a && a.closest(".dialog") ? (a.getAttribute("aria-label") || (a.querySelector("kbd") ? a.firstChild.textContent : a.textContent).trim() || a.tagName) : "outside"; })()`,
  );

test("Save results: the kit's parts in light and dark, a modal, and a taken name asks before it is replaced (#554)", {
  skip: missingService,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("results-554");
  const folder = path.join(tmp, "flows"),
    home = path.join(tmp, "home");
  fs.mkdirSync(path.join(folder, "runs"), { recursive: true });
  fs.mkdirSync(home);
  fs.writeFileSync(path.join(folder, "motor.psf"), JSON.stringify(FLOW));
  fs.writeFileSync(path.join(home, "settings.json"), THEMES);
  const taken = path.join(folder, "runs", "motor.pbr");
  fs.writeFileSync(taken, "an earlier run");
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }), service: true });
  const { page } = app;
  const { run, until, click } = page;
  try {
    await page.cmd("Page.navigate", { url: app.url("motor.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("motor.psf")`, 40000);
    await page.key("r", "KeyR", 82, CTRL);
    await until("the run's end", `document.querySelector(".run-state")?.dataset.status === "done"`, 60000);

    // the dialog is the kit's, light and dark: rows, switches and a well, none of the page's own unstyled classes
    await page.key("s", "KeyS", 83, CTRL | ALT);
    await until("Save results", DIALOG);

    assert.equal(
      await run<number>(`${DIALOG}.querySelectorAll('[class*="save-run-"]').length`),
      0,
      "no class of its own",
    );
    assert.equal(
      await run<number>(`${DIALOG}.querySelectorAll('input[type="checkbox"]').length`),
      0,
      "no bare checkbox",
    );
    assert.equal(await run<number>(`${DIALOG}.querySelectorAll('[role="switch"]').length`), 2);
    assert.equal(await run<number>(`${DIALOG}.querySelectorAll(".set-row").length`), 4);
    assert.equal(await run<number>(`${DIALOG}.querySelectorAll("input.well").length`), 1);
    // the rows are stacked and a row's name and its control sit side by side, never over each other
    const overlaps = () =>
      run<string[]>(`(() => {
        const out = [], rows = [...${DIALOG}.querySelectorAll(".set-row, .choice-row")];
        const box = (e) => e.getBoundingClientRect();
        const meet = (a, b) => a.left < b.right - 1 && b.left < a.right - 1 && a.top < b.bottom - 1 && b.top < a.bottom - 1;
        rows.forEach((r, i) => {
          const sl = r.querySelector(".sl"), ctl = r.querySelector(".sctl");
          if (sl && ctl && meet(box(sl), box(ctl))) out.push("name over control: " + r.textContent.trim().slice(0, 30));
          for (const o of rows.slice(i + 1)) if (meet(box(r), box(o))) out.push("rows meet: " + r.textContent.trim().slice(0, 20) + " / " + o.textContent.trim().slice(0, 20));
        });
        return out;
      })()`);
    for (const theme of ["light", "dark"]) {
      await run(`document.documentElement.dataset.theme = ${JSON.stringify(theme)}`);
      assert.deepEqual(await overlaps(), [], `${theme}: nothing overlaps`);
      await flip(page, "Every monitor"); // the monitors listed under it
      await until("the monitors", `${DIALOG}.querySelector('[aria-label="Monitors"]')`);
      assert.deepEqual(await overlaps(), [], `${theme}: nothing overlaps with the monitors listed`);
      await flip(page, "Every monitor");
      await until("the monitors gone", `!${DIALOG}.querySelector('[aria-label="Monitors"]')`);
    }

    // focus starts in the name, and Tab goes round the dialog and the toast over it, forward and back, never to the page
    assert.equal(await focused(page), "Name");
    const went: string[] = [];
    for (let i = 0; i < 12; i++) {
      await page.key("Tab", "Tab", 9);
      went.push(await focused(page));
      assert.notEqual(went.at(-1), "outside", `Tab never reaches the page behind (${went})`);
    }
    for (const name of ["Name", "Save", "Cancel"]) assert.ok(went.includes(name), `Tab reaches ${name} (${went})`);
    if (went.includes("a toast"))
      assert.ok(
        went.lastIndexOf("Name") > went.indexOf("a toast"),
        `past a toast's keys it is in the dialog (${went})`,
      );
    await run(`${DIALOG}.querySelector('input[aria-label="Name"]').focus()`);
    await page.key("Tab", "Tab", 9, 8); // Shift Tab from the first goes to the last
    assert.notEqual(await focused(page), "outside");

    // Ctrl R doesn't run the flow behind it: the run stays done
    await page.key("r", "KeyR", 82, CTRL);
    await new Promise((r) => setTimeout(r, 1500));
    assert.equal(await run<string>(`document.querySelector(".run-state")?.dataset.status`), "done", "no run behind it");
    assert.ok(await run<boolean>(`!!${DIALOG}`), "the dialog is still there");

    // a backslash path: said, and Save off
    await setName(page, "runs\\motor.pbr");
    assert.match(await run<string>(`${DIALOG}.querySelector(".field-error").textContent`), /with \//);
    assert.equal(
      await run<boolean>(
        `[...${DIALOG}.querySelectorAll(".key")].find((k) => k.textContent.trim() === "Save").disabled`,
      ),
      true,
    );

    // a name that is taken: asks first, Cancel the default; nothing is written until Replace
    await setName(page, "runs/motor.pbr");
    await click(".save-run .key", "Save");
    await until(
      "the question",
      `[...document.querySelectorAll(".dialog")].some((d) => d.getAttribute("aria-label") === "Replace the file?")`,
    );
    assert.equal(await focused(page), "Cancel", "Cancel is the default");
    assert.equal(fs.readFileSync(taken, "utf8"), "an earlier run");
    await page.key("Tab", "Tab", 9);
    await page.key("Tab", "Tab", 9);
    assert.notEqual(await focused(page), "outside", "Tab stays in the question");
    await run(
      `[...[...document.querySelectorAll(".dialog")].at(-1).querySelectorAll("button.key")].find((k) => k.textContent.startsWith("Cancel")).focus()`,
    );
    // Enter on the default is Cancel (a typed Enter carries its text, or a key does not press)
    for (const type of ["keyDown", "keyUp"])
      await page.cmd("Input.dispatchKeyEvent", {
        type,
        key: "Enter",
        code: "Enter",
        windowsVirtualKeyCode: 13,
        text: "\r",
      });
    await until("the question closed", `!document.querySelector('.dialog[aria-label="Replace the file?"]')`);
    assert.ok(await run<boolean>(`!!${DIALOG}`), "the dialog is still open after Cancel");
    assert.equal(fs.readFileSync(taken, "utf8"), "an earlier run", "not replaced");
    await click(".save-run .key", "Save");
    await until("the question", `document.querySelector('.dialog[aria-label="Replace the file?"]')`);
    await page.key("Escape", "Escape", 27); // Esc is Cancel too
    await until("the question closed", `!document.querySelector('.dialog[aria-label="Replace the file?"]')`);
    assert.equal(fs.readFileSync(taken, "utf8"), "an earlier run", "not replaced");
    await click(".save-run .key", "Save");
    await until("the question", `document.querySelector('.dialog[aria-label="Replace the file?"]')`);
    await click(".dialog .key", "Replace");
    await waitFor("the file replaced", () => fs.readFileSync(taken).subarray(0, 2).toString() === "PK", 20000);
    await until("the dialog closed", `!${DIALOG}`);
    assert.ok(readBack(taken).signals.length > 0, "a results file the kit reads");

    // a read-only file: refused with a clear message, no question, the file as it was
    fs.writeFileSync(taken, "an earlier run");
    fs.chmodSync(taken, 0o444);
    await page.key("s", "KeyS", 83, CTRL | ALT);
    await until("Save results", DIALOG);
    await click(".save-run .key", "Save");
    await until("the refusal", `${DIALOG}.querySelector(".dialog-foot .field-error")`);
    assert.match(
      await run<string>(`${DIALOG}.querySelector(".dialog-foot .field-error").textContent`),
      /runs\/motor\.pbr is read-only/,
    );
    assert.equal(await run<boolean>(`!!document.querySelector('.dialog[aria-label="Replace the file?"]')`), false);
    assert.equal(fs.readFileSync(taken, "utf8"), "an earlier run");
    assert.deepEqual(fs.readdirSync(path.join(folder, "runs")), ["motor.pbr"], "no temporary file left");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

// #574: a save that can't be done says why and stays open: no sample in the range asked for, beside the range; a folder
// that can't be written to, with the file's name.
test("Save results: a range with no sample and a read-only folder are said, and nothing is saved", {
  skip: missingService || (process.getuid?.() === 0 && "root writes into a read-only folder"),
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("results-574");
  const folder = path.join(tmp, "flows"),
    home = path.join(tmp, "home"),
    runs = path.join(folder, "runs");
  fs.mkdirSync(runs, { recursive: true });
  fs.mkdirSync(home);
  // a sample each second
  const flow = { ...FLOW, board: undefined, run: { duration: 8, output_step: 1 } };
  fs.writeFileSync(path.join(folder, "motor.psf"), JSON.stringify(flow));
  fs.writeFileSync(path.join(home, "settings.json"), THEMES);
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }), service: true });
  const { page } = app;
  const { run, until, click } = page;
  // SIMPLICIAL_E2E_SHOTS=<folder>: the words, light and dark
  const shots = async (name: string) => {
    for (const theme of process.env.SIMPLICIAL_E2E_SHOTS ? ["dark", "light"] : []) {
      await run(`document.documentElement.dataset.theme = ${JSON.stringify(theme)}`);
      await page.settled();
      await shot(page, `${name}-${theme}`);
    }
  };
  try {
    await page.cmd("Page.navigate", { url: app.url("motor.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("motor.psf")`, 40000);
    await page.key("3", "Digit3", 51, ALT); // the Board
    await until("the Board in view", `!document.querySelector(".pg-board").inert`);
    await until("the Scope", SCOPE);
    await page.key("r", "KeyR", 82, CTRL);
    await until("the run's end", `document.querySelector(".run-state")?.dataset.status === "done"`, 60000);
    await until("the Scope's plot of the run", drawn(flow.run.duration));

    // the Scope zoomed in between two samples
    const rangeRow = `[...${DIALOG}.querySelectorAll(".set-row")].find((r) => r.textContent.startsWith("Only the visible range")).querySelector("small")`;
    let between = false;
    for (let i = 0; i < 12 && !between; i++) {
      const box = await run<{ x: number; y: number; w: number; h: number }>(
        `(() => { const r = ${SCOPE}.querySelector(".u-over").getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height }; })()`,
      );
      await page.cmd("Input.dispatchMouseEvent", {
        type: "mouseWheel",
        x: box.x + box.w * 0.44, // about 3.5 of 8 s
        y: box.y + box.h / 2,
        deltaX: 0,
        deltaY: -400,
        modifiers: CTRL,
      });
      await page.settled();
      await click(".pg-board .scope-keys button", "⋯");
      await until("the Scope's ⋯", `document.querySelector(".scope-pop")`);
      await click(".scope-pop .opt", "Save results…");
      await until("Save results", DIALOG);
      const [from, to] = (await run<string>(`${rangeRow}.textContent`)).split(/ – | s/).map(Number);
      between = Math.ceil(from) > to;
      if (between) break;
      await click(".save-run .key", "Cancel");
      await until("the dialog closed", `!${DIALOG}`);
    }
    assert.ok(between, "the Scope shows no sample");
    await flip(page, "Only the visible range");
    await click(".save-run .key", "Save");
    await until("no samples, beside the range", `${rangeRow}.querySelector(".field-error")`);
    assert.match(await run<string>(`${rangeRow}.textContent`), /^No samples between 3\.\d+ and 3\.\d+ s$/);
    assert.equal(await run<boolean>(`!!${DIALOG}.querySelector(".dialog-foot .field-error")`), false, "said once");
    assert.deepEqual(fs.readdirSync(runs), [], "nothing saved");
    await shots("save-no-samples");
    await flip(page, "Only the visible range"); // the whole run: the words go
    assert.equal(await run<boolean>(`!!${rangeRow}.querySelector(".field-error")`), false);

    fs.chmodSync(runs, 0o555);
    await click(".save-run .key", "Save");
    await until("why", `${DIALOG}.querySelector(".dialog-foot .field-error")`);
    assert.equal(
      await run<string>(`${DIALOG}.querySelector(".dialog-foot .field-error").textContent`),
      "Couldn't save runs/motor.pbr: this folder is read-only",
    );
    await shots("save-read-only");
    fs.chmodSync(runs, 0o755);
    await click(".save-run .key", "Save");
    await waitFor("the results file", () => fs.existsSync(path.join(runs, "motor.pbr")), 20000);
    assert.deepEqual(page.errors, []);
  } finally {
    if (fs.existsSync(runs)) fs.chmodSync(runs, 0o755);
    await app.stop();
  }
});

// Every program's runs are kept in one place, the last three and those that go or are shown: the page says to a station
// that has restarted which run it shows.
test("Save results: a run the page shows is still there after the station restarts and three runs in a terminal", {
  skip: missingService,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("results-kept");
  const folder = path.join(tmp, "flows"),
    home = path.join(tmp, "home");
  fs.mkdirSync(folder);
  fs.mkdirSync(home);
  fs.writeFileSync(path.join(folder, "motor.psf"), JSON.stringify({ ...FLOW, run: { duration: 0.5 } }));
  fs.writeFileSync(path.join(home, "settings.json"), THEMES);
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }), service: true });
  const { page } = app;
  const { run, until, click } = page;
  try {
    // the page's sockets that have said which flow it shows
    await page.cmd("Page.addScriptToEvaluateOnNewDocument", {
      source: `{ const send = WebSocket.prototype.send; window.__watching = new Set();
        WebSocket.prototype.send = function (text) { send.call(this, text); if (String(text).includes('"flow.watch"')) __watching.add(this); }; }`,
    });
    await page.cmd("Page.navigate", { url: app.url("motor.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("motor.psf")`, 40000);
    await page.key("r", "KeyR", 82, CTRL);
    await until("the run's end", `document.querySelector(".run-state")?.dataset.status === "done"`, 60000);

    const before = await run<number>(`__watching.size`);
    await run(`[...__watching].at(-1).send('{"type":"station.restart"}')`);
    await until("the page on the station again", `__watching.size > ${before}`, 60000);
    for (let i = 0; i < 3; i++) {
      const r = spawnSync(STATION, ["--run", "--psf", path.join(folder, "motor.psf")], {
        cwd: folder,
        env: app.env,
        encoding: "utf8",
      });
      assert.equal(r.status, 0, `a run in a terminal: ${r.stderr}`);
    }

    await page.key("s", "KeyS", 83, CTRL | ALT);
    await until("Save results", DIALOG);
    await click(".save-run .key", "Save");
    await until("it saved, or why not", `!${DIALOG} || ${DIALOG}.querySelector(".field-error")`, 20000);
    assert.equal(await run<string | undefined>(`${DIALOG}?.querySelector(".field-error").textContent`), undefined);
    assert.ok(readBack(path.join(folder, "runs", "motor.pbr")).rows > 10);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
