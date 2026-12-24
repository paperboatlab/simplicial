// End to end (#573): a flow of many blocks and wires opens in a few passes of the wire routing, not a pass for each render
// and for each block's measure (200 blocks took four minutes, the page frozen). The canvas says how many routes it has
// worked out (data-wire-passes); the test counts them, never the time, so it holds on a busy runner. And (#758) the blocks
// are measured together: opening it is a base number of updates of React Flow's store, not some for each block (200 blocks
// froze the page for 15 s), and blocks turned, flipped or undone have their wires on their ports in every frame painted.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, sleep, startApp, tempDir, testEnv } from "./harness.ts";
import { shortcutModifier } from "./shortcuts.ts";

const CTRL = shortcutModifier().mask;

/** `count` Sum blocks in a grid, each fed by the one before it and by the one ten before it: wires that cross blocks. */
function crossed(count: number) {
  const nodes: object[] = [{ id: "sine", type: "sine", params: { frequency: 0.5 }, pos: [0, 0] }];
  const edges: object[] = [];
  const id = (i: number) => (i < 0 ? "sine" : `s${i}`);
  for (let i = 0; i < count; i++) {
    nodes.push({
      id: id(i),
      type: "sum",
      params: { signs: "++" },
      pos: [220 * ((i + 1) % 20), 160 * Math.floor((i + 1) / 20)],
    });
    edges.push({ from: [id(i - 1), "y"], to: [id(i), "a"] });
    edges.push({ from: [i < 10 ? "sine" : id(i - 10), "y"], to: [id(i), "b"] });
  }
  nodes.push({ id: "scope", type: "scope", pos: [0, 160 * Math.ceil(count / 20) + 160] });
  edges.push({ from: [id(count - 1), "y"], to: ["scope", "a"] });
  return { nodes, edges };
}

test("a flow of 60 blocks and 120 wires opens in a few passes of the wire routing", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("bigflow");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "big.psf"),
    JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: crossed(60) }),
  );
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { page } = app;
  try {
    await page.cmd("Page.navigate", { url: app.url("big.psf") });
    await page.until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("big.psf")`, 200_000);
    await page.until("its blocks", `document.querySelectorAll(".react-flow__node").length >= 61`, 60_000);
    const passes = () => page.run<number>(`Number(document.querySelector(".flow-canvas")?.dataset.wirePasses)`);
    // still: no pass for a while
    let last = await passes();
    for (let still = 0; still < 6; ) {
      await sleep(500);
      const now = await passes();
      still = now === last ? still + 1 : 0;
      last = now;
    }
    assert.ok(last >= 1, "the wires were routed");
    assert.ok(last <= 8, `the wires were routed ${last} times to open a flow of 60 blocks`);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

/** In the page: counts the updates of React Flow's store (found on the canvas's React context) and, for every frame, after
 *  its layout and just before its paint, says how far the worst wire's end is from its port, in canvas px. */
const WATCH = `(() => {
  const seen = (window.seen = { updates: 0, frames: [] });
  let state;
  const store = () => {
    const el = document.querySelector(".react-flow"), key = el && Object.keys(el).find((k) => k.startsWith("__reactFiber$"));
    for (let f = key && el[key]; f; f = f.return) {
      const v = f.memoizedProps?.value;
      if (typeof v?.subscribe === "function" && v.getState?.().nodeLookup) return v;
    }
  };
  const look = () => {
    const { edges } = state();
    const ports = new Map();
    for (const h of document.querySelectorAll(".react-flow__handle")) {
      const r = h.getBoundingClientRect(), side = h.classList.contains("source") ? "out" : "in";
      ports.set([h.closest(".react-flow__node").dataset.id, h.dataset.handleid, side].join(), [r.x + r.width / 2, r.y + r.height / 2]);
    }
    let off = 0, drawn = 0;
    for (const e of edges) {
      const p = document.querySelector('.react-flow__edge[data-id="' + CSS.escape(e.id) + '"] path.react-flow__edge-path');
      if (!p) continue;
      drawn++;
      const m = p.getScreenCTM(), n = p.getAttribute("d").match(/-?[\\d.]+(?:e-?\\d+)?/g).map(Number);
      for (const [at, x, y] of [
        [ports.get([e.source, e.sourceHandle, "out"].join()), n[0], n[1]],
        [ports.get([e.target, e.targetHandle, "in"].join()), n.at(-2), n.at(-1)],
      ]) off = Math.max(off, at ? Math.hypot(at[0] - (m.a * x + m.e), at[1] - (m.d * y + m.f)) / m.a : 999);
    }
    const blocks = [...document.querySelectorAll(".react-flow__node")].filter((x) => x.style.visibility !== "hidden").length;
    seen.frames.push({ blocks, drawn, off: Math.round(off * 10) / 10 });
  };
  // observers are told in the order they were made: this one after React Flow's
  let probe, odd = false;
  const tick = () => {
    if (!state) {
      const s = store();
      if (s) {
        state = s.getState;
        s.subscribe(() => seen.updates++);
        probe = document.body.appendChild(document.createElement("div"));
        probe.style.cssText = "position:fixed;left:0;top:0;height:1px;pointer-events:none";
        new ResizeObserver(look).observe(probe);
      }
    } else probe.style.width = (odd = !odd) ? "1px" : "2px";
    requestAnimationFrame(tick);
  };
  requestAnimationFrame(tick);
})()`;

test("60 blocks are measured together, and turned, flipped or undone keep their wires on their ports in every frame", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("bigturn");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "big.psf"),
    JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: crossed(60) }),
  );
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { page } = app;
  type Seen = { updates: number; frames: { blocks: number; drawn: number; off: number }[] };
  /** What was seen since the last call, once the store has been still for half a second. */
  const seen = async () => {
    let last = -1;
    for (let still = 0; still < 5; ) {
      await sleep(100);
      const now = await page.run<number>("window.seen.updates");
      still = now === last ? still + 1 : 0;
      last = now;
    }
    return page.run<Seen>(
      "(({ updates, frames }) => { seen.updates = 0; seen.frames = []; return { updates, frames }; })(window.seen)",
    );
  };
  try {
    await page.cmd("Page.addScriptToEvaluateOnNewDocument", { source: WATCH });
    await page.cmd("Page.navigate", { url: app.url("big.psf") });
    await page.until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("big.psf")`, 200_000);
    await page.until("its blocks", `document.querySelectorAll(".react-flow__node").length >= 61`, 60_000);
    const opened = await seen();
    // about 170 however many blocks; with each block asking by itself 60 of them take over 900
    assert.ok(opened.updates < 400, `opening 60 blocks updated the store ${opened.updates} times`);
    const right = (what: string, frames: Seen["frames"]) => {
      const whole = frames.filter((f) => f.blocks >= 62);
      assert.ok(whole.length > 0, `${what}: no frame was seen`);
      for (const [i, f] of whole.entries())
        assert.deepEqual(
          { drawn: f.drawn, on: f.off <= 1.5 },
          { drawn: 121, on: true },
          `${what}: frame ${i} of ${whole.length} has a wire's end ${f.off} px from its port`,
        );
    };
    right("opening", opened.frames);
    await page.mouse(`document.querySelector('.react-flow__node[data-id="s0"] .plate')`);
    await page.key("a", "KeyA", 65, CTRL);
    await page.until("every block picked", `document.querySelectorAll(".react-flow__node.selected").length >= 62`);
    await seen();
    for (const [what, press] of [
      ["turned", () => page.key("r", "KeyR", 82)],
      ["flipped", () => page.key("f", "KeyF", 70)],
      ["undone", () => page.key("z", "KeyZ", 90, CTRL)],
      ["undone again", () => page.key("z", "KeyZ", 90, CTRL)],
    ] as const) {
      await press();
      const after = await seen();
      assert.ok(after.updates > 0 && after.updates < 200, `${what}: ${after.updates} updates of the store`);
      right(what, after.frames);
    }
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
