// End to end: Undo with the Station page in front. The page's own changes can't be undone, so Ctrl Z, Ctrl Shift Z and
// Ctrl Y change nothing there, on the Flow least of all, where nobody would see it: Edit > Undo and Redo are greyed and
// say why, and a text field keeps the undo of its own. Back on the Flow the last change there goes, as if one had stayed.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { type Page, startApp, tempDir, testEnv } from "./harness.ts";
import { HOST, skip } from "./stationFixture.ts";

const ALT = 1,
  CTRL = 2,
  SHIFT = 8;

/** Edit > Undo and Redo as the menu has them: whether they can be chosen, and what hovering says. */
async function editMenu({ click, until, run, key }: Page) {
  await click(".menubar .menu-title", "Edit");
  await until("the Edit menu", `document.querySelector(".menu .menu-item")`);
  const items = await run<[string, boolean, string][]>(
    `[...document.querySelectorAll(".menu .menu-item")].slice(0, 2).map((i) => [i.firstElementChild.textContent.trim(), i.ariaDisabled !== "true", i.title])`,
  );
  await key("Escape", "Escape", 27);
  await until("the menu closed", `!document.querySelector(".menu .menu-item")`);
  return items;
}

/** A flow whose constant went from 7 to 9 on the Flow page, then an object's k from 1 to 5 on the Station page. */
async function changedOnBoth(look: (page: Page, on: { constant: string; k: string }) => Promise<void>) {
  const tmp = tempDir("station-undo");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  const flow = {
    nodes: [
      { id: "n", type: "constant", params: { value: 7 }, pos: [0, 0] },
      { id: "tiny-1", type: "tiny", pos: [200, 0] },
    ],
    edges: [],
  };
  fs.writeFileSync(path.join(folder, "rig.psf"), JSON.stringify({ paperboat: 1, station: { name: "tiny" }, flow }));
  const app = await startApp(tmp, { folder, env: testEnv(tmp), station: { bin: HOST } });
  const { page } = app;
  try {
    const { cmd, run, until, mouse, key, settled } = page;
    await cmd("Page.navigate", { url: app.url("rig.psf") });
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40_000);
    const fill = async (field: string, text: string) => {
      await mouse(field);
      await settled(); // the click picks its object too, whose card is drawn anew
      await run(`${field}.select()`);
      await cmd("Input.insertText", { text });
      await key("Enter", "Enter", 13);
    };
    const plate = `document.querySelector('.react-flow__node[data-id="n"] .plate')`;
    await until("the constant", plate);
    await mouse(plate, 2);
    const value = `document.querySelector('.react-flow__node[data-id="n"] [aria-label="value"]')`;
    await until("the constant's card", value);
    await fill(value, "9");
    await key("Escape", "Escape", 27);
    await until("the card closed", `!${value}`);
    const constant = `${plate}.closest(".react-flow__node").textContent.match(/[79]/)?.[0]`;
    await until("the constant's new value", `${constant} === "9"`);

    await key("1", "Digit1", 49, ALT); // the Station
    await settled();
    const view = `[...document.querySelectorAll(".pg-station .seg button")].find((b) => b.textContent.trim() === "Graph")`;
    await mouse(view);
    const field = `document.querySelector('.pg-station .react-flow__node[data-id="tiny-1"] input[aria-label="k"]')`;
    await until("the object's k", field);
    await settled();
    await fill(field, "5");
    await until("the property's new value", `${field}.value === "5"`);
    await run(`document.activeElement?.blur()`);
    await look(page, { constant, k: `${field}.value` });
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
}

test(
  "with the Station page in front Undo takes nothing back on the Flow, and the Edit menu says why",
  {
    skip,
    timeout: 120_000,
  },
  () =>
    changedOnBoth(async (page, { constant, k }) => {
      const { run, key, settled, cmd } = page;
      const both = () => run<[string, string]>(`[${constant}, ${k}]`);
      for (const [letter, vk, mods] of [
        ["z", 90, CTRL],
        ["z", 90, CTRL | SHIFT],
        ["y", 89, CTRL],
      ] as const) {
        await key(letter, `Key${letter.toUpperCase()}`, vk, mods);
        await settled();
        assert.deepEqual(await both(), ["9", "5"], `${letter} ${mods}`);
      }
      const why = "A change on the Station page can't be undone";
      assert.deepEqual(await editMenu(page), [
        ["Undo", false, why],
        ["Redo", false, why],
      ]);
      // a field's typing is the field's to take back: the browser does it when the page leaves it the key
      const field = k.replace(/\.value$/, "");
      await page.mouse(field);
      await run(`${field}.select()`);
      await cmd("Input.insertText", { text: "8" });
      assert.deepEqual(await both(), ["9", "8"]);
      const z = { key: "z", code: "KeyZ", windowsVirtualKeyCode: 90, modifiers: CTRL };
      await cmd("Input.dispatchKeyEvent", { type: "keyDown", ...z, commands: ["undo"] });
      await cmd("Input.dispatchKeyEvent", { type: "keyUp", ...z });
      assert.deepEqual(await both(), ["9", "5"]);
    }),
);

test(
  "back on the Flow, Undo takes back the last change there and leaves the Station's",
  {
    skip,
    timeout: 120_000,
  },
  () =>
    changedOnBoth(async (page, { constant, k }) => {
      const { run, key, settled, until } = page;
      await key("z", "KeyZ", 90, CTRL);
      await key("2", "Digit2", 50, ALT); // the Flow
      await settled();
      assert.deepEqual(
        (await editMenu(page)).map(([name, can]) => [name, can]),
        [
          ["Undo", true],
          ["Redo", false],
        ],
      );
      await key("z", "KeyZ", 90, CTRL);
      await until("the constant as it was", `${constant} === "7"`);
      await key("z", "KeyZ", 90, CTRL | SHIFT);
      await until("and changed again", `${constant} === "9"`);
      assert.equal(await run(k), "5");
    }),
);
