// End to end: Constant, one block for a number, a matrix, a text and a boolean. A flow and its subsystem file as 0.14
// saved them, with the blocks it took over (Boolean, Text, Matrix), open as Constants, run to the same values and are
// saved in the new form. Quick add has the four names, and a number typed is placed. Its Type changes on its card in one
// step for Undo, its value kept where the new type can read it, its wire with it. SIMPLICIAL_E2E_SHOTS=<dir> saves pictures.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { type App, choose, missing, startApp, tempDir, testEnv, waitFor } from "./harness.ts";

const n = (id: string, type: string, x: number, y: number, params: object = {}) => ({ id, type, params, pos: [x, y] });
const w = (from: string, to: string) => {
  const end = (s: string) => {
    const at = s.lastIndexOf(".");
    return [s.slice(0, at), s.slice(at + 1)];
  };
  return { from: end(from), to: end(to) };
};
/** As the page of 0.14 wrote them: `matrix_constant` with `values`, `text`, `boolean`, and `constant` without a form. */
const PSS = {
  paperboat: 1,
  kind: "subsystem",
  name: "words",
  flow: {
    nodes: [n("t", "text", 0, 0, { value: "ready, steady" }), n("out", "outport", 220, 0, { name: "" })],
    edges: [w("t.y", "out.u")],
  },
};
const OLD = {
  paperboat: 1,
  station: { name: "scratchpad" },
  variables: [{ name: "M", type: "matrix", value: "2 0; 0 3" }],
  flow: {
    nodes: [
      n("num", "constant", 0, 0, { value: 2.5 }),
      n("mat", "matrix_constant", 0, 120, { values: "1 2; 3 4" }),
      n("bound", "matrix_constant", 0, 240, { values: { var: "M" } }),
      n("on", "boolean", 0, 360, { value: true }),
      n("off", "boolean", 0, 480, { value: false }),
      n("det", "determinant", 200, 120),
      n("det2", "determinant", 200, 240),
      n("d1", "display", 420, 0),
      n("d2", "display", 420, 120),
      n("d3", "display", 420, 240),
      n("d4", "display", 420, 360),
      n("d5", "display", 420, 480),
      n("d6", "display", 900, 0),
    ],
    edges: [
      w("num.y", "d1.in"),
      w("mat.y", "det.a"),
      w("det.det", "d2.in"),
      w("bound.y", "det2.a"),
      w("det2.det", "d3.in"),
      w("on.y", "d4.in"),
      w("off.y", "d5.in"),
      w("words/out.outer", "d6.in"),
    ],
    groups: [
      { id: "words", kind: "subsystem", label: "Words", nodes: [], pos: [640, 0], source: { path: "words.pss" } },
    ],
  },
  run: { duration: 0.1 },
};
const node = (id: string) => `document.querySelector('.react-flow__node[data-id="${id}"]')`;
/** What the plate says itself, and its caption. */
const plate = (id: string) =>
  `[...${node(id)}.querySelectorAll(".plate .icon-art text")].map((t) => t.textContent).join(" ")`;
const caption = (id: string) => `${node(id)}.querySelector(".plate-cap")?.textContent.trim()`;
const picked = `document.querySelector(".react-flow__node.selected")?.dataset.id`;
const says = `document.querySelector(".pg-flow .sum")?.textContent ?? ""`;
const dirty = `!!document.querySelector(".pg-flow .dirty")`;

async function opened(name: string, files: Record<string, object>, go: (app: App, folder: string) => Promise<void>) {
  const tmp = tempDir("constant");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  for (const [file, doc] of Object.entries(files)) fs.writeFileSync(path.join(folder, file), JSON.stringify(doc));
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  try {
    const { cmd, until, key, settled, errors } = app.page;
    await cmd("Page.navigate", { url: app.url(name) });
    await until("the flow", `(${says}).startsWith(${JSON.stringify(name)})`, 40_000);
    await key("2", "Digit2", 50, 1); // Alt 2: the Flow
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    await settled();
    await go(app, folder);
    assert.deepEqual(errors, []);
  } finally {
    await app.stop();
  }
}

test("a flow of 0.14 opens with its values, runs the same and is saved in the new form", {
  skip: missing,
  timeout: 120_000,
}, async () => {
  await opened("old.psf", { "old.psf": OLD, "words.pss": PSS }, async ({ page, shot }, folder) => {
    const { run, until, key, click } = page;
    assert.equal(
      await run(`document.querySelectorAll('.react-flow__node [data-state="missing"], .block.missing').length`),
      0,
    );
    assert.deepEqual(await run(`[${["num", "mat", "bound"].map(plate).join()}]`), ["2.5", "1 2 3 4", "M"]);
    assert.deepEqual(await run(`[${["num", "mat", "on", "off"].map(caption).join()}]`), [
      "Constant",
      "Constant",
      "Constanton",
      "Constantoff",
    ]);
    assert.equal(await run(dirty), false, "opening an old flow is no edit");

    await key(".", "Period", 190, 2);
    await click(".notch-full .key", "Run");
    await until("the run done", `document.querySelector('.run-state[data-status="done"]')`, 30_000);
    const shown = (id: string) => `document.querySelector('[data-card="${id}"] output')?.textContent.trim()`; // on the Board
    await until("the Displays", `${shown("d6")} === "ready, steady"`);
    const values = await run<string[]>(`[${["d1", "d2", "d3", "d4", "d5"].map(shown).join()}]`);
    assert.deepEqual(
      values.map((v) => v.replace("−", "-")),
      ["2.5", "-2", "6", "1", "0"],
    );
    await key(".", "Period", 190, 2);
    await shot("constant-old");

    // an edit, and Save: every old block of the flow is a Constant in the file; the subsystem's file is its own
    await page.mouse(`${node("det")}.querySelector(".plate")`);
    await key("ArrowRight", "ArrowRight", 39);
    await until("an edit", dirty);
    await key("s", "KeyS", 83, 2);
    await until("saved", `!(${dirty})`);
    const file = path.join(folder, "old.psf");
    await waitFor("the file", () => !fs.readFileSync(file, "utf8").includes("matrix_constant"));
    const saved = JSON.parse(fs.readFileSync(file, "utf8")).flow.nodes as {
      id: string;
      type: string;
      params: object;
    }[];
    const by = Object.fromEntries(saved.map((x) => [x.id, [x.type, x.params]]));
    assert.deepEqual(
      ["num", "mat", "bound", "on", "off"].map((id) => by[id]),
      [
        ["constant", { value: 2.5 }],
        ["constant", { form: "matrix", value: "1 2; 3 4" }],
        ["constant", { form: "matrix", value: { var: "M" } }],
        ["constant", { form: "boolean", value: true }],
        ["constant", { form: "boolean", value: false }],
      ],
    );
    assert.equal(JSON.parse(fs.readFileSync(path.join(folder, "words.pss"), "utf8")).flow.nodes[0].type, "text");
  });
});

const NEW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      n("c", "constant", 260, 0, { value: 5 }),
      n("d", "display", 480, 0),
      n("far", "clock", 0, 300),
      n("wide", "display", 760, 420),
    ],
    edges: [w("c.y", "d.in")],
  },
  run: { duration: 0.1 },
};

test("quick add's four names and a number typed; the Type changed on the card, in one step for Undo", {
  skip: missing,
  timeout: 120_000,
}, async () => {
  await opened("new.psf", { "new.psf": NEW }, async (app, folder) => {
    const { page } = app;
    const { cmd, run, until, key, mouse, settled, still, click } = page;
    const rows = `[...document.querySelectorAll(".search-row")].map((r) => r.textContent)`;
    /** Quick add with the pointer at a place of the canvas; the row that is first, then Enter. */
    const add = async (typed: string, dx: number, dy: number, first: RegExp) => {
      const [x, y] = (await still(node("far")))!;
      await cmd("Input.dispatchMouseEvent", { type: "mouseMoved", x: x + dx, y: y + dy });
      await key("/", "Slash", 191);
      await until("quick add", `document.querySelector(".search input")`);
      await cmd("Input.insertText", { text: typed });
      await until(`the rows for ${typed}`, `${rows}.length && ${rows}[0].match(${first})`);
      await settled();
      await app.shot(`constant-add-${typed}`);
      await key("Enter", "Enter", 13);
      await until("the block", `!document.querySelector(".search") && ${picked}`);
      await settled();
      return run<string>(picked);
    };
    // a number is its own row first, whatever other names have its digits (3D view, Atan2)
    await key("/", "Slash", 191);
    await until("quick add", `document.querySelector(".search input")`);
    for (const typed of ["3", "3.5", "2", "0.2", "5", "12"]) {
      await run(`document.querySelector(".search input").select()`);
      await cmd("Input.insertText", { text: typed });
      await until(`${typed} first`, `${rows}[0]?.startsWith("Number ${typed}Constant")`);
      assert.equal(await run(`document.querySelector(".search-row").getAttribute("aria-selected")`), "true");
      assert.equal(await run(`${rows}.filter((r) => r.startsWith("Number")).length`), 1);
    }
    await app.shot("constant-number-first");
    await key("Escape", "Escape", 27);
    await until("quick add gone", `!document.querySelector(".search")`);
    const matrix = await add("matrix", 120, 0, /Matrix.*Constant/);
    const text = await add("text", 240, 0, /Text.*Constant/);
    const five = await add("-9.80665", 360, 0, /Number −9\.80665.*Constant/);
    const three = await add("3.5", 480, 0, /Number 3\.5.*Constant/);
    assert.equal(await run(plate(three)), "3.5");
    assert.deepEqual(await run(`[${[matrix, text, five].map(plate).join()}]`), ["1 0 0 1", "“hello”", "−9.807"]);
    assert.equal(await run(caption(five)), "Constant−9.80665", "the caption says what the plate had to shorten");

    // number to text: the value and the wire stay, the field is a text's; Undo takes the two back at once
    const wires = `document.querySelectorAll(".react-flow__edge").length`;
    const field = `${node("c")}.querySelector('[aria-label="value"]')`;
    await mouse(`${node("c")}.querySelector(".plate")`, 2);
    await until("the card", field);
    const labels = `[...${node("c")}.querySelectorAll(".param-label")].map((l) => l.textContent.trim())`;
    assert.deepEqual(await run(labels), ["type", "value"]);
    await choose(page, "type", "text", node("c"));
    await until("a text's field", `${field}?.tagName === "TEXTAREA" && ${field}.value === "5"`);
    assert.equal(await run(wires), 1);
    await choose(page, "type", "matrix", node("c"));
    const cell = `${node("c")}.querySelector('[aria-label="value, row 1, column 1"]')`;
    await until("a matrix's cells", cell);
    assert.equal(await run(`${cell}.value`), "5");
    await app.shot("constant-card");
    await key("Escape", "Escape", 27);
    await click(".react-flow__pane");
    await settled();
    await key("z", "KeyZ", 90, 2);
    await until("the text again", `${plate("c")} === "“5”"`);
    await key("z", "KeyZ", 90, 2);
    await until("the number again", `${plate("c")} === "5"`);
    assert.equal(await run(wires), 1);

    // copied and pasted, saved and opened again: each kind as it was
    await mouse(`${node(matrix)}.querySelector(".plate")`);
    await key("c", "KeyC", 67, 2);
    await key("v", "KeyV", 86, 2);
    await until("the copy", `${picked} && ${picked} !== ${JSON.stringify(matrix)}`);
    const copy = await run<string>(picked);
    assert.equal(await run(plate(copy)), "1 0 0 1");
    await key("s", "KeyS", 83, 2);
    await until("saved", `!(${dirty})`);
    const saved = JSON.parse(fs.readFileSync(path.join(folder, "new.psf"), "utf8")).flow.nodes as {
      id: string;
      params: object;
    }[];
    const params = Object.fromEntries(saved.map((x) => [x.id, x.params]));
    assert.deepEqual(
      ["c", matrix, copy, text, five].map((id) => params[id]),
      [
        { value: 5 },
        { form: "matrix", value: "1 0; 0 1" },
        { form: "matrix", value: "1 0; 0 1" },
        { form: "text", value: "hello" },
        { form: "number", value: -9.80665 },
      ],
    );
    await cmd("Page.navigate", { url: app.url("new.psf") });
    await until("the flow again", `(${says}).startsWith("new.psf")`, 40_000);
    await until("its values", `${plate(text)} === "“hello”" && ${plate("c")} === "5"`);

    // a row of another length: its line under the field, the rows counted from 1; gone once it reads again
    await mouse(`${node(matrix)}.querySelector(".plate")`, 2);
    const its = (what: string) => `${node(matrix)}.querySelector('${what}')`;
    await until("the matrix's card", its('[aria-label="value"]'));
    const typed = async (rows: string) => {
      await run(`${its('[aria-label="value"]')}.focus(), ${its('[aria-label="value"]')}.select()`);
      await cmd("Input.insertText", { text: rows });
      await key("Enter", "Enter", 13);
    };
    await typed("1 2; 3");
    await until(
      "what is wrong with it",
      `${its('[role="alert"]')}?.textContent === "value: row 2 has 1 column, expected 2"`,
    );
    await app.shot("constant-ragged");
    await typed("1 2; 3 4");
    await until("no line", `!${its('[role="alert"]')}`);
  });
});
