// End to end: Tune, for a PID of the flow. It opens from the bar over the PID, from its card and from Ctrl K, with the
// sliders where the gains are; Apply writes them, a variable's into the variable, and one Ctrl Z takes all of it back.
// With External gains on there is nothing to write. A plant that isn't linear is measured in a run, which leaves the
// file alone and can be stopped. The window fits a narrow Flow, with a plant of many terms too.
import assert from "node:assert/strict";
import fs from "node:fs";
import { test, type TestContext } from "node:test";
import type { Page, WebSocketRoute } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import { missing, waitFor } from "./harness.ts";
import { button, live, node, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

type Nodes = StationFlow["flow"]["nodes"];
const flow = (nodes: Nodes, wires: [string, string][], more: Partial<StationFlow> = {}): StationFlow => ({
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes,
    edges: wires.map(([from, to]) => ({
      from: from.split(".") as [string, string],
      to: to.split(".") as [string, string],
    })),
  },
  ...more,
});
const LOOP: [string, string][] = [
  ["target.y", "error.a"],
  ["motor.y", "error.b"],
  ["error.y", "controller.e"],
  ["controller.u", "motor.u"],
];
const motor = (pid: Nodes[number]["params"], num = "400", den = "1 12 20"): Nodes => [
  { id: "target", type: "step", params: { at: 1, value: 100 }, pos: [0, 0] },
  { id: "error", type: "sum", params: { signs: "+-" }, pos: [216, 0] },
  { id: "controller", type: "pid", params: { u_min: -24, u_max: 24, ...pid }, pos: [440, 0] },
  { id: "motor", type: "transfer_fn", params: { num, den }, pos: [636, 0] },
];
/** A tank that empties by the root of its level. */
const tank = flow(
  [
    { id: "target", type: "step", params: { at: 1, value: 1.5 }, pos: [0, 0] },
    { id: "error", type: "sum", params: { signs: "+-" }, pos: [200, 0] },
    { id: "controller", type: "pid", params: { kp: 1, ki: 0.1, u_min: 0, u_max: 1 }, pos: [416, 0] },
    { id: "balance", type: "sum", params: { signs: "+-" }, pos: [600, 0] },
    { id: "tank", type: "integrator", pos: [808, 0] },
    { id: "outflow", type: "function", params: { f: "0.3 * sqrt(max(x, 0))" }, pos: [752, 180] },
  ],
  [
    ["target.y", "error.a"],
    ["tank.y", "error.b"],
    ["error.y", "controller.e"],
    ["controller.u", "balance.a"],
    ["outflow.y", "balance.b"],
    ["balance.y", "tank.u"],
    ["tank.y", "outflow.x"],
  ],
  { run: { duration: 24, speed: 0 } },
);

const tune = (p: Page) => p.getByRole("dialog", { name: "Tune controller" });
const slider = (p: Page, name: string) => tune(p).getByRole("slider", { name });
const apply = (p: Page) => tune(p).getByRole("button", { name: "Apply" });
const gains = (p: Page) => tune(p).locator(".tune-gains").innerText();
const under = (p: Page) => node(p, "controller").innerText();
/** The last column of the table, by its row. */
const tuned = (p: Page, row: string) => tune(p).locator("tr").filter({ hasText: row }).locator("td").last().innerText();

async function opened(t: TestContext, seed: StationFlow, more = "") {
  const w = await windows(t, seed);
  await w.a.goto(w.url + more);
  await node(w.a, "controller").waitFor();
  await taken(w.a);
  t.after(() => assert.deepEqual(w.errors, []));
  return w;
}
/** Its window, from the bar over the picked PID, once it has its first answer. */
async function fromBar(p: Page) {
  await node(p, "controller").locator(".plate").click();
  await p.locator(".selection-dialog").getByRole("button", { name: "Tune", exact: true }).click();
  await tune(p).waitFor();
}

test("Tune opens three ways on the present gains; Apply writes them and one Ctrl Z takes them back", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a } = await opened(
    t,
    flow(motor({ kp: { var: "stiff" }, ki: 0.8 }), LOOP, {
      variables: [{ name: "stiff", type: "number", value: 0.4 }],
    }),
  );
  const stiff = () => a.locator(".var-row-head").filter({ hasText: "stiff" }).innerText();
  // from the bar: nothing has moved, so there is nothing to apply
  await fromBar(a);
  await slider(a, "Speed").waitFor();
  assert.equal(await gains(a), "kp 0.4\nki 0.8");
  assert.equal(await tuned(a, "Phase margin"), "43°");
  assert.ok(await apply(a).isDisabled());
  assert.match(await tune(a).innerText(), /Plant 400 \/\s\(s² \+\s12s \+\s20\), read from the flow/);
  await a.keyboard.press("Escape");
  await tune(a).waitFor({ state: "detached" });
  // from its card
  await node(a, "controller").locator(".plate").dblclick();
  await node(a, "controller").getByRole("button", { name: "tune", exact: true }).click();
  await slider(a, "Speed").waitFor();
  await tune(a).getByRole("button", { name: "Close" }).first().click();
  await tune(a).waitFor({ state: "detached" });
  // from Ctrl K, with nothing picked: the flow has one PID
  await a.locator(".pg-flow .react-flow__pane").click({ position: { x: 20, y: 300 } });
  await a.keyboard.press(shortcut("k"));
  await a.locator(".search input").fill("pidTuner");
  await a.locator(".search-row").filter({ hasText: "Tune a PID" }).first().waitFor();
  await a.keyboard.press("Enter");
  await slider(a, "Speed").waitFor();

  // slower and calmer, by the keyboard as a person can
  await slider(a, "Speed").focus();
  for (let i = 0; i < 25; i++) await a.keyboard.press("ArrowLeft");
  await waitFor("a slower loop", async () => Number.parseFloat(await tuned(a, "90 % after")) > 0.25);
  await slider(a, "Damping").focus();
  for (let i = 0; i < 40; i++) await a.keyboard.press("ArrowRight");
  await waitFor("a calmer loop", async () => Number.parseFloat(await tuned(a, "Phase margin")) > 60);
  const said = /^kp 0\.4 → ([\d.]+)\nki 0\.8 → ([\d.]+)$/.exec(await gains(a));
  assert.ok(said, await gains(a));
  assert.match(await tune(a).locator(".tune-notes").innerText(), /Apply changes the variable stiff/);
  assert.match(await stiff(), /0\.4/, "nothing changes before Apply");

  await apply(a).click();
  await waitFor("the variable has its gain", async () => (await stiff()).includes(said[1]));
  await waitFor("the PID has the other", async () => (await under(a)).includes(said[2]));
  await waitFor("both are the present ones", async () => (await gains(a)) === `kp ${said[1]}\nki ${said[2]}`);
  assert.ok(await apply(a).isDisabled());
  await waitFor("the focus is still the window's", () => tune(a).evaluate((e) => e.contains(document.activeElement)));
  // the key goes to the flow, though the window has the focus
  await a.keyboard.press(shortcut("z"));
  await waitFor("both are back", async () => (await gains(a)) === "kp 0.4\nki 0.8");
  assert.match(await stiff(), /0\.4/);
});

test("with External gains on, Tune shows its answer and says where the gains come from", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a } = await opened(
    t,
    flow(
      [
        ...motor({ external_gains: true }),
        { id: "table", type: "constant", params: { value: 0.4 }, pos: [216, 200] },
        { id: "slow", type: "constant", params: { value: 0.8 }, pos: [216, 320] },
      ],
      [...LOOP, ["table.y", "controller.kp"], ["slow.y", "controller.ki"]],
    ),
  );
  await fromBar(a);
  await slider(a, "Speed").waitFor();
  assert.match(await tune(a).locator(".tune-notes").innerText(), /over wires, from table, slow/);
  assert.equal(await gains(a), "kp 0.4\nki 0.8");
  assert.equal(await apply(a).count(), 0);
});

test("a plant that isn't linear is measured in a run, which can be stopped, and the file stays", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a, file } = await opened(t, tank);
  const before = fs.readFileSync(file, "utf8");
  await fromBar(a);
  const measure = tune(a).getByRole("button", { name: "Measure", exact: true });
  await measure.waitFor();
  assert.match(await tune(a).innerText(), /outflow.*is not linear.*The PID can measure what it drives/);
  assert.equal(await tune(a).locator(".tune-plot").count(), 0);
  assert.equal(await gains(a), "runs 24 s, then measures, then stops");
  assert.equal(await a.locator(".run-status.status-running").count(), 0, "nothing moves by itself");

  // it runs as fast as it can: the plant is there at once, and the sliders with it
  await measure.click();
  await slider(a, "Speed").waitFor();
  assert.match(await tune(a).innerText(), /Plant 1 \/\s\(s \+\s0\.12\d*\), measured: it explains (99|100)/);
  assert.equal(await gains(a), "kp 1\nki 0.1");
  await slider(a, "Speed").focus();
  await a.keyboard.press("Home");
  await waitFor("other gains", async () => (await gains(a)).includes("→"));
  // the measured plant stays through Apply and its undo
  await apply(a).click();
  await waitFor("they are the PID's", async () => !(await gains(a)).includes("→"));
  assert.match(await tune(a).innerText(), /measured: it explains/);
  await a.keyboard.press(shortcut("z"));
  await waitFor("and back", async () => (await gains(a)) === "kp 1\nki 0.1");
  assert.match(await tune(a).innerText(), /measured: it explains/);
  assert.equal(fs.readFileSync(file, "utf8"), before);
});

test("a measured plant goes with a change to the flow that isn't Apply's own", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a } = await opened(t, tank);
  await fromBar(a);
  await tune(a).getByRole("button", { name: "Measure", exact: true }).click();
  await slider(a, "Speed").waitFor();
  await slider(a, "Speed").focus();
  await a.keyboard.press("Home");
  await waitFor("other gains", async () => (await gains(a)).includes("→"));
  await apply(a).click();
  await waitFor("they are the PID's", async () => !(await gains(a)).includes("→"));
  assert.match(await tune(a).innerText(), /measured: it explains/);
  // another tank
  await node(a, "outflow").locator(".plate").first().dblclick();
  const f = node(a, "outflow").locator('[aria-label="f"]');
  await f.selectText();
  await f.pressSequentially("0.9 * sqrt(max(x, 0))");
  await f.press("Enter");
  await tune(a).getByRole("button", { name: "Measure", exact: true }).waitFor();
  assert.doesNotMatch(await tune(a).innerText(), /measured: it explains/);
});

test("gains kept in variables that can be moved during a run are asked about again", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a } = await opened(
    t,
    flow(motor({ kp: { var: "stiff" }, ki: { var: "quick" } }), LOOP, {
      variables: [
        { name: "stiff", type: "number", value: 0.4, tunable: true, min: 0, max: 40 },
        { name: "quick", type: "number", value: 0.8, tunable: true, min: 0, max: 80 },
      ],
    }),
  );
  await fromBar(a);
  await slider(a, "Speed").waitFor();
  await slider(a, "Speed").focus();
  for (let i = 0; i < 25; i++) await a.keyboard.press("ArrowLeft");
  await waitFor("other gains", async () => /kp.*→.*\nki.*→/.test(await gains(a)));
  await apply(a).click();
  await waitFor("they are the present ones", async () => !(await gains(a)).includes("→"));
  assert.ok(await apply(a).isDisabled());
  await a.keyboard.press(shortcut("z"));
  await waitFor("and back", async () => (await gains(a)) === "kp 0.4\nki 0.8");
});

test("Stop, and closing the window, end the swing", { skip: missing, timeout: 180_000 }, async (t) => {
  // as slow as the clock, and ten minutes to go before it swings: the run ends because it is told to
  const { a } = await opened(t, { ...tank, run: { duration: 600, speed: 1 } });
  await fromBar(a);
  const key = (name: string) => tune(a).getByRole("button", { name, exact: true });
  await key("Measure").click();
  await key("Stop").waitFor();
  assert.match(await gains(a), /then it swings|waiting for the run/);
  await key("Stop").click();
  await key("Measure again").or(key("Measure")).waitFor();
  assert.equal(await key("Stop").count(), 0);
  await a.locator(".run-status.status-running").waitFor({ state: "detached" });
  await key("Measure again").or(key("Measure")).click();
  await key("Stop").waitFor();
  await a.keyboard.press("Escape");
  await tune(a).waitFor({ state: "detached" });
  await a.locator(".run-status.status-running").waitFor({ state: "detached" });
});

test("Measure is there only for a plant that a run can measure", { skip: missing, timeout: 120_000 }, async (t) => {
  const wires = tank.flow.edges.filter((e) => e.to.join(".") !== "controller.e");
  const { a } = await opened(t, { ...tank, flow: { ...tank.flow, edges: wires } });
  await fromBar(a);
  await tune(a).getByText("Nothing is wired into the error e").waitFor();
  assert.equal(
    await tune(a)
      .getByRole("button", { name: /^Measure/ })
      .count(),
    0,
  );
  assert.equal(await slider(a, "Push").count(), 0);
  assert.doesNotMatch(await tune(a).innerText(), /can measure what it drives|then measures/);
});

test("during a run Measure swings in that run, and Stop ends only the swing", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a } = await opened(t, { ...tank, run: { duration: 600, speed: 10 } });
  const running = a.locator(".run-status.status-running");
  await a.keyboard.press(shortcut("r"));
  await running.waitFor();
  await fromBar(a);
  // the level stands still by then
  const time = () => a.locator(".notch-peek").innerText();
  await waitFor("40 s of the run", async () => Number.parseFloat(await time()) > 40);
  await tune(a).getByRole("button", { name: "Measure", exact: true }).click();
  const stop = tune(a).getByRole("button", { name: "Stop", exact: true });
  await stop.click();
  await stop.waitFor({ state: "detached" });
  assert.equal(await running.count(), 1);
  // the same run goes on, past where it was
  const then = Number.parseFloat(await time());
  await waitFor("the run going on", async () => Number.parseFloat(await time()) > then + 1);
});

test("while your run goes, Apply refuses what the Variables card refuses, in its words", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a } = await opened(
    t,
    flow(motor({ kp: { var: "stiff" }, ki: { var: "quick" } }), LOOP, {
      variables: [
        { name: "stiff", type: "number", value: 0.4, tunable: true, min: 0, max: 40 },
        { name: "quick", type: "number", value: 0.8 },
      ],
      run: { duration: 600, speed: 1 },
    }),
  );
  const running = a.locator(".run-status.status-running");
  await a.keyboard.press(shortcut("r"));
  await running.waitFor();
  await fromBar(a);
  await slider(a, "Speed").focus();
  for (let i = 0; i < 25; i++) await a.keyboard.press("ArrowLeft");
  await waitFor("other gains", async () => /kp.*→.*\nki.*→/.test(await gains(a)));
  assert.ok(await apply(a).isDisabled());
  assert.equal(await apply(a).getAttribute("title"), "Not tunable: it changes after the run");
});

test("Tune takes Julix's variables, and asks again when one that the flow names changes", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, station } = await opened(t, flow(motor({ kp: { var: "stiff" }, ki: 0.8 }), LOOP));
  const julix = new WebSocket(`ws://127.0.0.1:${station}`);
  await new Promise((ok, no) => {
    julix.onopen = ok;
    julix.onerror = no;
  });
  t.after(() => julix.close());
  const give = (value: number) =>
    julix.send(
      JSON.stringify({ type: "variables.set", source: "julix", variables: [{ name: "stiff", type: "number", value }] }),
    );
  give(0.4);
  await a.locator('.var-group[aria-label="From Julix"]').waitFor();
  await fromBar(a);
  await waitFor("Julix's gain", async () => (await gains(a)) === "kp 0.4\nki 0.8");
  give(0.6);
  await waitFor("the new one", async () => (await gains(a)) === "kp 0.6\nki 0.8");
});

test("in a shared flow Apply reaches the others, whose own window follows", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, b, url } = await opened(
    t,
    flow(motor({ kp: { var: "stiff" }, ki: 0.8 }), LOOP, {
      variables: [{ name: "stiff", type: "number", value: 0.4 }],
    }),
  );
  await b.goto(url);
  await node(b, "controller").waitFor();
  await taken(b);
  for (const p of [a, b]) await button(p, "Edit live").click();
  await Promise.all([a, b].map((p) => live(p, 2)));
  for (const p of [a, b]) {
    await fromBar(p);
    await slider(p, "Speed").waitFor();
  }
  await slider(a, "Speed").focus();
  for (let i = 0; i < 30; i++) await a.keyboard.press("ArrowLeft");
  await waitFor("other gains", async () => /kp.*→.*\nki.*→/.test(await gains(a)));
  await apply(a).click();
  await waitFor("they are the PID's", async () => !(await gains(a)).includes("→"));
  const now = await gains(a);
  assert.notEqual(now, "kp 0.4\nki 0.8");
  await waitFor("the other window has them", async () => (await gains(b)) === now);
});

test("an example's PID can be tuned, and there is no Apply", { skip: missing, timeout: 120_000 }, async (t) => {
  const { a } = await opened(t, flow(motor({ kp: 0.4, ki: 0.8 }), LOOP), "&example=simplicial/00-loop&name=00%20Loop");
  await fromBar(a);
  await slider(a, "Speed").focus();
  await a.keyboard.press("Home");
  await waitFor("other gains", async () => (await gains(a)).includes("→"));
  assert.equal(await apply(a).count(), 0);
  assert.match(await tune(a).locator(".tune-notes").innerText(), /read-only/);
});

test("in a narrow window it fits the Flow, with a plant of many terms", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a } = await opened(
    t,
    flow(
      [
        ...motor({ kp: 0.4, ki: 0.8 }, "123.456 789.12 3456.7", "1 23.4567 345.678 4567.89 5678.9"),
        { id: "pipe", type: "transport_delay", params: { delay: 0.05 }, pos: [636, 200] },
      ],
      [...LOOP.filter(([, to]) => to !== "error.b"), ["motor.y", "pipe.u"], ["pipe.y", "error.b"]],
    ),
  );
  for (const width of [1440, 900, 640]) {
    await a.setViewportSize({ width, height: 800 });
    await fromBar(a);
    await slider(a, "Speed").waitFor();
    await a.waitForTimeout(400);
    const box = await tune(a).evaluate((e) => {
      const own = e.getBoundingClientRect(),
        room = e.closest(".page-body")!.getBoundingClientRect();
      const line = e.querySelector(".tune-plant > span")!;
      return {
        inside: own.left >= room.left && own.right <= room.right && own.top >= room.top && own.bottom <= room.bottom,
        spill: [e, line].map((x) => x.scrollWidth - x.clientWidth),
        // what a person sets and presses is in sight at once
        shown: [...e.querySelectorAll(".pb-slider, .tune-foot .key")].map((x) => {
          const at = x.getBoundingClientRect(),
            hit = document.elementFromPoint(at.x + at.width / 2, at.y + at.height / 2);
          return !!hit && e.contains(hit) && at.bottom <= own.bottom;
        }),
        text: (line as HTMLElement).innerText,
      };
    });
    if (process.env.SHOTS) await a.screenshot({ path: `${process.env.SHOTS}/narrow-${width}.png` });
    assert.deepEqual([width, box.inside, ...box.spill.map((v) => v <= 0)], [width, true, true, true]);
    assert.deepEqual(box.shown, [true, true, true, true]);
    assert.match(box.text, /5679\) after\s0\.05 s, read from the flow$/);
    await a.keyboard.press("Escape");
    await tune(a).waitFor({ state: "detached" });
    await a.keyboard.press("Escape");
  }
});

test("in Commander, where the Flow is short, both plots are seen whole", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a } = await opened(t, flow(motor({ kp: 0.4, ki: 0.8 }), LOOP));
  for (const [width, height] of [
    [1440, 900],
    [1280, 800],
  ] as const) {
    await a.setViewportSize({ width, height });
    await a.getByText("Commander", { exact: true }).click();
    await fromBar(a);
    await slider(a, "Speed").waitFor();
    await a.waitForTimeout(400);
    const seen = await tune(a).evaluate((e) => {
      const body = e.querySelector(".tune-body")!.getBoundingClientRect();
      return [...e.querySelectorAll(".tune-plot")].map((x) => {
        const at = x.getBoundingClientRect();
        // a few pixels of the lower one's blank foot may be under the fold
        return at.top >= body.top && at.bottom <= body.bottom + 12 && at.height > 100;
      });
    });
    if (process.env.SHOTS) await a.screenshot({ path: `${process.env.SHOTS}/commander-${width}.png` });
    assert.deepEqual([width, ...seen], [width, true, true]);
    await a.keyboard.press("Escape");
    await tune(a).waitFor({ state: "detached" });
    await a.keyboard.press("Escape");
  }
});

test("after a reload during your own run, Measure says why it can't be pressed", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, url } = await opened(t, { ...tank, run: { duration: 600, speed: 1 } });
  const running = a.locator(".run-status.status-running");
  await a.keyboard.press(shortcut("r"));
  await running.waitFor();
  await a.goto(url); // the window again, on the same flow, while the run goes on
  await node(a, "controller").waitFor();
  await running.waitFor();
  await fromBar(a);
  const measure = tune(a).getByRole("button", { name: "Measure", exact: true });
  await measure.waitFor();
  assert.ok(await measure.isDisabled());
  assert.match((await measure.getAttribute("title")) ?? "", /didn't start the run/);
  assert.doesNotMatch(await tune(a).innerText(), /then measures/);
});

test("with no gains found, the greyed Apply says so", { skip: missing, timeout: 120_000 }, async (t) => {
  // unstable as it is, and no PI with 60° of phase margin keeps its resonance below 1
  const nodes: Nodes = [
    ...motor({ kp: 5, ki: 1 }, "1", "1 1.02 1.02 1"),
    { id: "pipe", type: "transport_delay", params: { delay: 0.2 }, pos: [636, 200] },
  ];
  const wires: [string, string][] = [
    ...LOOP.filter(([, to]) => to !== "error.b"),
    ["motor.y", "pipe.u"],
    ["pipe.y", "error.b"],
  ];
  const { a } = await opened(t, flow(nodes, wires));
  await fromBar(a);
  await tune(a)
    .getByText(/No PI was found/)
    .waitFor();
  assert.ok(await apply(a).isDisabled());
  assert.equal(await apply(a).getAttribute("title"), "No gains were found");
});

/** A window whose station's messages pass through `back`, and the page's through `on`. */
async function between(
  t: TestContext,
  on: (message: string, page: WebSocketRoute) => boolean,
  back: (message: string, page: WebSocketRoute) => void,
) {
  const w = await windows(t, flow(motor({ kp: 0.4, ki: 0.8 }), LOOP));
  await w.a.routeWebSocket(/\/\/localhost:\d+/, (page) => {
    const station = page.connectToServer();
    page.onMessage((m) => {
      if (typeof m !== "string" || on(m, page)) station.send(m);
    });
    station.onMessage((m) => (typeof m === "string" ? back(m, page) : page.send(m)));
  });
  await w.a.goto(w.url);
  await node(w.a, "controller").waitFor();
  await taken(w.a);
  return w;
}

test("a station that is slow to answer is waited for", { skip: missing, timeout: 120_000 }, async (t) => {
  const { a } = await between(
    t,
    () => true,
    (m, page) => void (m.includes('"tune.result"') ? setTimeout(() => page.send(m), 8000) : page.send(m)),
  );
  await fromBar(a);
  await tune(a)
    .getByText(/hasn't answered yet/)
    .waitFor();
  assert.doesNotMatch(await tune(a).innerText(), /too old|before Simplicial/);
  await slider(a, "Speed").waitFor();
  assert.doesNotMatch(await tune(a).innerText(), /hasn't answered yet/);
});

test("a station from before Tune is called too old", { skip: missing, timeout: 120_000 }, async (t) => {
  const { a } = await between(
    t,
    (m, page) => {
      if (!m.includes('"tune.request"')) return true;
      // what a station that doesn't know a message says
      page.send(JSON.stringify({ type: "log", level: "warn", text: "unknown message: tune.request" }));
      return false;
    },
    (m, page) => page.send(m),
  );
  await fromBar(a);
  await tune(a)
    .getByText(/too old for Tune/)
    .waitFor();
  assert.equal(await slider(a, "Speed").count(), 0);
});
