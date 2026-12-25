// End to end: a block's form changed on its card. Its values stay, the wires of the ports it no longer has go, and one
// Undo brings the ports and the wires back; the same for a count of inputs. Saved and opened again it is as it was.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { choose, missing, startApp, tempDir, testEnv } from "./harness.ts";

const n = (id: string, type: string, x: number, y: number, params: object = {}) => ({ id, type, params, pos: [x, y] });
const w = (from: string, to: string) => ({ from: from.split("."), to: to.split(".") });
const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      n("a", "constant", 0, 0, { value: 5 }),
      n("b", "constant", 0, 100, { value: 2 }),
      n("larger", "compare", 220, 40, { op: ">=" }),
      n("all", "and", 460, 40, { inputs: 3 }),
      n("d", "display", 900, 40),
    ],
    edges: [
      w("a.y", "larger.a"),
      w("b.y", "larger.b"),
      w("larger.y", "all.a"),
      w("a.y", "all.b"),
      w("b.y", "all.c"),
      w("all.y", "d.in"),
    ],
  },
};

test("a block's form changes with its values set, and one Undo brings its ports and wires back", {
  skip: missing,
  timeout: 90_000,
}, async () => {
  const tmp = tempDir("form");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  const file = path.join(folder, "form.psf");
  fs.writeFileSync(file, JSON.stringify(FLOW));
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { cmd, run, until, key, mouse, settled, errors } = app.page;
  const node = (id: string) => `document.querySelector('.react-flow__node[data-id="${id}"]')`;
  const ports = (id: string) =>
    `[...new Set([...${node(id)}.querySelectorAll(".react-flow__handle")].map((h) => h.dataset.handleid))].sort().join()`;
  const wires = `document.querySelectorAll(".react-flow__edge").length`;
  const field = (id: string, name: string) => `${node(id)}.querySelector('[aria-label="${name}"]')`;
  const open = async (id: string, name: string) => {
    await mouse(`${node(id)}.querySelector(".plate")`, 2);
    await until(`${id}'s card`, field(id, name));
  };
  /** Off the card's field, so that Ctrl Z is the flow's. */
  const pane = async () => {
    const [x, y] = await run<number[]>(
      `(() => { const b = document.querySelector(".react-flow__pane").getBoundingClientRect(); return [b.x + 20, b.y + 20]; })()`,
    );
    for (const type of ["mousePressed", "mouseReleased"])
      await cmd("Input.dispatchMouseEvent", { type, x, y, button: "left", clickCount: 1 });
    await settled();
  };
  const undo = () => key("z", "KeyZ", 90, 2);
  const redo = () => key("y", "KeyY", 89, 2);
  const load = async () => {
    await cmd("Page.navigate", { url: app.url("form.psf") });
    await until("the flow", `document.querySelectorAll(".react-flow__node").length === 5`, 40_000);
    await key("2", "Digit2", 50, 1); // Alt 2: the Flow
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    await settled();
  };
  try {
    await load();
    await until("its wires", `${wires} === 6`);
    await open("larger", "op");
    await choose(app.page, "form", "step", node("larger"));
    await until("the step's ports", `${ports("larger")} === "a,b,in,no,yes"`);
    await until("the wire from y gone", `${wires} === 5`);
    assert.equal(await run(`${field("larger", "op")}?.textContent.trim()`), ">=", "the comparison stays");
    await pane();
    await undo();
    await until("the signal's ports again", `${ports("larger")} === "a,b,y"`);
    await until("its wire again", `${wires} === 6`);
    await redo();
    await until("a step again", `${ports("larger")} === "a,b,in,no,yes" && ${wires} === 5`);
    await undo();
    await until("a signal again", `${ports("larger")} === "a,b,y" && ${wires} === 6`);

    // fewer inputs: the third's wire goes with it, and comes back with it
    await open("all", "inputs");
    await mouse(field("all", "inputs"));
    await key("a", "KeyA", 65, 2);
    await cmd("Input.insertText", { text: "2" });
    await key("Tab", "Tab", 9);
    await until("two inputs", `${ports("all")} === "a,b,y" && ${wires} === 5`);
    await pane();
    await undo();
    await until("three inputs", `${ports("all")} === "a,b,c,y" && ${wires} === 6`);

    await open("larger", "op");
    await choose(app.page, "form", "step", node("larger"));
    await until("the wire from y gone", `${wires} === 5`);
    await pane();
    await key("s", "KeyS", 83, 2);
    await until("saved", `!document.querySelector(".pg-flow .dirty")`);
    const saved = JSON.parse(fs.readFileSync(file, "utf8")).flow;
    assert.deepEqual(saved.nodes[2].params, { op: ">=", form: "step" });
    assert.equal(saved.edges.length, 5);
    await load();
    await until("as it was saved", `${ports("larger")} === "a,b,in,no,yes" && ${wires} === 5`);
    assert.deepEqual(errors, []);
  } finally {
    await app.stop();
  }
});
