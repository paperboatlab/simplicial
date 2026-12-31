// End to end: a param bound to a variable, on a block's card, on a subsystem's and on a station object's. A click on the name opens what it
// is bound to: Unbind keeps the value the variable has now (a choice, a switch, a text, a subsystem's own parameter), in one
// step to undo, or puts the param's default when there is none; Show opens the Variables card with the variable's row in view, picked, as
// its name in Ctrl K does. In a subsystem Show leads to the subsystem whose parameter it is.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { choose, missing, type Page, startApp, tempDir, testEnv } from "./harness.ts";
import { HOST, skip as noStation, STATION_SOURCE } from "./stationFixture.ts";

const CTRL = 2;
const node = (id: string, type: string, x: number, y: number, params = {}) => ({ id, type, params, pos: [x, y] });
const save = (file: string, flow: object) => fs.writeFileSync(file, `${JSON.stringify({ paperboat: 1, ...flow })}\n`);

/** A card's parts, by its node: its rows' fields and names, and the line under its head. */
const card = (id: string) => {
  const at = `.react-flow__node[data-id="${id}"]`;
  const row = (param: string) =>
    `[...document.querySelectorAll('${at} .param-label')].find((l) => l.textContent.trim() === ${JSON.stringify(param)})?.nextElementSibling`;
  return {
    at: `document.querySelector('${at}')`,
    plate: `document.querySelector('${at} .plate')`,
    name: (param: string) => `${row(param)}?.querySelector(".param-bound")`,
    /** What a row's field holds: a choice's value, a switch, a text. */
    holds: (param: string) =>
      `(() => { const f = ${row(param)}?.querySelector("[data-value], [role=switch], input"); return f?.dataset.value ?? (f?.role === "switch" ? f.ariaChecked : f?.value); })()`,
    line: `document.querySelector('${at} .binding')`,
    key: (name: string) =>
      `[...document.querySelectorAll('${at} .binding button')].find((b) => b.textContent.trim() === ${JSON.stringify(name)})`,
  };
};
/** The variables' rows that are picked, and whether the first of them is in view. */
const PICKED = `(() => {
  const rows = [...document.querySelectorAll(".var-row.on")], list = document.querySelector(".var-list").getBoundingClientRect();
  const r = rows[0]?.getBoundingClientRect();
  return { names: rows.map((x) => x.querySelector(".var-row-name b").textContent), seen: !!r && r.top >= list.top && r.bottom <= list.bottom };
})()`;
const CARD = `document.querySelector('.main > .panel[aria-label="Variables"]')`;

/** The Variables card shows `name`, picked and in view; a click elsewhere ends the pick. */
async function shows(page: Page, name: string, elsewhere = ".vfoot") {
  await page.until(`${name} picked in the Variables card`, `${PICKED}.names.join() === ${JSON.stringify(name)}`);
  await page.settled();
  assert.deepEqual(await page.run(PICKED), { names: [name], seen: true });
  assert.equal(await page.run(`${CARD}.classList.contains("hidden")`), false, "the card is open");
  assert.equal(await page.run(`document.scrollingElement.scrollLeft + document.querySelector(".main").scrollLeft`), 0);
  await page.mouse(`document.querySelector(${JSON.stringify(elsewhere)})`);
  await page.until("the pick gone with the next click", `!document.querySelector(".var-row.on")`);
}

test("Unbind keeps the variable's value and Show leads to it, on a block's card", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("binding");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  const file = path.join(folder, "bound.psf");
  save(file, {
    station: { name: "scratchpad" },
    // more variables than the card has room for: those of the test come last
    variables: [
      ...Array.from({ length: 30 }, (_, i) => ({ name: `spare_${i}`, type: "number", value: i })),
      { name: "scheme", type: "enum", value: "back_calc", options: ["none", "clamp", "back_calc"] },
      { name: "held", type: "boolean", value: true },
      { name: "top", type: "text", value: "400" },
    ],
    flow: {
      nodes: [
        node("pid", "pid", 0, 0, { anti_windup: { var: "scheme" } }),
        node("sum", "integrator", 0, 160, { limit: { var: "held" } }),
        node("tf", "transfer_fn", 0, 320, { num: { var: "top" } }),
        node("lost", "pid", 220, 320, { anti_windup: { var: "removed" } }),
        node("inside", "pid", 300, 40, { anti_windup: { var: "mode" } }),
      ],
      edges: [],
      groups: [
        {
          id: "ctl",
          kind: "subsystem",
          label: "Controller",
          nodes: ["inside"],
          pos: [260, 0],
          mask: [{ name: "mode", type: "enum", value: "clamp", options: ["none", "clamp", "back_calc"] }],
          values: { mode: "none" },
        },
      ],
    },
  });
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { page } = app;
  try {
    const { cmd, run, until, mouse, still, key, settled } = page;
    await cmd("Page.navigate", { url: app.url("bound.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("bound.psf")`, 40_000);
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    const fit = `[...document.querySelectorAll(".pg-flow button")].find((b) => /fit/i.test(b.getAttribute("aria-label") ?? b.title))`;
    await mouse(fit);
    await still(`document.querySelector(".pg-flow .react-flow__node")`);
    const open = async (id: string, param: string) => {
      const c = card(id);
      await mouse(c.plate, 2);
      await until(`${id}'s ${param}, bound`, c.name(param));
      await settled(); // the canvas may still be gliding after Fit
      await mouse(c.name(param));
      await until(`what ${param} is bound to`, c.line);
      return c;
    };

    // each kind keeps its variable's value, not the block's default (clamp, off, 1)
    for (const [id, param, kept] of [
      ["pid", "anti_windup", "back_calc"],
      ["sum", "limit", "true"],
      ["tf", "num", "400"],
    ]) {
      const c = await open(id, param);
      await mouse(c.key("Unbind"));
      await until(`${param} no longer bound`, `!${c.name(param)} && !${c.line}`);
      assert.equal(await run(c.holds(param)), kept, `${param} after Unbind`);
      await key("Escape", "Escape", 27);
      await until("the card closed", `!${c.name(param)} && !(${c.holds(param)})`);
    }

    // a step each: undone one at a time, the last first
    const bound = async (id: string, param: string) => {
      const c = card(id);
      await mouse(c.plate, 2);
      await until(`${id}'s card`, `document.querySelector('.react-flow__node[data-id="${id}"] .param-label')`);
      const is = await run<boolean>(`!!(${c.name(param)})`);
      await key("Escape", "Escape", 27);
      await settled();
      return is;
    };
    await run(`document.activeElement?.blur()`);
    await key("z", "KeyZ", 90, CTRL);
    assert.deepEqual([await bound("tf", "num"), await bound("sum", "limit")], [true, false], "one step undone");
    await key("z", "KeyZ", 90, CTRL | 8);
    assert.equal(await bound("tf", "num"), false, "and done again");

    // no such variable: it says so, and there's nothing to show
    const lost = await open("lost", "anti_windup");
    assert.equal(await run(`${lost.line}.firstElementChild.textContent`), "anti_windup = removed (none now)");
    assert.deepEqual(
      await run(
        `[...${lost.line}.querySelectorAll("button")].map((b) => [b.textContent, b.disabled, b.parentElement.title])`,
      ),
      [
        ["Show", true, "There's no variable removed"],
        ["Unbind", false, "Puts the default: clamp"],
      ],
    );
    await key("Escape", "Escape", 27);

    await key("s", "KeyS", 83, CTRL);
    // a name that stands for nothing keeps the flow from being saved: the block goes first
    await until(
      "the refusal",
      `[...document.querySelectorAll(".toast")].some((t) => t.textContent.includes("removed"))`,
    );

    // in a subsystem: its own parameter's value; Show leads to the subsystem, on the level above
    // the view glides there; a card opened on the way can lie under the map
    const middle = (id: string) => `(() => {
      const [a, b] = [${card(id).at}, document.querySelector(".pg-flow .react-flow")].map((e) => e?.getBoundingClientRect());
      return a && b && Math.hypot(a.x + a.width / 2 - b.x - b.width / 2, a.y + a.height / 2 - b.y - b.height / 2) < 1;
    })()`;
    const enter = async () => {
      await mouse(
        `[...document.querySelectorAll('.react-flow__node[data-id="ctl"] .key')].find((k) => k.textContent.trim() === "open")`,
      );
      await until("the subsystem's inside, in the middle", middle("inside"));
    };
    await enter();
    const inside = await open("inside", "anti_windup");
    await mouse(inside.key("Show"));
    await until("the subsystem, picked", `document.querySelector('.react-flow__node.selected[data-id="ctl"]')`);
    assert.equal(await run(`document.querySelectorAll(".var-row.on").length`), 0, "it is no variable of the flow");
    await until("the subsystem in view", middle("ctl"));
    await enter();
    await open("inside", "anti_windup");
    await mouse(inside.key("Unbind"));
    await until("no longer bound", `!${inside.name("anti_windup")}`);
    assert.equal(
      await run(inside.holds("anti_windup")),
      "none",
      "the subsystem's value, not its default nor the block's",
    );
    await key("Escape", "Escape", 27);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

// paperboat-ui#1033: at an interface scale a browser tab zooms the page, and the screen's pixels are not scrollTop's
test("at 75 and 125 % Show still brings the variable's row into view", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  for (const scale of [0.75, 1.25]) {
    const tmp = tempDir("binding-scale");
    const folder = path.join(tmp, "flows");
    fs.mkdirSync(folder);
    save(path.join(folder, "bound.psf"), {
      station: { name: "scratchpad" },
      // far more variables than the card has room for, at either scale; `top` far down, with more after it, so that a
      // list scrolled too far or not far enough leaves it outside and the list's end can't put it back
      variables: [
        ...Array.from({ length: 100 }, (_, i) => ({ name: `spare_${i}`, type: "number", value: i })),
        { name: "top", type: "text", value: "400" },
        ...Array.from({ length: 40 }, (_, i) => ({ name: `later_${i}`, type: "number", value: i })),
      ],
      flow: { nodes: [node("tf", "transfer_fn", 0, 0, { num: { var: "top" } })], edges: [] },
    });
    const app = await startApp(tmp, { folder, env: testEnv(tmp) });
    const { page } = app;
    try {
      const { cmd, until, mouse, settled } = page;
      await cmd("Page.navigate", { url: app.url("bound.psf") });
      await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40_000);
      // the zoom of a browser tab, set as the kit's applyScale sets it: the setting itself is read through the CLI,
      // which a test stands in for
      await page.run(
        `(document.documentElement.style.zoom = "${scale}", document.documentElement.style.setProperty("--page-zoom", "${scale}"), true)`,
      );
      const c = card("tf");
      await settled();
      await mouse(c.plate, 2);
      await until("num, bound", c.name("num"));
      await settled();
      await mouse(c.name("num"));
      await until("what num is bound to", c.line);
      await mouse(c.key("Show"));
      await shows(page, "top", ".pg-flow .react-flow");
      assert.deepEqual(page.errors, []);
    } finally {
      await app.stop();
    }
  }
});

test("a name that a choice, a switch and a formula use is a new variable's to take, and Unbind puts the default till then", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("binding-new");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  save(path.join(folder, "bound.psf"), {
    station: { name: "scratchpad" },
    flow: {
      nodes: [
        node("sum", "integrator", 0, 160, { limit: { var: "held" } }), // first, so a run speaks of it first
        node("pid", "pid", 0, 0, { anti_windup: { var: "scheme" } }),
        node("gate", "integrator", 0, 320, { limit: { expr: "kq > 2" } }),
        node("stuck", "pid", 220, 0, { anti_windup: { expr: "2 * kq" } }),
      ],
      edges: [],
    },
    run: { duration: 0.05 },
  });
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { page } = app;
  try {
    const { cmd, run, until, mouse, still, key, settled, click } = page;
    await cmd("Page.navigate", { url: app.url("bound.psf") });
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40_000);
    await mouse(
      `[...document.querySelectorAll(".pg-flow button")].find((b) => /fit/i.test(b.getAttribute("aria-label") ?? b.title))`,
    );
    await still(`document.querySelector(".pg-flow .react-flow__node")`);
    const undo = async (redo = false) => {
      await run(`document.activeElement?.blur()`);
      await key("z", "KeyZ", 90, redo ? CTRL | 8 : CTRL);
      await settled();
    };
    /** `look` at a param on its block's card, open for it and closed again. */
    const on = async <T>(id: string, param: string, look: (c: ReturnType<typeof card>) => Promise<T>) => {
      const c = card(id);
      await mouse(c.plate, 2);
      await until(`${id}'s card`, `document.querySelector('.react-flow__node[data-id="${id}"] .param-label')`);
      const seen = await look(c);
      await key("Escape", "Escape", 27);
      await until("the card closed", `!${c.name(param)} && !(${c.holds(param)})`);
      return seen;
    };

    // no value to keep: the default goes there, and it says which
    const params = [
      ["pid", "anti_windup", "clamp", "clamp"],
      ["sum", "limit", "off", "false"],
      ["gate", "limit", "off", "false"],
      ["stuck", "anti_windup", "clamp", "clamp"],
    ];
    for (const [id, param, said, holds] of params)
      await on(id, param, async (c) => {
        await mouse(c.name(param));
        await until(`what ${param} is bound to`, c.line);
        assert.equal(await run(`${c.key("Unbind")}.parentElement.title`), `Puts the default: ${said}`);
        await mouse(c.key("Unbind"));
        await until(`${param} no longer bound`, `!${c.name(param)} && !${c.line}`);
        assert.equal(await run(c.holds(param)), holds, `${id}'s ${param} after Unbind`);
      });
    for (const [id, param] of params.toReversed()) {
      await undo();
      assert.ok(await on(id, param, (c) => run(`!!(${c.name(param)})`)), `${id}'s ${param} bound again, in one step`);
    }

    const field = (n: number) => `document.querySelectorAll(".vedit input")[${n}]`;
    const fill = async (n: number, text: string) => {
      await mouse(field(n));
      await run(`${field(n)}.select()`);
      await cmd("Input.insertText", { text });
      assert.equal(await run(`document.querySelector(".vedit .field-error")?.textContent`), undefined);
      await key("Enter", "Enter", 13);
    };
    const names = `[...document.querySelectorAll(".var-row-name b")].map((b) => b.textContent)`;
    const rows = () => run<string>(`${names}.join()`);
    const add = async (name: string) => {
      await click(`.panel[aria-label="Variables"] button`, "Variable");
      await until("a new variable", `${field(0)}?.value === "x"`);
      await fill(0, name);
      await until(`the variable ${name}`, `${names}.includes("${name}")`);
    };
    /** What a param's row says its variable has now. */
    const has = (id: string, param: string) =>
      on(id, param, (c) => run<string>(`${c.name(param)}.nextElementSibling?.textContent ?? ""`));

    const openRow = async (name: string) => {
      if (!(await run(`${field(0)}?.value === "${name}"`)))
        await mouse(
          `[...document.querySelectorAll(".var-row-head")].find((h) => h.querySelector("b").textContent === "${name}")`,
        );
      await until(`${name}'s fields`, `${field(0)}?.value === "${name}"`);
    };

    // the switch: a number first, which it can't take, and the block says so as ever
    await add("held");
    await click(".notch-full .key", "Run");
    await until(
      "the block failed",
      `document.querySelector('.react-flow__node[data-id="sum"] .plate-cap').textContent.startsWith("failed")`,
    );
    await openRow("held");
    await choose(page, "Type", "boolean");
    const held = `document.querySelector('.vedit [role=switch][aria-label^="held"]')`;
    await until("a switch for its value", held);
    await mouse(held);
    assert.equal(await has("sum", "limit"), "true");
    // its value, its type, its name and the variable itself: a step each, back and forth
    for (const [left, says] of [
      ["held", "false"],
      ["held", "0"],
      ["x", ""],
      ["", ""],
    ]) {
      await undo();
      assert.deepEqual([await rows(), await has("sum", "limit")], [left, says]);
    }
    for (let i = 0; i < 4; i++) await undo(true);
    assert.deepEqual([await rows(), await has("sum", "limit")], ["held", "true"]);

    // the choice, with the values it has
    await add("scheme");
    await choose(page, "Type", "enum");
    await fill(1, "none, clamp, back_calc");
    await choose(page, "scheme value", "back_calc");
    assert.equal(await has("pid", "anti_windup"), "back_calc");

    // the formulas: the switch takes a number's, a choice takes none and is unbound
    await add("kq");
    await fill(1, "3");
    await on("stuck", "anti_windup", async (c) => {
      await mouse(c.name("anti_windup"));
      await until("its formula", c.line);
      await mouse(c.key("Unbind"));
      await until("no longer bound", `!${c.name("anti_windup")}`);
    });
    await click(".notch-full .key", "Run");
    await until("the run done", `document.querySelector('.run-state[data-status="done"]')`, 30_000);
    await app.shot("binding-new");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

test("a click on the variable of a subsystem's own parameter opens the same line on its card", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("binding-subsystem");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  save(path.join(folder, "bound.psf"), {
    station: { name: "scratchpad" },
    variables: [
      ...Array.from({ length: 30 }, (_, i) => ({ name: `spare_${i}`, type: "number", value: i })),
      { name: "scheme", type: "enum", value: "back_calc", options: ["none", "clamp", "back_calc"] },
      { name: "held", type: "boolean", value: true },
    ],
    flow: {
      nodes: [node("inside", "pid", 300, 40)],
      edges: [],
      groups: [
        {
          id: "ctl",
          kind: "subsystem",
          label: "Controller",
          nodes: ["inside"],
          pos: [0, 0],
          mask: [
            {
              name: "mode",
              label: "Anti-windup",
              type: "enum",
              value: "clamp",
              options: ["none", "clamp", "back_calc"],
            },
            { name: "limit", type: "boolean", value: false },
            { name: "start", type: "boolean", expr: "2 > 1" },
          ],
          values: { mode: { var: "scheme" }, limit: { var: "held" }, start: { var: "removed" } },
        },
      ],
    },
  });
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { page } = app;
  try {
    const { cmd, run, until, mouse, still, key } = page;
    await cmd("Page.navigate", { url: app.url("bound.psf") });
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40_000);
    const ctl = card("ctl");
    await still(ctl.at);
    // what the variable has now, beside its name
    assert.equal(await run(`${ctl.name("Anti-windup")}.nextElementSibling.textContent`), "back_calc");
    const open = async (param: string, name: string) => {
      await mouse(ctl.name(param));
      await until(`what ${param} is bound to`, ctl.line);
      assert.equal(await run(`${ctl.line}.firstElementChild.textContent`), `${param} = ${name}`);
    };
    await open("Anti-windup", "scheme");
    await mouse(ctl.key("Show"));
    await shows(page, "scheme");

    // each keeps its variable's value, not the parameter's default (clamp, off), in a step of its own
    for (const [param, name, kept] of [
      ["Anti-windup", "scheme", "back_calc"],
      ["limit", "held", "true"],
    ]) {
      if (await run(`!(${ctl.line})`)) await open(param, name);
      await mouse(ctl.key("Unbind"));
      await until(`${param} no longer bound`, `!${ctl.name(param)} && !${ctl.line}`);
      assert.equal(await run(ctl.holds(param)), kept, `${param} after Unbind`);
    }
    await run(`document.activeElement?.blur()`);
    await key("z", "KeyZ", 90, CTRL);
    await until("the last one bound again", ctl.name("limit"));
    assert.equal(await run(`!!(${ctl.name("Anti-windup")})`), false, "and only that one");

    // one bound to nothing gets the parameter's default, a formula here
    await open("start", "removed (none now)");
    assert.equal(await run(`${ctl.key("Unbind")}.parentElement.title`), "Puts the default: ƒ 2 > 1");
    await mouse(ctl.key("Unbind"));
    await until("the formula in its place", `${ctl.name("start")}?.textContent.includes("2 > 1")`);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

test("Show, and a variable's name in Ctrl K, open the Variables card on the variable's row", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("show-var");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  save(path.join(folder, "bound.psf"), {
    station: { name: "scratchpad" },
    variables: [
      { name: "first_one", type: "number", value: 1 },
      ...Array.from({ length: 40 }, (_, i) => ({ name: `spare_${i}`, type: "number", value: i })),
      { name: "scheme", type: "enum", value: "back_calc", options: ["none", "clamp", "back_calc"] },
    ],
    flow: { nodes: [node("pid", "pid", 0, 0, { anti_windup: { var: "scheme" } })], edges: [] },
  });
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { page } = app;
  try {
    const { cmd, run, until, mouse, key, settled } = page;
    await cmd("Page.navigate", { url: app.url("bound.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("bound.psf")`, 40_000);
    await until("the variables", `document.querySelectorAll(".var-row").length === 42`);
    const hide = async () => {
      await run(`document.activeElement?.blur()`);
      await key("b", "KeyB", 66, CTRL | 1);
      await until("the card hidden", `${CARD}.classList.contains("hidden")`);
      await settled();
    };
    const show = async () => {
      const c = card("pid");
      if (!(await run(`!!(${c.name("anti_windup")})`))) await mouse(c.plate, 2);
      await until("the param, bound", c.name("anti_windup"));
      if (!(await run(`!!(${c.line})`))) await mouse(c.name("anti_windup"));
      await until("what it is bound to", c.line);
      await mouse(c.key("Show"));
    };
    await settled();
    await show(); // the card open, its row below the others
    await app.shot("binding-show");
    await shows(page, "scheme");
    await hide();
    await show();
    await shows(page, "scheme");

    // from Ctrl K, with Enter and with a click, up again as well
    const search = async (typed: string) => {
      await run(`document.activeElement?.blur()`);
      await key("k", "KeyK", 75, CTRL);
      await until("the search", `document.querySelector(".search input")`);
      await cmd("Input.insertText", { text: typed });
      await until(
        `${typed}'s row`,
        `[...document.querySelectorAll(".search-row")].some((r) => r.children[1].firstChild.textContent === ${JSON.stringify(typed)})`,
      );
      await settled();
    };
    await hide();
    await search("first_one");
    await key("Enter", "Enter", 13);
    await shows(page, "first_one");
    await search("spare_39");
    await mouse(
      `[...document.querySelectorAll(".search-row")].find((r) => r.children[1].firstChild.textContent === "spare_39")`,
    );
    await shows(page, "spare_39");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

test("on the Station page a variable's name opens the same: Show leads to it, Unbind keeps its value", {
  skip: noStation,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("station-binding");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  save(path.join(folder, "rig.psf"), {
    station: { name: "tiny" },
    overrides: { objects: { "tiny-1": { props: { mesh: { var: "part" } } } } },
    variables: [
      ...Array.from({ length: 40 }, (_, i) => ({ name: `spare_${i}`, type: "number", value: i })),
      { name: "part", type: "text", value: "part.stl" },
    ],
    flow: { nodes: [node("tiny-1", "tiny", 0, 0)], edges: [] },
  });
  const app = await startApp(tmp, { folder, env: testEnv(tmp), station: { bin: HOST } });
  const { page } = app;
  try {
    const { cmd, run, until, mouse, key, settled } = page;
    await cmd("Page.navigate", { url: app.url("rig.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("rig.psf")`, 40_000);
    await until("the variables", `document.querySelectorAll(".var-row").length === 41`);
    await key("1", "Digit1", 49, 1); // Alt 1: the Station
    await settled(); // slid in
    const view = async (name: string) => {
      const b = `[...document.querySelectorAll(".pg-station .seg button")].find((b) => b.textContent.trim() === "${name}")`;
      await mouse(b);
      await until(`the ${name} view`, `${b}.ariaChecked === "true"`);
    };
    await view("Graph");
    const graph = `document.querySelector('.pg-station .react-flow__node[data-id="tiny-1"]')`;
    await until("the object's card", graph);
    await settled();

    // its card on the graph, then the properties over the 3D view
    const on = (root: string) => ({
      name: `document.querySelector('.pg-station ${root} .param-bound')`,
      text: `document.querySelector('.pg-station ${root} input[aria-label="mesh"]')?.value`,
      key: (name: string) =>
        `[...document.querySelectorAll('.pg-station ${root} .binding button')].find((b) => b.textContent.trim() === "${name}")`,
    });
    const show = async (at: ReturnType<typeof on>) => {
      await mouse(at.name);
      await until("what mesh is bound to", at.key("Show"));
      await mouse(at.key("Show"));
      await shows(page, "part");
    };
    await show(on(".react-flow__node"));
    await mouse(`${graph}.querySelector(".block-name")`); // picks it for the 3D view too
    await view("3D");
    const props = on(".fprops");
    await until("its properties", props.name);
    await show(props);
    await app.shot("binding-station");
    await mouse(props.key("Unbind"));
    await until("no longer bound", `!${props.name}`);
    assert.equal(await run(props.text), "part.stl", "the variable's value, not the property's default");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

test("on the Station page Unbind leaves a formula that it can't keep the value of, and says why", {
  skip: noStation,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("station-formula");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  save(path.join(folder, "rig.psf"), {
    station: { name: "tiny" },
    overrides: { objects: { "tiny-1": { props: { held: { expr: "kq > 2" } } } } },
    variables: [{ name: "kq", type: "number", value: 5 }],
    flow: { nodes: [node("tiny-1", "tiny", 0, 0)], edges: [] },
  });
  const app = await startApp(tmp, { folder, env: testEnv(tmp), station: { bin: HOST } });
  const { page } = app;
  try {
    const { cmd, run, until, mouse, key, settled } = page;
    await cmd("Page.navigate", { url: app.url("rig.psf") });
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40_000);
    await key("1", "Digit1", 49, 1); // Alt 1: the Station
    await settled();
    await mouse(
      `[...document.querySelectorAll(".pg-station .seg button")].find((b) => b.textContent.trim() === "Graph")`,
    );
    const at = `.pg-station .react-flow__node[data-id="tiny-1"]`;
    const bound = `document.querySelector('${at} .param-bound')`;
    await until("the formula on the object", bound);
    await settled();
    await mouse(bound);
    const unbind = `[...document.querySelectorAll('${at} .binding button')].find((b) => b.textContent.trim() === "Unbind")`;
    await until("its line", unbind);
    assert.deepEqual(
      await run(`[${unbind}.disabled || ${unbind}.ariaDisabled === "true", ${unbind}.parentElement.title]`),
      [true, "Its formula would be lost: a change on the Station page can't be undone"],
    );
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

test("a rename reaches the station objects, Ctrl Z takes it back, and what one uses stays", {
  skip: noStation,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("station-rename");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  // a station that binds k to a variable of its own
  const descriptor = path.join(tmp, "descriptor.toml");
  const own = '\n[[variables]]\nname = "gain"\ntype = "number"\nvalue = 1.0\n';
  const source = fs.readFileSync(path.join(STATION_SOURCE, "descriptor.toml"), "utf8");
  fs.writeFileSync(descriptor, source.replace("props = { k = 1.0 }", 'props = { k = { var = "gain" } }') + own);
  // and a flow that binds mesh to a name no variable has, and keeps the changes to an object the station hasn't got
  const file = path.join(folder, "rig.psf");
  save(file, {
    station: { name: "tiny" },
    overrides: {
      objects: {
        "tiny-1": { props: { mesh: { var: "part" } } },
        gone: { props: { k: { expr: "2 * gain" }, mesh: { var: "part" }, mass: { var: "spare" } } },
      },
    },
    flow: { nodes: [node("tiny-1", "tiny", 0, 0)], edges: [] },
  });
  const station = { bin: HOST, args: ["--descriptor", descriptor] };
  const app = await startApp(tmp, { folder, env: testEnv(tmp), station });
  const { page } = app;
  try {
    const { cmd, run, until, mouse, key, settled, click } = page;
    // what the station refuses, as it says it
    await cmd("Page.addScriptToEvaluateOnNewDocument", {
      source: `window.__refused = []; window.WebSocket = class extends WebSocket {
        constructor(...a) {
          super(...a);
          if (!this.url.includes("localhost:${app.station}")) return; // the page's other sockets aren't JSON
          this.addEventListener("message", (e) => {
            if (typeof e.data !== "string") return;
            const m = JSON.parse(e.data);
            if (m.error || String(m.text ?? "").startsWith("invalid ")) window.__refused.push(m.error ?? m.text);
          });
        }
      };`,
    });
    await cmd("Page.navigate", { url: app.url("rig.psf") });
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40_000);
    await key("1", "Digit1", 49, 1); // Alt 1: the Station
    await settled();
    await mouse(
      `[...document.querySelectorAll(".pg-station .seg button")].find((b) => b.textContent.trim() === "Graph")`,
    );
    const object = `document.querySelector('.pg-station .react-flow__node[data-id="tiny-1"]')`;
    await until("the object's card", object);
    await key("2", "Digit2", 50, 1); // back to the Flow, where Undo is
    await settled();

    /** What the object's properties are bound to, and the variables there are. */
    // a number shows its variable's name in its field, a text on a key beside it
    const k = `${object}.querySelector('input[aria-label="k"]')?.value`;
    const mesh = `${object}.querySelector(".param-bound")?.textContent`;
    const look = `[[${k}, ${mesh}].join(), [...document.querySelectorAll(".var-row-name b")].map((b) => b.textContent).join()]`;
    const is = async (bound: string, variables: string) => {
      const want = JSON.stringify([bound, variables]);
      await until(`${bound} of ${variables}`, `JSON.stringify(${look}) === ${JSON.stringify(want)}`);
      await settled();
    };
    const refused = () => run<string[]>(`window.__refused.splice(0)`);
    const field = (i: number) => `document.querySelectorAll(".vedit input")[${i}]`;
    const fill = async (i: number, text: string) => {
      await mouse(field(i));
      await run(`${field(i)}.select()`);
      await cmd("Input.insertText", { text });
      await key("Enter", "Enter", 13);
      await settled();
    };
    const openRow = async (name: string) => {
      if (!(await run(`${field(0)}?.value === "${name}"`)))
        await mouse(
          `[...document.querySelectorAll(".var-row-head")].find((h) => h.querySelector("b").textContent === "${name}")`,
        );
      await until(`${name}'s fields`, `${field(0)}?.value === "${name}"`);
    };
    const rename = async (from: string, to: string) => {
      await openRow(from);
      await fill(0, to);
    };
    const undo = async (redo = false) => {
      await run(`document.activeElement?.blur()`);
      await key("z", "KeyZ", 90, redo ? CTRL | 8 : CTRL);
      await settled();
    };

    await is("gain,part", "gain"); // mesh is bound to a name that no variable has
    assert.match((await refused()).join(), /unknown variable "part"/);
    // a new variable takes the name the property uses: the station, which refused it, takes it now
    await click(`.panel[aria-label="Variables"] .key`, "Variable");
    await rename("x", "part");
    await openRow("part");
    await choose(page, "Type", "text");
    await is("gain,part", "gain,part");
    await openRow("part");
    await fill(1, "part.stl");
    await refused(); // what it said while the new variable was still a number

    /** Save, and what the file then says of the objects: the kept changes show nowhere else. */
    const onSave = async () => {
      await run(`document.activeElement?.blur()`);
      await key("s", "KeyS", 83, CTRL);
      await until("saved", `!document.title.startsWith("● ")`);
      return JSON.parse(fs.readFileSync(file, "utf8")).overrides.objects;
    };
    // the variable that only the kept changes use, so that the file can be saved
    await click(`.panel[aria-label="Variables"] .key`, "Variable");
    await rename("x", "spare");
    await is("gain,part", "gain,part,spare");

    await rename("part", "piece");
    await is("gain,piece", "gain,piece,spare");
    assert.deepEqual((await onSave()).gone.props.mesh, { var: "piece" });
    await undo();
    await is("gain,part", "gain,part,spare");
    assert.deepEqual((await onSave()).gone.props.mesh, { var: "part" });
    await undo(true);
    await is("gain,piece", "gain,piece,spare");
    // the property the station binds itself: the flow gets an override
    await rename("gain", "stiffness");
    await is("stiffness,piece", "stiffness,piece,spare");
    assert.deepEqual(await refused(), [], "the station took each rename and its undo");

    for (const name of ["piece", "spare"]) {
      await openRow(name);
      await mouse(`document.querySelector('.vedit [aria-label="Remove ${name}"]')`);
      await until(
        "why it stays",
        `[...document.querySelectorAll(".toast")].some((t) => t.textContent.includes('The flow still uses "${name}". Change its bindings first.'))`,
      );
    }
    await is("stiffness,piece", "stiffness,piece,spare");

    const objects = await onSave();
    assert.deepEqual(objects["tiny-1"].props, { k: { var: "stiffness" }, mesh: { var: "piece" } });
    assert.deepEqual(objects.gone.props, {
      k: { expr: "2 * stiffness" },
      mesh: { var: "piece" },
      mass: { var: "spare" },
    });

    // another flow: the station, which holds this one's, takes its variables and objects
    await click(".menubar .menu-title", "File");
    await click(".menu .menu-item", "New");
    await is("gain,", "gain");
    assert.deepEqual(await refused(), []);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
