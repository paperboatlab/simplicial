// End to end (paperboat#259, P7, #282): a package's subsystems on the block library's Subsystems shelf. The engine's
// `library install` (what `paperboat package install` runs for a subsystem-library add-on) keeps the package's .pss
// files; the library lists the package on its shelf, a card each under the package's name (mytools/tank), found by a
// search too; picking one, or dragging it onto the canvas, places a copy of it on the Flow. A package with a toolkit's
// name has a row of its own, and a card's name is read whole. The folder's own .pss files are on the shelf too (#243),
// under This folder: placed as a link to the file, and as a copy on a flow that isn't saved yet.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { ENGINE, missing, startApp, tempDir, testEnv, waitFor } from "./harness.ts";

const TANK = {
  paperboat: 1,
  kind: "subsystem",
  name: "tank",
  note: "A tank's level from its flows",
  flow: {
    nodes: [
      { id: "in1", type: "inport", pos: [0, 0] },
      { id: "k", type: "gain", pos: [120, 0], params: { k: 2 } },
      { id: "out1", type: "outport", pos: [240, 0] },
    ],
    edges: [
      { from: ["in1", "y"], to: ["k", "u"] },
      { from: ["k", "y"], to: ["out1", "u"] },
    ],
  },
};

test("a package's subsystems: on the Subsystems shelf under its name, found by a search, placed as a copy", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("shelf");
  const folder = path.join(tmp, "flows"),
    addon = path.join(tmp, "mytools", "subsystem-library");
  fs.mkdirSync(folder);
  fs.mkdirSync(addon, { recursive: true });
  fs.writeFileSync(
    path.join(folder, "plant.psf"),
    JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: { nodes: [], edges: [] } }),
  );
  fs.writeFileSync(path.join(addon, "tank.pss"), JSON.stringify(TANK));
  const env = testEnv(tmp);
  const installed = spawnSync(ENGINE, ["library", "install", "mytools", "--path", addon], { env, encoding: "utf8" });
  assert.equal(installed.status, 0, installed.stderr);
  assert.equal(installed.stdout, "installed mytools: 1 subsystem on the library shelf (mytools/…)\n");
  // a second package, named as a palette group is, its file's name longer than a card is wide
  const waves = path.join(tmp, "signal", "subsystem-library");
  fs.mkdirSync(waves, { recursive: true });
  const LONG = "three-phase-source-with-harmonics";
  fs.writeFileSync(path.join(waves, `${LONG}.pss`), JSON.stringify({ ...TANK, name: LONG, note: "Three sines" }));
  const second = spawnSync(ENGINE, ["library", "install", "signal", "--path", waves], { env, encoding: "utf8" });
  assert.equal(second.status, 0, second.stderr);
  const app = await startApp(tmp, { folder, env });
  const { page } = app;
  try {
    const { cmd, run, until, click, key } = page;
    const flowHead = `document.querySelector(".pg-flow .sum")?.textContent ?? ""`;
    const library = `document.querySelector(".block-library")`;
    const cards = `[...document.querySelectorAll(".lib-cards .tk-block b")].map((b) => b.textContent)`;
    await cmd("Page.navigate", { url: app.url("plant.psf") });
    await until(
      "the flow to open",
      `(${flowHead}).startsWith("plant.psf") && (${flowHead}).includes("0 blocks")`,
      40000,
    );

    // the shelf: the package, its subsystem a card under its name
    await click(".pg-flow .key", "Add block");
    await until(
      "the Subsystems shelf",
      `document.querySelector('.lib-nav [role=group][aria-label="Subsystems"] .tk-row[data-toolkit="mytools"]')`,
      20000,
    );
    await click('.lib-nav .tk-row[data-toolkit="mytools"]');
    await until("its card alone", `JSON.stringify(${cards}) === '["mytools/tank"]'`);
    assert.match(
      await run<string>(`document.querySelector(".lib-cards .tk-block").textContent`),
      /A tank's level from its flows/,
    );

    // the package named as the palette's `signal`: a row each, picked apart, each with its own cards
    const rowOf = (shelf: string) => `.lib-nav [role=group][aria-label="${shelf}"] .tk-row[data-toolkit="signal"]`;
    const picked = `[...document.querySelectorAll(".lib-nav .tk-row[aria-selected=true]")].map((r) => r.closest("[role=group]")?.getAttribute("aria-label"))`;
    await click(rowOf("Subsystems"));
    await until("its card alone", `JSON.stringify(${cards}) === '["signal/${LONG}"]'`);
    assert.deepEqual(await run<string[]>(picked), ["Subsystems"]);
    assert.ok(
      await run<boolean>(
        `(() => { const b = document.querySelector(".lib-cards .tk-block b"); return b.scrollWidth <= b.clientWidth; })()`,
      ),
      "its name is read whole",
    );
    await click(rowOf("Built in"));
    await until("the palette's own cards", `${cards}.includes("Sine")`);
    assert.deepEqual(await run<string[]>(picked), ["Built in"]);
    assert.ok(!(await run<string[]>(cards)).some((c) => c.includes("/")), "no subsystem among them");

    // found by a search, among the blocks; Enter places a copy, and the library closes
    await run(`document.querySelector('.lib-nav .tk-row[data-toolkit="All"], .lib-nav .tk-row')?.click()`);
    await run(`document.querySelector('.block-library input')?.focus()`);
    await cmd("Input.insertText", { text: "tank" });
    await until(
      "tank first",
      `document.querySelector(".tk-block[aria-selected=true] b")?.textContent === "mytools/tank"`,
    );
    await key("Enter", "Enter", 13);
    await until(
      "placed, the library closed",
      `!${library} && document.body.textContent.includes("Placed a copy of mytools/tank")`,
    );
    assert.ok(await run<boolean>(`document.body.textContent.includes("From the package mytools: a copy")`));
    await until("its inside on the Flow", `(${flowHead}).includes("1 block")`);

    // dragged onto the canvas, as a block's card is: placed under the pointer, and the library closes
    await click(".pg-flow .key", "Add block");
    await until("the block library", `document.querySelector('.lib-nav .tk-row[data-toolkit="mytools"]')`);
    await click('.lib-nav .tk-row[data-toolkit="mytools"]');
    await until("its card alone", `JSON.stringify(${cards}) === '["mytools/tank"]'`);
    const drag = (type: string, on: string, at = "") =>
      `${on}.dispatchEvent(new DragEvent("${type}", { bubbles: true, cancelable: true, dataTransfer: window.dt, ${at} }))`;
    const canvas = `document.querySelector(".flow-canvas")`;
    await run(`(() => {
      const r = ${canvas}.getBoundingClientRect();
      window.dt = new DataTransfer();
      window.at = { clientX: r.left + r.width / 4, clientY: r.top + r.height / 4 };
      window.card = document.querySelector(".tk-block");
      ${drag("dragstart", "window.card")};
      ${drag("dragover", canvas, "...window.at")};
    })()`);
    await until("what the drop does", `document.body.textContent.includes("Place mytools/tank here")`);
    await run(`(() => { ${drag("drop", canvas, "...window.at")}; ${drag("dragend", "window.card")}; })()`);
    await until("a second copy, the library closed", `!${library} && (${flowHead}).includes("2 blocks")`);
    assert.ok(
      await run<boolean>(
        `[...document.querySelectorAll(".react-flow__node")].some((n) => {
          const r = n.getBoundingClientRect(), { clientX: x, clientY: y } = window.at;
          return r.left <= x && x <= r.right && r.top - 20 <= y && y <= r.bottom;
        })`,
      ),
      "under the pointer",
    );
  } finally {
    await app.stop();
  }
});

test("the folder's own .pss files: on the Subsystems shelf under This folder, placed as a link, a copy when unsaved", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("shelf-own");
  const folder = path.join(tmp, "flows"),
    file = path.join(folder, "lib", "tank.pss");
  fs.mkdirSync(path.dirname(file), { recursive: true });
  fs.writeFileSync(file, JSON.stringify(TANK));
  fs.writeFileSync(
    path.join(folder, "plant.psf"),
    JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: { nodes: [], edges: [] } }),
  );
  const app = await startApp(tmp, { folder });
  const { page } = app;
  try {
    const { cmd, run, until, click, key } = page;
    const flowHead = `document.querySelector(".pg-flow .sum")?.textContent ?? ""`;
    const library = `document.querySelector(".block-library")`;
    const cards = `[...document.querySelectorAll(".lib-cards .tk-block b")].map((b) => b.textContent)`;
    const row = `.lib-nav [role=group][aria-label="Subsystems"] .tk-row[data-toolkit="This folder"]`;
    const shelf = async () => {
      await click(".pg-flow .key", "Add block");
      await until("the Subsystems shelf", `document.querySelector('${row}')`, 20000);
      await click(row);
      await until("its card alone", `JSON.stringify(${cards}) === '["lib/tank"]'`);
    };
    await cmd("Page.navigate", { url: app.url("plant.psf") });
    await until(
      "the flow to open",
      `(${flowHead}).startsWith("plant.psf") && (${flowHead}).includes("0 blocks")`,
      40000,
    );

    // picked: placed as a link to the file, as Place a subsystem file… places it
    await shelf();
    assert.match(
      await run<string>(`document.querySelector(".lib-cards .tk-block").textContent`),
      /A tank's level from its flows/,
    );
    await click(".lib-cards .tk-block");
    await until("placed, the library closed", `!${library} && (${flowHead}).includes("1 block")`);
    assert.ok(!(await run<boolean>(`document.body.textContent.includes("Placed a copy")`)));

    // dragged onto the canvas: linked as well
    await shelf();
    const drag = (type: string, on: string, at = "") =>
      `${on}.dispatchEvent(new DragEvent("${type}", { bubbles: true, cancelable: true, dataTransfer: window.dt, ${at} }))`;
    const canvas = `document.querySelector(".flow-canvas")`;
    await run(`(() => {
      const r = ${canvas}.getBoundingClientRect();
      window.dt = new DataTransfer();
      window.at = { clientX: r.left + r.width / 4, clientY: r.top + r.height / 4 };
      window.card = document.querySelector(".tk-block");
      ${drag("dragstart", "window.card")};
      ${drag("dragover", canvas, "...window.at")};
    })()`);
    await until("what the drop does", `document.body.textContent.includes("Place lib/tank here")`);
    await run(`(() => { ${drag("drop", canvas, "...window.at")}; ${drag("dragend", "window.card")}; })()`);
    await until("a second one, the library closed", `!${library} && (${flowHead}).includes("2 blocks")`);
    await key("s", "KeyS", 83, 2);
    type Psf = { flow: { groups?: { nodes: string[]; source?: { path: string } }[] } };
    let saved: Psf = { flow: {} };
    await waitFor(
      "both saved as links",
      () => (saved = JSON.parse(fs.readFileSync(path.join(folder, "plant.psf"), "utf8"))).flow.groups?.length === 2,
      10_000,
      250,
    );
    assert.deepEqual(
      saved.flow.groups?.map((g) => [g.source?.path, g.nodes]),
      [
        ["lib/tank.pss", []],
        ["lib/tank.pss", []],
      ],
    );

    // a flow that isn't saved has no place to link from: a copy, and it says so; a search finds the card
    await click(".menubar .menu-title", "File");
    await click(".menu .menu-item", "New");
    await until("a new flow", `(${flowHead}).startsWith("untitled.psf")`);
    await click(".pg-flow .key", "Add block");
    await until("the Subsystems shelf", `document.querySelector('${row}')`, 20000);
    await run(`document.querySelector('.block-library input')?.focus()`);
    await cmd("Input.insertText", { text: "tank" });
    await until("tank first", `document.querySelector(".tk-block[aria-selected=true] b")?.textContent === "lib/tank"`);
    await key("Enter", "Enter", 13);
    await until(
      "a copy, and why",
      `!${library} && document.body.textContent.includes("The flow isn't saved yet, so it isn't linked")`,
    );
  } finally {
    await app.stop();
  }
});
