// End to end: a Scope draws the run it has, and nothing of the one before. A window whose connection to the station was
// lost gets the run that another window made meanwhile, whole and at once: one as long as the run it showed, a longer
// one, and one that comes while the window's playhead is in the middle of the old one.
import assert from "node:assert/strict";
import fs from "node:fs";
import { test } from "node:test";
import type { Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import { missing, waitFor } from "./harness.ts";
import { node, run, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

const PHASE = 0.5;
/** A sine of `gain` on a Scope, for `duration` s: a few samples, which the station sends in one message. */
const sine = (gain: number, duration: number): StationFlow => ({
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration, speed: 0 },
  flow: {
    nodes: [
      { id: "x", type: "sine", params: { amplitude: gain, phase: PHASE }, pos: [0, 0] },
      { id: "scope", type: "scope", params: { inputs: 1 }, pos: [300, 0] },
    ],
    edges: [{ from: ["x", "y"], to: ["scope", "a"] }],
  },
});

type Line = Window & { away: boolean; lines: Set<WebSocket> };
/** Puts the page's connection to the station at `at` in the test's hands: `away(true)` cuts it, and the page finds no station until
 *  `away(false)`. The messages of a run reach the page together once its end is there, as they do when they waited
 *  behind the station's catalog: whether the page draws between two of them is otherwise a matter of luck. */
async function connection(p: Page, at: string) {
  await p.addInitScript((at) => {
    const w = window as unknown as Line;
    w.away = false;
    w.lines = new Set();
    window.WebSocket = class extends WebSocket {
      constructor(url: string | URL, protocols?: string | string[]) {
        const station = String(url).includes(at); // the page's other sockets are left as they are: they aren't JSON
        super(station && w.away ? "ws://127.0.0.1:9" : url, protocols);
        if (!station) return;
        w.lines.add(this);
        let run: MessageEvent[] | undefined;
        const set = (hear: (e: MessageEvent) => void) =>
          this.addEventListener("message", (e) => {
            const type = typeof e.data === "string" ? JSON.parse(e.data).type : "";
            if (type === "run.started") run = [];
            if (!run) return hear(e);
            run.push(e);
            if (type !== "run.finished") return;
            for (const one of run) hear(one);
            run = undefined;
          });
        Object.defineProperty(this, "onmessage", { set });
      }
    };
  }, at);
  return (away: boolean) =>
    p.evaluate((is) => {
      const w = window as unknown as Line;
      w.away = is;
      if (is) for (const line of w.lines) line.close();
    }, away);
}

/** What the Scope draws, from its Export: the gain of the sine at each stretch of time, "2 to 3 s". */
async function drawn(p: Page) {
  const scope = p.locator(".pg-board figure.scope");
  await p.bringToFront();
  await scope.locator(".pb-plot-morekey").click();
  const [file] = await Promise.all([
    p.waitForEvent("download"),
    p.locator(".pb-plot-pop .menu-item").filter({ hasText: "CSV, all" }).click(),
  ]);
  const gains: { gain: number; to: number }[] = [];
  for (const line of fs
    .readFileSync(await file.path(), "utf8")
    .trim()
    .split("\n")
    .slice(1)) {
    const [t, v] = line.split(",").map(Number);
    const one = Math.sin(2 * Math.PI * t + PHASE);
    if (Math.abs(one) < 0.2) continue; // too near to zero to say a gain
    const gain = Math.round(v / one);
    const last = gains.at(-1);
    if (last?.gain === gain) last.to = t;
    else gains.push({ gain, to: t });
  }
  return gains.map(({ gain, to }) => `${gain} to ${Math.round(to)} s`).join(", then ");
}

test("a Scope draws the run made while its window was away, and nothing of the one before", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a, b, url, file, errors, station } = await windows(t, sine(1, 2));
  const away = await connection(b, `localhost:${station}`);
  const open = async (p: Page) => {
    await p.goto(url);
    await node(p, "x").waitFor();
    await taken(p);
  };
  await Promise.all([open(a), open(b)]);
  await b.keyboard.press("Alt+3"); // the Board
  /** The flow runs in the first window with this gain, for so long, and the second has that run: its signal's key says the
   *  last value. */
  const runs = async (gain: number, duration: number, meanwhile = async () => {}) => {
    fs.writeFileSync(file, JSON.stringify(sine(gain, duration)));
    await a.bringToFront();
    await open(a);
    await run(a);
    await meanwhile();
    await waitFor(`the run of gain ${gain} in the other window`, async () => {
      const value = b.locator(".pg-board figure.scope .pb-plot-signals .pb-plot-value").first();
      const last = /[\d.]+\s*$/.exec((await value.textContent()) ?? "")?.[0];
      return Math.abs(Number(last) - gain * Math.sin(PHASE)) < 0.01;
    });
  };
  /** It runs so while the second window is away. */
  const missed = async (gain: number, duration: number) => {
    await away(true);
    await runs(gain, duration, () => away(false));
    return drawn(b);
  };
  await runs(1, 2);
  const seen = [await drawn(b), await missed(2, 2), await missed(3, 3)];
  // a replay at the middle of the run: what it cut off isn't there to compare
  await b.keyboard.press(shortcut("."));
  const playhead = b.getByRole("slider", { name: "Replay position, s" });
  await playhead.click();
  await waitFor("the playhead in the middle", async () => {
    const at = Number(await playhead.getAttribute("aria-valuenow"));
    return at > 1 && at < 2;
  });
  seen.push(await missed(4, 3));
  assert.deepEqual(seen, ["1 to 2 s", "2 to 2 s", "3 to 3 s", "4 to 3 s"]);
  assert.deepEqual(errors, []);
});
