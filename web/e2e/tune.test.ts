// End to end: Tune, for a PID of the flow. It opens from the bar over the PID, from its card and from Ctrl K, with the
// sliders where the gains are; Apply writes them, a variable's into the variable, and one Ctrl Z takes all of it back.
// With External gains on there is nothing to write. A plant that isn't linear is measured in a run, which leaves the
// file alone and can be stopped. The window fits a narrow Flow, with a plant of many terms too.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test, type TestContext } from "node:test";
import type { Page, WebSocketRoute } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import {
  BUILD,
  gateway,
  GATEWAY_TOKEN,
  missing,
  port,
  ROOT,
  spawnStation,
  stopAll,
  waitFor,
  waitForServer,
} from "./harness.ts";
import { button, left, live, move, node, taken, windows } from "./liveFixture.ts";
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

/** A new value for a variable of the flow, typed on the Variables card. */
async function setVariable(p: Page, name: string, value: string) {
  const row = p.locator(".var-row-head").filter({ hasText: name });
  if ((await row.getAttribute("aria-expanded")) !== "true") await row.click();
  const field = p.locator(".vedit label").filter({ hasText: "value" }).locator("input");
  await field.fill(value);
  await field.press("Enter");
  await waitFor(`${name} at ${value}`, async () => (await row.innerText()).includes(value));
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
  await waitFor("the block and its bar stand over the window", async () => {
    const [over, window] = await Promise.all([a.locator(".selection-dialog").boundingBox(), tune(a).boundingBox()]);
    return !!over && !!window && over.y + over.height <= window.y;
  });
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

test("a change while it measures, then Stop: the window goes on, and says why there is no plant", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  // the set point is a variable; as slow as the clock, so that it is still to swing when it is stopped
  const set = { ...tank.flow.nodes[0], params: { at: 1, value: { var: "level" } } };
  const { a } = await opened(t, {
    ...tank,
    flow: { ...tank.flow, nodes: [set, ...tank.flow.nodes.slice(1)] },
    variables: [{ name: "level", type: "number", value: 1.5, tunable: true }],
    run: { duration: 600, speed: 1 },
  });
  await fromBar(a);
  const key = (name: string) => tune(a).getByRole("button", { name, exact: true });
  await key("Measure").click();
  await key("Stop").waitFor();
  await setVariable(a, "level", "2");
  await key("Stop").click();
  await key("Stop").waitFor({ state: "detached" });
  await a.waitForTimeout(500); // as it settles
  assert.match(await tune(a).innerText(), /Stopped/);
  assert.equal(await key("Measure").count(), 1);
  assert.doesNotMatch(await tune(a).innerText(), /Looking at what it drives/);
  assert.equal(await slider(a, "Push").count(), 1);
});

/** The word that the plant is measured, held until it is let go; `asked`: the window's last request. */
function held() {
  let waiting: (() => void) | undefined;
  let asked = "";
  return {
    on: (m: string) => {
      if (m.includes('"tune.request"')) asked = m;
      return true;
    },
    /** The window has seen a change to the flow: it asked about the flow with it. */
    seen: (what: string, holds: (request: string) => boolean) => waitFor(what, () => holds(asked)),
    back: (m: string, page: WebSocketRoute) => {
      if (m.includes('"tune.measured"')) waiting = () => page.send(m);
      else page.send(m);
    },
    come: () => waitFor("the plant measured", () => !!waiting, 30_000),
    go: () => {
      waiting!();
      waiting = undefined;
    },
  };
}

test("a plant measured while the flow changed is thrown away, the window says so, and it is measured again", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const plant = held();
  const { a } = await between(t, plant.on, plant.back, tank);
  await fromBar(a);
  const measure = tune(a).getByRole("button", { name: "Measure", exact: true });
  await measure.click();
  await plant.come();
  await node(a, "outflow").locator(".plate").first().dblclick();
  const f = node(a, "outflow").locator('[aria-label="f"]');
  await f.selectText();
  await f.pressSequentially("0.5 * sqrt(max(x, 0))");
  await f.press("Enter");
  await plant.seen("the new outflow", (request) => request.includes("0.5 * sqrt"));
  plant.go();
  await tune(a).getByText("The flow changed while it measured: measure the plant again").waitFor();
  assert.equal(await slider(a, "Speed").count(), 0);
  await measure.click();
  await plant.come();
  plant.go();
  await slider(a, "Speed").waitFor();
  assert.match(await tune(a).innerText(), /measured: it explains/);
});

test("a note, a plot and a block's place change while it measures, and the plant stays", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const plant = held();
  const { a } = await between(
    t,
    plant.on,
    plant.back,
    flow(
      [
        ...tank.flow.nodes,
        { id: "words", type: "comment", params: { text: "A tank" }, pos: [-220, 0] },
        { id: "seen", type: "scope", pos: [1000, 0] },
      ],
      [...tank.flow.edges.map((e): [string, string] => [e.from.join("."), e.to.join(".")]), ["tank.y", "seen.in"]],
      { run: tank.run },
    ),
  );
  await fromBar(a);
  await tune(a).getByRole("button", { name: "Measure", exact: true }).click();
  await plant.come();
  await node(a, "words").locator(".flow-note").dblclick();
  const words = a.getByRole("textbox", { name: "Text of the note" });
  await words.fill("A tank that empties by itself");
  await words.press(shortcut("Enter"));
  await node(a, "seen").locator(".plate").first().click();
  await a.keyboard.press("Delete");
  await node(a, "seen").waitFor({ state: "detached" });
  await node(a, "words").getByText("A tank that empties by itself").waitFor();
  const from = await left(a, "target");
  const at = (await node(a, "target").locator(".plate").boundingBox())!;
  await a.mouse.move(at.x + at.width / 2, at.y + at.height / 2);
  await a.mouse.down();
  await a.mouse.move(at.x + at.width / 2 - 64, at.y + at.height / 2, { steps: 8 });
  await a.mouse.up();
  await waitFor("the block moved", async () => (await left(a, "target")) < from);
  plant.go();
  await slider(a, "Speed").waitFor();
  assert.match(await tune(a).innerText(), /measured: it explains/);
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

test("opening another flow while it measures ends the swing", { skip: missing, timeout: 120_000 }, async (t) => {
  // as slow as the clock, and ten minutes to go before it swings: the run ends because it is told to
  const { a, url, folder, errors, station } = await windows(t, { ...tank, run: { duration: 600, speed: 1 } });
  fs.writeFileSync(path.join(folder, "other.psf"), JSON.stringify(flow(motor({ kp: 0.4 }), LOOP)));
  const said: string[] = []; // the types of what the page told its station, and was told
  const heard: string[] = [];
  const type = (payload: string | Buffer) => String(JSON.parse(String(payload)).type);
  a.on("websocket", (ws) => {
    if (!ws.url().includes(`localhost:${station}`)) return; // the station's alone: the page's other sockets aren't JSON
    ws.on("framesent", (f) => said.push(type(f.payload)));
    ws.on("framereceived", (f) => typeof f.payload === "string" && heard.push(type(f.payload)));
  });
  await a.goto(url);
  await node(a, "controller").waitFor();
  await taken(a);
  t.after(() => assert.deepEqual(errors, []));
  await fromBar(a);
  await tune(a).getByRole("button", { name: "Measure", exact: true }).click();
  await tune(a).getByRole("button", { name: "Stop", exact: true }).waitFor();
  await a.locator(".ws-well").click(); // the folder's name shows the files
  await a.locator(".hub-fly .file-row").filter({ hasText: "other.psf" }).click();
  await tune(a).waitFor({ state: "detached" });
  // the station hears of the other flow first: the Stop still counts
  await waitFor("the Stop", () => said.includes("tune.stop"));
  // the page tells of the canvas's flow once more when that run has ended, so the first after the run counts
  const other = said.indexOf("flow.watch", said.indexOf("graph.run"));
  assert.ok(other >= 0 && other < said.indexOf("tune.stop"), said.join(" "));
  await waitFor("the run's end", () => heard.includes("run.finished"));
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

test("in a shared flow, a run that goes has the flow it took: Measure refuses one that another person changed", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  // two people, each behind a gateway that says who they are: a person's own other window is locked as theirs
  const shared = { PAPERBOAT_STATION_TOKEN: GATEWAY_TOKEN };
  const { a, b, url, station, errors } = await windows(t, { ...tank, run: { duration: 600, speed: 10 } }, shared);
  t.after(() => assert.deepEqual(errors, []));
  const sent: string[] = []; // the types of what A told its station
  a.on("websocket", (ws) => ws.on("framesent", (f) => sent.push(String(JSON.parse(String(f.payload)).type))));
  for (const [p, id, name, color] of [
    [a, "s-ada", "Ada", 1],
    [b, "s-grace", "Grace", 2],
  ] as const) {
    await p.goto(url.replace(`:${station}&`, `:${await gateway(t, station, id, name, color)}&`));
    await node(p, "controller").waitFor();
    await taken(p);
  }
  for (const p of [a, b]) await button(p, "Edit live").click();
  await Promise.all([a, b].map((p) => live(p, 2)));
  await a.keyboard.press(shortcut("r"));
  await a.locator(".run-status.status-running").waitFor();
  await fromBar(a);
  const measure = tune(a).getByRole("button", { name: "Measure", exact: true });
  await measure.waitFor();
  const outflow = async (f: string) => {
    await node(b, "outflow").locator(".plate").first().dblclick();
    const field = node(b, "outflow").locator('[aria-label="f"]');
    await field.fill(f);
    await field.press("Enter");
    await b.keyboard.press("Escape"); // the block's card lies over it
    await field.waitFor({ state: "hidden" });
  };
  // the other person empties the tank faster: A's screen has that, A's run doesn't
  await outflow("0.5 * sqrt(max(x, 0))");
  await waitFor("the change on A's screen", async () => (await node(a, "outflow").innerText()).includes("0.5"));
  await measure.click();
  await tune(a).getByText("The flow changed since the run started. Stop the run, then measure again.").waitFor();
  assert.ok(!sent.includes("tune.measure"), sent.join(" "));
  assert.equal(await tune(a).getByRole("button", { name: "Stop", exact: true }).count(), 0);
  assert.equal(await apply(a).count(), 0);
  // back as the run has it, it can be measured in that run
  await outflow("0.3 * sqrt(max(x, 0))");
  await waitFor("it is back", async () => (await node(a, "outflow").innerText()).includes("0.3"));
  await measure.click();
  await tune(a)
    .getByText(/measured: it explains/)
    .waitFor({ timeout: 60_000 });
  assert.equal(sent.filter((type) => type === "tune.measure").length, 1);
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

test("in a narrow window it fits the window, with a plant of many terms", {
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
        room = new DOMRect(0, 0, innerWidth, innerHeight);
      const line = e.querySelector(".tune-plant > span")!;
      return {
        inside: own.left >= room.left && own.right <= room.right && own.top >= room.top && own.bottom <= room.bottom,
        spill: [e, line].map((x) => x.scrollWidth - x.clientWidth),
        // what a person sets and presses is in sight at once
        shown: [...e.querySelectorAll(".pb-slider, .dialog-actions .key")].map((x) => {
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
      const body = e.querySelector(".pb-float-body")!.getBoundingClientRect();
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

test("in Commander the legend of the sample times stays on the canvas while Tune is open", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a } = await opened(t, flow(motor({ kp: 0.4, ki: 0.8 }), LOOP));
  await a.getByText("Commander", { exact: true }).click();
  await a.locator(".menubar .menu-title").filter({ hasText: "View" }).click();
  await a.locator(".menu .menu-item").filter({ hasText: "Sample times" }).click();
  const legend = a.getByRole("note", { name: "Sample times" });
  await legend.waitFor();
  // from the canvas's top right corner
  const corner = () =>
    legend.evaluate((e) => {
      const own = e.getBoundingClientRect(),
        canvas = document.querySelector(".pg-flow .flow-canvas")!.getBoundingClientRect();
      return [own.top - canvas.top, canvas.right - own.right].map(Math.round);
    });
  assert.deepEqual(await corner(), [12, 12]);
  await fromBar(a);
  await slider(a, "Speed").waitFor();
  await a.waitForTimeout(400);
  if (process.env.SHOTS) await a.screenshot({ path: `${process.env.SHOTS}/legend.png` });
  assert.deepEqual(await corner(), [12, 12]);
  // it lets clicks through to what lies under it, and a double click there is none on the empty canvas
  const quick = a.getByPlaceholder("Add a block here");
  const box = (await legend.boundingBox())!;
  await a.mouse.dblclick(box.x + box.width / 2, box.y + box.height / 2);
  await a.waitForTimeout(300);
  assert.equal(await quick.count(), 0);
  // (the empty canvas's is)
  await a.locator(".pg-flow .react-flow__pane").dblclick({ position: { x: 20, y: 20 } });
  await quick.waitFor();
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
  seed = flow(motor({ kp: 0.4, ki: 0.8 }), LOOP),
) {
  const w = await windows(t, seed);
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

const stiff = flow(motor({ kp: { var: "stiff" }, ki: 0.8 }), LOOP, {
  variables: [{ name: "stiff", type: "number", value: 0.4 }],
});

test("a request that gets no answer gives way to the next one", { skip: missing, timeout: 120_000 }, async (t) => {
  let asked = 0;
  const { a } = await between(
    t,
    (m) => !m.includes('"tune.request"') || ++asked > 2, // the first two are lost
    (m, page) => page.send(m),
    stiff,
  );
  await fromBar(a);
  await waitFor("the first question", () => asked === 1);
  // a change while it is still waited for goes once it is slow
  await setVariable(a, "stiff", "0.5");
  await waitFor("the second", () => asked === 2, 15_000);
  // and one after that goes at once
  await a.waitForTimeout(6500);
  await setVariable(a, "stiff", "0.6");
  await waitFor("the third", () => asked === 3, 3000);
  await slider(a, "Speed").waitFor();
  assert.equal(await gains(a), "kp 0.6\nki 0.8");
  assert.doesNotMatch(await tune(a).innerText(), /hasn't answered yet/);
});

test("a station from before Tune is called too old", { skip: missing, timeout: 120_000 }, async (t) => {
  let asked = 0;
  const { a } = await between(
    t,
    (m, page) => {
      if (!m.includes('"tune.request"')) return true;
      asked++;
      // what a station that doesn't know a message says
      page.send(JSON.stringify({ type: "log", level: "warn", text: "unknown message: tune.request" }));
      return false;
    },
    (m, page) => page.send(m),
    stiff,
  );
  await fromBar(a);
  await tune(a)
    .getByText(/too old for Tune/)
    .waitFor();
  assert.equal(await slider(a, "Speed").count(), 0);
  // and it holds nothing back: the next question goes
  await setVariable(a, "stiff", "0.6");
  await waitFor("the next question", () => asked === 2);
});

// ── what the window holds belongs to the flow, the station's objects and the station's build ──

/** The test station with an object of its own (engine/tests/replacement-station): x' = u - k x, which no wire reads. */
const TINY = path.join(BUILD, "tests/paperboat_replacement_station");
const noTiny = missing || (!fs.existsSync(TINY) && "no replacement station (PAPERBOAT_BUILD_TESTS)");
const tiny = flow(
  [
    { id: "target", type: "step", params: { at: 1, value: 1 }, pos: [0, 0] },
    { id: "error", type: "sum", params: { signs: "+-" }, pos: [216, 0] },
    { id: "controller", type: "pid", params: { kp: 1, ki: 0.5, u_min: -10, u_max: 10 }, pos: [440, 0] },
    { id: "tiny-1", type: "tiny", pos: [636, 0] },
  ],
  [
    ["target.y", "error.a"],
    ["tiny-1.y", "error.b"],
    ["error.y", "controller.e"],
    ["controller.u", "tiny-1.u"],
  ],
  { station: { name: "tiny" }, run: { duration: 4, speed: 0 } },
);

/** That station started with its object's graph as the Station page, and a window on it. */
async function onTiny(t: TestContext) {
  const w = await windows(t, tiny);
  const descriptor = path.join(w.folder, "tiny.toml");
  const own = fs.readFileSync(path.join(ROOT, "engine/tests/replacement-station/descriptor.toml"), "utf8");
  // with the Sum's toolkit, and the Station page showing the object's card
  const ours = own
    .replace('"continuous"]', '"continuous", "math"]')
    .replace("[station]\n", '[station]\nview = "graph"\n');
  fs.writeFileSync(descriptor, ours);
  const at = await port();
  const station = spawnStation(at, w.folder, w.env, TINY, ["--descriptor", descriptor]);
  t.after(() => stopAll([station]));
  await waitForServer(at);
  await w.a.goto(`${w.base}/?station=ws://localhost:${at}&open=one:same.psf`);
  await node(w.a, "controller").waitFor();
  await taken(w.a);
  t.after(() => assert.deepEqual(w.errors, []));
  return w;
}

test("a station object's value changes: what was measured goes, and it is asked again", {
  skip: noTiny,
  timeout: 180_000,
}, async (t) => {
  const { a } = await onTiny(t);
  await fromBar(a);
  const measure = tune(a).getByRole("button", { name: "Measure", exact: true });
  const measured = async () => {
    await measure.click();
    await tune(a)
      .getByText(/measured: it explains/)
      .waitFor();
    await slider(a, "Speed").waitFor();
  };
  const gone = async () => {
    await measure.waitFor();
    assert.doesNotMatch(await tune(a).innerText(), /measured: it explains/);
    assert.equal(await apply(a).count(), 0);
  };
  await measured();
  await a.getByRole("button", { name: "Station", exact: true }).click();
  const k = a.locator('.pg-station .react-flow__node[data-id="tiny-1"]').getByLabel("k", { exact: true });
  await k.fill("3");
  await k.press("Enter");
  await a.getByRole("button", { name: "Flow", exact: true }).click();
  await gone();
});

test("the station restarts: what was measured goes, for it may run another build", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a } = await opened(t, tank);
  await fromBar(a);
  const measure = tune(a).getByRole("button", { name: "Measure", exact: true });
  await measure.click();
  await tune(a)
    .getByText(/measured: it explains/)
    .waitFor();
  await a.locator(".menubar .menu-title").filter({ hasText: "Run" }).click();
  await a.locator(".menu .menu-item").filter({ hasText: "Restart station" }).click();
  await measure.waitFor({ timeout: 60_000 }); // the station starts again
  assert.doesNotMatch(await tune(a).innerText(), /measured: it explains/);
  assert.equal(await apply(a).count(), 0);
});

test("why there is no plant is said of the flow it was measured in, and only where Measure is offered", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a } = await opened(t, { ...tank, run: { duration: 600, speed: 1 } });
  await fromBar(a);
  await tune(a).getByRole("button", { name: "Measure", exact: true }).click();
  await tune(a).getByRole("button", { name: "Stop" }).click();
  const stopped = tune(a).getByText("Stopped");
  await stopped.waitFor();
  await node(a, "controller").locator(".plate").click();
  await a.keyboard.press(shortcut("/")); // comment the PID out
  await tune(a)
    .getByText(/is commented out/)
    .waitFor();
  assert.equal(await stopped.count(), 0);
  assert.equal(
    await tune(a)
      .getByRole("button", { name: /^Measure/ })
      .count(),
    0,
  );
});

test("Apply is grey until the station has answered for the flow as it is", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  let hold = false;
  const kept: (() => void)[] = [];
  const { a } = await between(
    t,
    () => true,
    (m, page) => void (hold && m.includes('"tune.result"') ? kept.push(() => page.send(m)) : page.send(m)),
  );
  await fromBar(a);
  await slider(a, "Speed").press("ArrowRight");
  await waitFor("gains to apply", () => apply(a).isEnabled());
  hold = true;
  await node(a, "motor").locator(".plate").first().dblclick();
  const den = node(a, "motor").locator('[aria-label="den"]');
  await den.fill("1 12 40");
  await den.press("Enter");
  await waitFor("the answer on its way", () => kept.length === 1);
  assert.ok(await apply(a).isDisabled());
  assert.equal(await apply(a).getAttribute("title"), "The station hasn't answered yet");
  hold = false;
  kept[0]();
  await waitFor("the answer", () => apply(a).isEnabled());
});

test("a frame renamed and folded, and a subsystem moved, keep what was measured", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a } = await opened(t, {
    ...tank,
    flow: {
      ...tank.flow,
      groups: [
        { id: "vessel", kind: "subsystem", label: "Vessel", nodes: ["tank", "outflow"], collapsed: true },
        { id: "round", kind: "visual", label: "Asked", nodes: ["target", "error"] },
      ],
    },
  });
  await fromBar(a);
  await tune(a).getByRole("button", { name: "Measure", exact: true }).click();
  await slider(a, "Speed").waitFor();
  const before = await left(a, "vessel");
  await move(a, "vessel", 40, 60);
  await waitFor("it moved", async () => (await left(a, "vessel")) !== before);
  await node(a, "round").getByRole("textbox", { name: "Frame name" }).fill("What is asked");
  await node(a, "round").getByRole("button", { name: "Collapse" }).click();
  await a.waitForTimeout(600);
  assert.match(await tune(a).innerText(), /measured: it explains/);
  assert.equal(await slider(a, "Speed").count(), 1);
});
