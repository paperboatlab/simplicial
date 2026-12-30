// A flow made on another station, opened on the window's own: the question "Another station" and its "Open on …", on a
// hub with Motor speed (on the scratchpad) and a stand-in motor rig (engine/tests/motor_rig.hpp), whose D9 and D2 the
// flow's pin blocks find by their names. The flow is changed, and only a Save writes the station into its file.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import { removeTemp, tempDir, waitFor } from "./harness.ts";
import { hubCli, packStation, Services, skip } from "./stationFixture.ts";
import { shortcut } from "./shortcuts.ts";

const RIG = `domain = "rigs"
import = ["base", "board", "math", "continuous", "pins"]

[station]
objects = [{ id = "motor_rig-1", type = "motor_rig" }]

[graph]
nodes = [{ id = "motor_rig-1", type = "motor_rig", pos = [200, 0] }]
edges = []
`;

/** Motor speed: a PID holds 10 rad/s through a PWM output on D9, measured by an encoder on D2 and D3; on the
 *  scratchpad the motor behind the pins is the flow's own. `h_max` is a station's variable that no station here has. */
const MOTOR_SPEED = {
  paperboat: 1,
  station: { name: "scratchpad" },
  overrides: { variables: { h_max: 2 } },
  flow: {
    nodes: [
      { id: "target", type: "constant", params: { value: 10 }, pos: [0, 0] },
      { id: "error", type: "sum", params: { signs: "+-" }, pos: [160, 0] },
      { id: "pid", type: "pid", params: { kp: 0.03, ki: 0.5, u_min: 0, u_max: 1 }, pos: [300, 0] },
      { id: "drive", type: "pwm_out", params: { pin: "D9" }, pos: [460, 0] },
      { id: "motor", type: "transfer_fn", params: { num: "17.92", den: "0.057 1" }, pos: [460, 180] },
      { id: "shaft", type: "encoder", params: { a: "D2", b: "D3", pulses: 408 }, pos: [160, 180] },
      { id: "speed", type: "graph", pos: [300, 320] },
      { id: "duty", type: "graph", pos: [620, 0] },
    ],
    edges: [
      { from: ["target", "y"], to: ["error", "a"] },
      { from: ["shaft", "speed"], to: ["error", "b"] },
      { from: ["error", "y"], to: ["pid", "e"] },
      { from: ["pid", "u"], to: ["drive", "u"] },
      { from: ["drive", "sim"], to: ["motor", "u"] },
      { from: ["motor", "y"], to: ["shaft", "sim"] },
      { from: ["shaft", "speed"], to: ["speed", "in"] },
      { from: ["pid", "u"], to: ["duty", "in"] },
    ],
  },
  run: { duration: 3, dt: 0.01 },
};

/** What the station says of a run: the last value of each graph, the lines of its log, and how it ended. */
function follow(page: Page) {
  const said = { last: new Map<string, number>(), log: [] as string[], finished: [] as string[] };
  page.on("websocket", (socket) =>
    socket.on("framereceived", ({ payload }) => {
      if (typeof payload !== "string" || !/"(signals?|log|run\.finished)"/.test(payload)) return;
      const message = JSON.parse(payload);
      for (const item of message.type === "signals" ? message.list : [message])
        if (item.type === "signal") said.last.set(item.node, item.v);
      if (message.type === "log") said.log.push(message.text);
      if (message.type === "run.finished") said.finished.push(message.status);
    }),
  );
  return said;
}

const TEXT = `${JSON.stringify(MOTOR_SPEED, null, 2)}\n`;

/** A hub at `hub` with the rig at stations/rig.pst and Motor speed at flows/motor-speed.psf: the page server on it, and
 *  a window that works on the rig. `more`: what else the environment has. */
async function onRig(tmp: string, sv: Services, hub: string, more: NodeJS.ProcessEnv = {}) {
  fs.mkdirSync(path.join(hub, ".paperboat"), { recursive: true });
  fs.writeFileSync(path.join(hub, ".paperboat/hub.toml"), 'schema = 3\nid = "bench"\nname = "Bench"\n');
  const sha256 = packStation(tmp, path.join(hub, "stations/rig.pst"), sv.env(tmp), 1, false, RIG);
  const flow = path.join(hub, "flows/motor-speed.psf");
  fs.mkdirSync(path.dirname(flow), { recursive: true });
  fs.writeFileSync(flow, TEXT);
  const env = sv.env(tmp, hubCli(tmp, [{ id: "bench", name: "Bench", path: hub }]), more);
  const scratch = await sv.scratchpad(hub, env);
  const web = await sv.server(hub, env);
  const page = await (await sv.open(tmp)).newPage();
  const said = follow(page);
  const question = page.getByRole("dialog", { name: "Another station" });
  /** Ctrl O: the file picked in the hub, or its path typed where the window works in a folder. */
  const open = async (file: string) => {
    await page.keyboard.press(shortcut("o"));
    const picker = page.getByRole("dialog", { name: /^Open a (flow or a station|local file)/ });
    await picker.waitFor();
    const typed = picker.getByLabel("The file's path");
    if (await typed.count()) await typed.fill(path.join(hub, file));
    else await picker.locator(`[data-path="${file}"]`).click();
    await picker.getByRole("button", { name: "Open", exact: true }).click();
  };
  await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
  await page.locator(".pg-flow").waitFor();
  await open("stations/rig.pst");
  await question.getByRole("button", { name: "Switch" }).click();
  await page.getByRole("region", { name: "tiny, the station" }).waitFor();
  return {
    flow,
    sha256,
    page,
    said,
    open,
    question,
    key: (name: string) => question.getByRole("button", { name, exact: true }),
    title: page.locator(".pg-flow .sum", { hasText: "motor-speed.psf" }),
    changed: page.locator(".pg-flow .dirty"),
    /** Whether every block of the flow is inside the Flow pane. */
    inView: () =>
      page.locator(".pg-flow .react-flow").evaluate((el) => {
        const pane = el.getBoundingClientRect();
        return [...el.querySelectorAll(".react-flow__node")].every((node) => {
          const b = node.getBoundingClientRect();
          return b.left >= pane.left && b.right <= pane.right && b.top >= pane.top && b.bottom <= pane.bottom;
        });
      }),
    end: () => sv.end(`http://127.0.0.1:${web}`, env, tmp),
  };
}

test("Another station: Open on this window's station, run on the rig, and only Save writes it", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("flow-on-station");
  const sv = new Services();
  let end = () => sv.end();
  try {
    const w = await onRig(tmp, sv, path.join(tmp, "hub"));
    end = w.end;
    const { page, said, question, key, title, changed, flow } = w;

    await w.open("flows/motor-speed.psf");
    await question.waitFor();
    assert.equal(
      await question.locator("p").innerText(),
      "motor-speed.psf is a flow on the scratchpad, and this window works on tiny. " +
        "Switch it to the scratchpad, or open the flow on tiny.",
    );
    assert.deepEqual(await question.locator(".dialog-actions button").allInnerTexts(), [
      "Cancel",
      "New window",
      "Open on tiny",
      "Switch",
    ]);
    assert.ok(await key("Switch").evaluate((el) => el === document.activeElement), "Enter still switches");
    const tops = await question
      .locator(".dialog-actions button")
      .evaluateAll((all) => all.map((el) => Math.round(el.getBoundingClientRect().top)));
    assert.equal(new Set(tops).size, 1, `the four keys on one row: ${tops}`);

    await key("Open on tiny").click();
    await title.waitFor();
    await changed.waitFor();
    const blocks = page.locator(".react-flow__node");
    assert.equal(await blocks.count(), MOTOR_SPEED.flow.nodes.length);
    // the first flow this window shows, from under its station page: fitted into view all the same
    await waitFor("the flow in view", w.inView);
    await page.locator(".toast", { hasText: "1 change in motor-speed doesn't fit tiny 0.1.0" }).waitFor();
    // nothing of the flow as it was on the scratchpad is left for Undo to bring back
    await page.keyboard.press(shortcut("z"));
    assert.equal(await blocks.count(), MOTOR_SPEED.flow.nodes.length);
    assert.equal(await changed.count(), 1);

    // the run is the rig's motor: it holds 10 rad/s with a duty of 0.1, where the flow's own would need 0.56
    await page.locator('.run-player button[aria-label="Run"]:enabled').waitFor();
    await page.keyboard.press(shortcut("r"));
    await waitFor("the run to end", () => said.finished.length > 0, 60_000);
    assert.deepEqual(said.finished, ["done"]);
    assert.ok(said.log.includes("D2 comes from the station, not from shaft's input"), said.log.join("\n"));
    assert.ok(Math.abs(said.last.get("speed")! - 10) < 0.3, `speed ${said.last.get("speed")}`);
    assert.ok(Math.abs(said.last.get("duty")! - 0.1) < 0.02, `duty ${said.last.get("duty")}`);
    assert.equal(fs.readFileSync(flow, "utf8"), TEXT, "a run writes no file");

    // closed without Save, it is as it was
    await page.keyboard.press(shortcut("w"));
    await page
      .getByRole("dialog", { name: /^Save changes to motor-speed/ })
      .getByRole("button", { name: "Don't save" })
      .click();
    await title.waitFor({ state: "detached" });
    assert.equal(fs.readFileSync(flow, "utf8"), TEXT);

    // opened again and saved, it names the rig: the same blocks and wires, what didn't fit still in it
    await w.open("flows/motor-speed.psf");
    await key("Open on tiny").click();
    await changed.waitFor();
    await page.keyboard.press(shortcut("s"));
    await page.locator(".toast", { hasText: "Saved motor-speed.psf" }).waitFor();
    await changed.waitFor({ state: "detached" });
    const saved = JSON.parse(fs.readFileSync(flow, "utf8"));
    assert.deepEqual(saved.station, { name: "tiny", version: "0.1.0", sha256: w.sha256, path: "../stations/rig.pst" });
    assert.deepEqual(
      saved.flow.nodes.map((n: { id: string }) => n.id),
      MOTOR_SPEED.flow.nodes.map((n) => n.id),
    );
    assert.deepEqual(saved.flow.edges, MOTOR_SPEED.flow.edges);
    assert.deepEqual(saved.overrides, MOTOR_SPEED.overrides);

    // and opens on it without a question
    await page.keyboard.press(shortcut("w"));
    await title.waitFor({ state: "detached" });
    await w.open("flows/motor-speed.psf");
    await title.waitFor();
    assert.equal(await question.count(), 0);
    assert.equal(await changed.count(), 0);
  } finally {
    await end();
    removeTemp(tmp);
  }
});

test("an example's flow opens so on this station, and nothing of it can be saved", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("flow-on-station-example");
  const sv = new Services();
  const examples = path.join(tmp, "examples");
  let end = () => sv.end();
  try {
    const w = await onRig(tmp, sv, path.join(examples, "bench"), { PAPERBOAT_EXAMPLES_DIR: examples });
    end = w.end;
    await w.open("flows/motor-speed.psf");
    await w.key("Open on tiny").click();
    await w.title.waitFor();
    await w.changed.waitFor();
    // Save is off in an example; asked for as the flow is closed, it is refused, and nothing is written
    await w.page.keyboard.press(shortcut("s"));
    await w.page.keyboard.press(shortcut("w"));
    const unsaved = w.page.getByRole("dialog", { name: /^Save changes to motor-speed/ });
    await unsaved.getByRole("button", { name: "Save", exact: true }).click();
    await w.page.locator(".toast", { hasText: "An example is read-only: copy it to change it" }).waitFor();
    assert.equal(await w.changed.count(), 1);
    assert.equal(fs.readFileSync(w.flow, "utf8"), TEXT);
  } finally {
    await end();
    removeTemp(tmp);
  }
});

// "Use it" takes a flow onto the window's station by the same step, so its Save names that station too.
test("Find the station…'s Use it: Save writes the station that was used, not the missing one", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("flow-on-station-use");
  const sv = new Services();
  const hub = path.join(tmp, "hub");
  let end = () => sv.end();
  try {
    const w = await onRig(tmp, sv, hub);
    end = w.end;
    const gone = { name: "gone", version: "0.1.0", sha256: "0".repeat(64), path: "../stations/gone.pst" };
    fs.writeFileSync(w.flow, `${JSON.stringify({ ...MOTOR_SPEED, station: gone }, null, 2)}\n`);
    const { page } = w;
    await w.open("flows/motor-speed.psf");
    await page
      .getByRole("dialog", { name: /^Can't find gone/ })
      .getByRole("button", { name: "Find the station…" })
      .click();
    const picker = page.getByRole("dialog", { name: "Open its station" });
    await picker.locator('[data-path="stations"]').click();
    await picker.locator('[data-path="stations/rig.pst"]').click();
    await picker.getByRole("button", { name: "Open", exact: true }).click();
    await page.getByRole("dialog", { name: "This is tiny, not gone" }).getByRole("button", { name: "Use it" }).click();
    await w.changed.waitFor();
    await page.keyboard.press(shortcut("s"));
    await page.locator(".toast", { hasText: "Saved motor-speed.psf" }).waitFor();
    assert.deepEqual(JSON.parse(fs.readFileSync(w.flow, "utf8")).station, {
      name: "tiny",
      version: "0.1.0",
      sha256: w.sha256,
      path: "../stations/rig.pst",
    });
  } finally {
    await end();
    removeTemp(tmp);
  }
});
