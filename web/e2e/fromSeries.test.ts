// End to end: a From series block's card reads its file, a signal picked there fills the block's columns and so its
// ports, and a run plays it. SIMPLICIAL_E2E_SHOTS=<dir> saves its pictures, light and dark.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { ResultsWriter } from "@paperboatlab/ui/pbr/node";
import { missingService, shot, startApp, tempDir, testEnv } from "./harness.ts";

/** A results file with a held command and a position of three labelled elements, 21 samples each. */
async function inputs(file: string) {
  const writer = new ResultsWriter({
    manifest: {
      created: new Date("2026-01-01T00:00:00Z"),
      origin: { app: "simplicial" },
      results: {
        table: [{ id: "main", kind: "variable" }],
        signal: [
          { id: "u_cmd", table: "main", unit: "V", interpolation: "hold" },
          { id: "pos", table: "main", unit: "m", shape: [3n], labels: ["x", "v", "a"] },
        ],
      },
    },
  });
  const table = await writer.table("main", ["t", "u_cmd", "pos[1]", "pos[2]", "pos[3]"]);
  for (let i = 0; i <= 20; i++) {
    const t = i / 20;
    await table.row([t, i < 8 ? 0 : i < 15 ? 2 : 1, t * t, 2 * t, 2]);
  }
  const written = await writer.finish();
  fs.mkdirSync(path.dirname(file), { recursive: true });
  fs.writeFileSync(file, Buffer.from(await new Response(written.zip()).arrayBuffer()));
}

const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      { id: "src", type: "from_series", pos: [0, 0], unfolded: true, params: { file: "inputs/u.pbr" } },
      { id: "shown", type: "display", pos: [420, 0] },
    ],
    edges: [{ from: ["src", "y"], to: ["shown", "in"] }],
  },
  // in step with the clock, so the card is seen locked while it runs
  run: { duration: 3, speed: 1 },
};
const NODE = `document.querySelector('.react-flow__node[data-id="src"]')`;
const pick = (signal: string) =>
  `${NODE}.querySelector('.series-file .pb-results-picker button[data-signal="${signal}"]')`;
const readable = `[...${NODE}.querySelectorAll('input[aria-label="file"]')].map((i) => i.scrollWidth <= i.clientWidth).join()`;
const outputs = `${NODE}.querySelectorAll(".react-flow__handle.source").length`;
const fits = `[...${NODE}.querySelectorAll(".series-file .pb-results-picker, .series-file canvas")].every((e) => e.getBoundingClientRect().right <= ${NODE}.getBoundingClientRect().right + 1)`;

for (const theme of ["light", "dark"]) {
  test(`From series: a signal picked on its card, ${theme}`, { skip: missingService, timeout: 120_000 }, async () => {
    const tmp = tempDir(`from-series-${theme}`);
    const folder = path.join(tmp, "flows"),
      home = path.join(tmp, "home");
    fs.mkdirSync(folder);
    fs.mkdirSync(home);
    await inputs(path.join(folder, "inputs", "u.pbr"));
    fs.writeFileSync(path.join(folder, "from.psf"), JSON.stringify(FLOW));
    const env = testEnv(tmp, { HOME: home, PAPERBOAT_RUNTIME_DIR: path.join(tmp, "run"), PAPERBOATD: "/nonexistent" });
    const app = await startApp(tmp, { folder, env, service: true });
    const { page } = app;
    try {
      await page.cmd("Page.navigate", { url: app.url("from.psf") });
      await page.until(
        "the flow",
        `document.querySelector(".pg-flow .sum")?.textContent.startsWith("from.psf")`,
        40000,
      );
      // the page's own switch, as board.test does: the settings file is read through the CLI, which tests leave out
      await page.run(`document.documentElement.dataset.theme = ${JSON.stringify(theme)}`);
      await page.until("the file's signals", pick("u_cmd"), 20000);
      await page.settled();
      await page.mouse(pick("u_cmd"));
      await page.until("the small picture", `${NODE}.querySelector(".series-file canvas")`);
      await page.settled();
      assert.equal(await page.run<number>(outputs), 1);
      assert.equal(await page.run<string>(readable), "true", "the file's path reads whole");
      assert.equal(await page.run<string>(`${pick("u_cmd")}.querySelector(".id").textContent`), "", "its name once");
      assert.ok(await page.run<boolean>(fits), "the card holds its picker and picture");
      await page.run(`${NODE}.querySelector(".series-file canvas").dataset.of = "u_cmd"`);
      await shot(page, `from-series-card-${theme}`);
      // a run plays it: the Display ends on the command's last sample
      await page.key("r", "KeyR", 82, 2); // Ctrl R: run
      await page.until(
        "the signal's name while the flow is locked",
        `!${pick("u_cmd")} && ${NODE}.querySelector(".series-file .series-signal")?.textContent === "u_cmd"`,
      );
      const card = `[...document.querySelectorAll(".pg-board .board-grid > .board-cell")].find((c) => c.querySelector("figcaption b")?.textContent.trim() === "shown")`;
      await page.until(
        "the played value",
        `${card}?.querySelector("output")?.textContent.trim().startsWith("1")`,
        30000,
      );
      // a port per column, named by the signal's labels
      await page.until("the picker back after the run", pick("pos"), 30000);
      await page.settled();
      await page.mouse(pick("pos"));
      await page.mouse(
        `[...${NODE}.querySelectorAll(".series-file [role=radio]")].find((b) => b.textContent === "A port per column")`,
      );
      await page.until("a port per column", `${outputs} === 3`);
      await page.until("that signal's picture", `${NODE}.querySelector(".series-file canvas:not([data-of])")`);
      await page.settled();
      await shot(page, `from-series-columns-${theme}`);
      assert.deepEqual(page.errors, []);
    } finally {
      await app.stop();
    }
  });
}
