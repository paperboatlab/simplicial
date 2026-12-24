// End to end: Ctrl K and quick add over a real station. An empty canvas names their two keys; Ctrl K starts with the
// first steps that can run, finds a block by another word, says what it does and draws it, and Enter puts it on the Flow, also from
// another page; Save results… before a run has Run right under it; a picked block's actions come first and run from there,
// and what was chosen comes back under Lately.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, startApp, tempDir } from "./harness.ts";

const CTRL = 2;
// each row's name, and after " · " the word that found it or the detail beside it
const ROWS = `[...document.querySelectorAll(".search-row > span:nth-child(2)")].map((name) => {
  const small = name.querySelector("small")?.textContent;
  return small ? name.textContent.slice(0, -small.length) + " · " + small : name.textContent;
})`;

// the rows under a heading, by name
const UNDER = (heading: string) => `(() => {
  const all = [...document.querySelectorAll(".search-list .search-group, .search-list [role=option]")];
  const from = all.findIndex((e) => e.textContent === ${JSON.stringify(heading)} && e.matches(".search-group"));
  if (from < 0) return null;
  const to = all.findIndex((e, i) => i > from && e.matches(".search-group"));
  return all.slice(from + 1, to < 0 ? undefined : to).map((e) => e.children[1].firstChild.textContent);
})()`;

test("Ctrl K finds a block by another word and adds it; what can't run says what comes first", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("search");
  const folder = path.join(tmp, "work");
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "one.psf"),
    `${JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: { nodes: [], edges: [] } })}\n`,
  );
  const app = await startApp(tmp, { folder });
  try {
    const { run, until, key, cmd, settled } = app.page;
    await cmd("Page.navigate", { url: app.url("one.psf") });
    await until(
      "the empty canvas's line",
      `document.querySelector(".empty-canvas")?.textContent === "/ adds a block · Ctrl K finds everything"`,
      40_000,
    );
    const search = async (typed: string) => {
      await key("k", "KeyK", 75, CTRL);
      await until("the search", `document.querySelector(".search input")`);
      if (typed) await cmd("Input.insertText", { text: typed });
      await settled();
      return run<string[]>(ROWS);
    };
    const enter = async () => {
      await key("Enter", "Enter", 13);
      await until("the search gone", `!document.querySelector(".search")`);
    };
    const blocks = (n: number) =>
      until(`${n} blocks`, `document.querySelectorAll(".react-flow__node").length === ${n}`);

    await app.shot("empty");
    assert.deepEqual(await search(""), ["Sum · math", "Scope · board", "Docs"]); // nothing to run yet
    await app.shot("first-steps");
    await key("Escape", "Escape", 27);
    assert.equal((await search("add"))[0], "Sum · add"); // the word that found it
    assert.ok(await run(`document.querySelector(".search-help p").textContent`));
    assert.ok(await run(`document.querySelectorAll(".search-help .block-drawing circle").length >= 3`)); // its ports
    await app.shot("add");
    await enter();
    await blocks(1);
    await search("");
    const made = ["Copy", "Comment out", "Bypass", "Subsystem", "Frame"]; // for the block just added, still picked
    assert.deepEqual(await run(UNDER("For Sum")), made);
    assert.deepEqual(await run(UNDER("Lately")), ["Sum"]);
    assert.deepEqual(await run(UNDER("First steps")), ["Scope", "Run", "Docs"]);
    await app.shot("for-sum");
    await key("Escape", "Escape", 27);

    const rows = await search("save results");
    assert.match(rows[rows.findIndex((r) => r.startsWith("Save results")) + 1], /^First: Run/);
    await app.shot("save-results");
    await key("Escape", "Escape", 27);

    await key("3", "Digit3", 51, 1); // Alt 3: the Board
    await until("the Board", `document.querySelector(".page-rail [aria-current], .page-rail [aria-pressed=true]")`);
    await search("gain");
    await enter();
    await blocks(2); // the Flow in view again, the block on it

    await run(`document.querySelector(".react-flow__node").click()`);
    await until("a block picked", `document.querySelector(".react-flow__node.selected")`);
    await search("bypass");
    await app.shot("bypass");
    await enter();
    await until("it bypassed", `document.querySelector(".commented, [data-commented]")`);
    await search("");
    assert.deepEqual(await run(UNDER("For Sum")), made);
    assert.deepEqual(await run(UNDER("Lately")), ["Gain", "Sum"]);
  } finally {
    await app.stop();
  }
});
