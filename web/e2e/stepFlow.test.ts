// End to end: a Step flow with its loops, run in the page. While goes round until its condition falls, Repeat goes round
// a number of times and leaves by done, a signal starts a path of its own, and Join lets one through to Stop.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, startApp, tempDir, testEnv } from "./harness.ts";

const n = (id: string, type: string, x: number, y: number, params: object = {}) => ({ id, type, params, pos: [x, y] });
const w = (from: string, to: string) => ({ from: from.split("."), to: to.split(".") });
const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      n("start", "start", 0, 0),
      n("clock", "clock", 0, 260),
      n("limit", "constant", 0, 380, { value: 0.2 }),
      n("early", "compare", 180, 300, { op: "<" }),
      n("while", "while", 260, 0),
      n("breath", "wait", 520, 160, { seconds: 0.05 }),
      n("laps", "repeat", 520, 0, { times: 2 }),
      n("lap", "say", 800, 160, { text: "lap" }),
      n("rest", "wait", 1080, 160, { seconds: 0.05 }),
      n("up", "step_signal", 1080, 0, { value: 3 }),
      n("shown", "display", 1360, 260),
      n("risen", "signal_step", 1360, 380),
      n("heard", "say", 1640, 380, { text: "the signal rose" }),
      n("both", "join", 1640, 0),
      n("stop", "stop", 1900, 0),
    ],
    edges: [
      w("start.next", "while.in"),
      w("clock.t", "early.a"),
      w("limit.y", "early.b"),
      w("early.y", "while.cond"),
      w("while.loop", "breath.in"),
      w("breath.next", "while.in"),
      w("while.done", "laps.in"),
      w("laps.loop", "lap.in"),
      w("laps.count", "lap.value"),
      w("lap.next", "rest.in"),
      w("rest.next", "laps.in"),
      w("laps.done", "up.in"),
      w("up.y", "shown.in"),
      w("up.y", "risen.signal"),
      w("risen.next", "heard.in"),
      w("heard.next", "both.in"),
      w("up.next", "both.in"),
      w("both.next", "stop.in"),
    ],
  },
  run: { duration: 5 },
};

test("a Step flow goes through While, Repeat, Signal → Step and Join to its Stop", {
  skip: missing,
  timeout: 90_000,
}, async () => {
  const tmp = tempDir("steps");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(path.join(folder, "steps.psf"), JSON.stringify(FLOW));
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { cmd, run, until, key, click, settled, errors } = app.page;
  try {
    await cmd("Page.navigate", { url: app.url("steps.psf") });
    await until(
      "the flow",
      `document.querySelectorAll(".react-flow__node").length === ${FLOW.flow.nodes.length}`,
      40_000,
    );
    await until("its wires", `document.querySelectorAll(".react-flow__edge").length === ${FLOW.flow.edges.length}`);
    await settled();
    await key(".", "Period", 190, 2);
    await click(".notch-full .key", "Run");
    await until("the run's end", `document.querySelector('.run-state[data-status="done"]')`, 30_000);
    assert.equal(await run(`document.querySelector('[data-card="shown"] output')?.textContent`), "3");
    await key("`", "Backquote", 192, 2); // the Console
    const lines = `[...document.querySelectorAll(".console-window .logs li")].map((l) => l.firstChild ? [...l.childNodes].filter((c) => !c.classList?.contains("log-copy")).map((c) => c.textContent).join(" ") : "")`;
    await until("its last line", `(${lines}).some((l) => l.startsWith("stopped"))`);
    const said = await run<string[]>(lines);
    assert.deepEqual(said.slice(said.findIndex((l) => l.startsWith("running")) + 1), [
      "lap lap 1",
      "lap lap 2",
      "heard the signal rose",
      "stopped by stop at t = 0.31 s",
    ]);
    assert.deepEqual(errors, []);
  } finally {
    await app.stop();
  }
});
