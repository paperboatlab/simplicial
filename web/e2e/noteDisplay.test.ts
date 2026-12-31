// End to end: a Note is its text on the canvas. Double-click or Enter writes in it, Escape leaves it as it was, Save
// holds what is typed so far, and nothing is written during a run. A Display's plate says its last value, "–" before a
// run and the value of that time in a replay, and a small matrix keeps its rows on a small Display of the Board.
// SIMPLICIAL_E2E_SHOTS=<dir> saves pictures.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, startApp, tempDir, testEnv, waitFor } from "./harness.ts";
import { openNotch } from "./solverStation.ts";

const n = (id: string, type: string, x: number, y: number, params: object = {}) => ({ id, type, params, pos: [x, y] });
const w = (from: string, to: string) => ({ from: from.split("."), to: to.split(".") });
const TEXT = "The pole starts upright.\nTry 0.2 rad at the start, then push the cart once.";
const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  variables: [{ name: "why", type: "text", value: "From a variable" }],
  flow: {
    nodes: [
      n("note", "comment", 0, -160, { text: TEXT }),
      n("bound", "comment", 560, -160, { text: { var: "why" } }),
      n("time", "clock", 0, 0),
      n("K", "constant", 0, 120, { form: "matrix", value: "1 0; 0.5 1" }),
      n("word", "constant", 0, 240, { form: "text", value: "ready" }),
      n("d1", "display", 260, 0),
      n("d2", "display", 260, 120),
      n("d3", "display", 260, 240),
    ],
    edges: [w("time.t", "d1.in"), w("K.y", "d2.in"), w("word.y", "d3.in")],
  },
  run: { duration: 3, speed: 1 },
};
const node = (id: string) => `document.querySelector('.react-flow__node[data-id="${id}"]')`;
const plate = (id: string) => `${node(id)}.querySelector(".plate .icon-art text")?.textContent`;
const field = `${node("note")}.querySelector("textarea")`;
const shown = `${node("note")}.textContent.replaceAll("\\u200b", "")`;
const dirty = `!!document.querySelector(".pg-flow .dirty")`;

test("a Note is its text and is written in place; a Display says its last value, a small matrix keeps its rows", {
  skip: missing,
  timeout: 120_000,
}, async () => {
  const tmp = tempDir("note"),
    folder = path.join(tmp, "flows"),
    file = path.join(folder, "note.psf");
  fs.mkdirSync(folder);
  fs.writeFileSync(file, JSON.stringify(FLOW));
  const saved = () => JSON.parse(fs.readFileSync(file, "utf8")).flow.nodes.find((x: { id: string }) => x.id === "note");
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { cmd, run, until, key, mouse, settled, click, errors } = app.page;
  const type = (text: string) => cmd("Input.insertText", { text });
  try {
    await cmd("Page.navigate", { url: app.url("note.psf") });
    await until("the flow", `!!${node("d3")}`, 40_000);
    await key("2", "Digit2", 50, 1); // Alt 2: the Flow
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    await settled();

    // its words and nothing else; one whose text a variable gives has its card, which says which
    assert.equal(await run(shown), TEXT);
    assert.equal(await run(`${node("note")}.querySelectorAll(".block, .plate, label").length`), 0);
    assert.ok(await run(`${node("bound")}.querySelector(".block")?.textContent.includes("why")`));
    const size = `(() => { const r = ${node("note")}.firstElementChild; return [r.offsetWidth, r.scrollHeight - r.clientHeight]; })()`;
    assert.deepEqual(await run(size), [190, 0], "at most 190 px wide, no line cut");

    // Escape: as it was, and no change; the Note keeps the focus, and Enter writes in it
    await mouse(`${node("note")}.firstElementChild`, 2);
    await until("the field", `document.activeElement === ${field}`);
    const behind = `getComputedStyle(${node("note")}.querySelector(".flow-note > div")).visibility`;
    assert.equal(await run(behind), "hidden", "the text under the field");
    await type("Something else");
    assert.equal(await run(`${field}.value`), "Something else");
    await key("Escape", "Escape", 27);
    await until("the field gone", `!${field}`);
    assert.equal(await run(shown), TEXT);
    assert.equal(await run(dirty), false, "nothing changed");
    await key("Enter", "Enter", 13);
    await until("the field, by key", `document.activeElement === ${field}`);
    await key("Escape", "Escape", 27);
    await until("the field gone", `!${field}`);
    await mouse(`document.querySelector(".react-flow__pane")`);
    await mouse(`${node("note")}.firstElementChild`); // selected, it takes Enter as well
    await until("the Note selected", `!!${node("note")}.querySelector(".flow-note.selected")`);
    await key("Enter", "Enter", 13);
    await until("the field, once selected", `document.activeElement === ${field}`);

    // Save while writing holds what is there so far; a press outside keeps the rest
    await type("Start at 0.3 rad.");
    await key("s", "KeyS", 83, 2);
    await waitFor("the file", () => saved().params.text === "Start at 0.3 rad.");
    const enter = { key: "Enter", code: "Enter", windowsVirtualKeyCode: 13 };
    await cmd("Input.dispatchKeyEvent", { type: "keyDown", ...enter, text: "\r" }); // as typed: a line of its own
    await cmd("Input.dispatchKeyEvent", { type: "keyUp", ...enter });
    await type("Then push.");
    await mouse(`document.querySelector(".react-flow__pane")`);
    await until("the field gone", `!${field}`);
    assert.equal(await run(shown), "Start at 0.3 rad.\nThen push.");
    await app.shot("note");

    // a Display says "–" before a run, and then its last value; a matrix by its size
    assert.deepEqual(await run(`[${["d1", "d2", "d3"].map(plate).join()}]`), ["–", "–", "–"]);
    await key(".", "Period", 190, 2);
    await click(".notch-full .key", "Run");
    await until("the run", `document.querySelector('.run-state[data-status="running"]')`);
    await mouse(`${node("note")}.firstElementChild`, 2);
    await settled();
    assert.equal(await run(`!!${field}`), false, "nothing is written during a run");
    await until("the run done", `document.querySelector('.run-state[data-status="done"]')`, 30_000);
    await until("the last values", `${plate("d1")} === "3" && ${plate("d3")} === "ready"`);
    assert.equal(await run(plate("d2")), "2×2");
    const cells = await run(
      `[...document.querySelectorAll('[data-card="d2"] tr')].map((r) => [...r.children].map((c) => c.textContent))`,
    );
    assert.deepEqual(cells, [["1", "0"], ["0.5", "1"]]); // biome-ignore format: a matrix's rows
    await app.shot("display");

    // in a replay, the value of that time
    await openNotch(app.page);
    await run(`document.querySelector('.notch-full [role=slider]').focus()`);
    await key("Home", "Home", 36);
    await until("the first value", `${plate("d1")} === "0"`);
    assert.deepEqual(errors, []);
  } finally {
    await app.stop();
  }
});

test("a Note opens for writing where it stands: its box and its first line stay put", {
  skip: missing,
  timeout: 120_000,
}, async () => {
  const tmp = tempDir("note-place"),
    folder = path.join(tmp, "flows"),
    notes = [
      n("one", "comment", 0, 0, { text: "The pole starts upright." }),
      n("three", "comment", 0, 120, { text: "The pole starts upright.\nPush the cart once.\nRead the angle." }),
    ];
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "note.psf"),
    JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: { nodes: notes, edges: [] } }),
  );
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { cmd, run, until, key, mouse, settled, errors } = app.page;
  try {
    await cmd("Page.navigate", { url: app.url("note.psf") });
    await until("the flow", `!!${node("three")}`, 40_000);
    await key("2", "Digit2", 50, 1); // Alt 2: the Flow
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    await settled();
    for (const { id } of notes) {
      // the box, and what holds the first line: the text, or the field once it is written in (none of it scrolled off)
      const place = `(() => { const box = ${node(id)}.querySelector(".flow-note");
        const words = box.querySelector("textarea") ?? box.firstElementChild;
        return [box.offsetWidth, box.offsetHeight, words.offsetLeft - box.offsetLeft, words.offsetTop - box.offsetTop,
          words.scrollHeight - words.clientHeight]; })()`;
      const before = await run(place);
      await mouse(`${node(id)}.querySelector(".flow-note")`, 2);
      await until("the field", `document.activeElement === ${node(id)}.querySelector("textarea")`);
      assert.deepEqual(await run(place), before, `the Note "${id}" while written`);
      await app.shot(`note-written-${id}`);
      await key("Escape", "Escape", 27);
      await until("the field gone", `!${node(id)}.querySelector("textarea")`);
    }
    assert.deepEqual(errors, []);
  } finally {
    await app.stop();
  }
});
