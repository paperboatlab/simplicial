// Ctrl K's items (src/searchItems.ts): commands, blocks, stations and variables, in that order.
import assert from "node:assert/strict";
import { test } from "node:test";
import type { Command } from "@paperboatlab/ui";
import { addableBlocks, blockItems, pickedOn, searchItems, waitingBlocks } from "../src/searchItems.ts";
import type { FlowNode } from "../src/flow/flowModel.ts";
import type { BlockDef } from "../src/protocol.ts";

const def = (type: string, group?: string, more: Partial<BlockDef> = {}): BlockDef => ({
  type,
  label: type,
  kind: "function",
  inputs: [],
  outputs: [],
  params: [],
  ...(group ? { group } : {}),
  ...more,
});
const cmd = (id: string, more: Partial<Command> = {}): Command => ({
  id,
  label: id,
  menu: "file",
  group: "g",
  ...more,
  run: more.run ?? (() => {}),
});

test("the blocks one can add: no station object's, sorted by toolkit", () => {
  const list = addableBlocks([def("b", "zeta"), def("cart", "domain", { linked: true }), def("a", "alpha")], false);
  assert.deepEqual(
    list.map((b) => b.type),
    ["a", "b"],
  );
});

test("a board's pin blocks can be added only with a board's package installed", () => {
  const all = [def("pwm_out", "pins"), def("gain", "math")];
  assert.deepEqual(
    addableBlocks(all, false).map((b) => b.type),
    ["gain"],
  );
  assert.deepEqual(
    addableBlocks(all, true).map((b) => b.type),
    ["gain", "pwm_out"],
  );
});

test("a block item places its block; a monitor shows as the Board's", () => {
  const placed: string[] = [];
  const [scope, gain] = blockItems([def("scope", "sinks", { kind: "monitor" }), def("gain")], {
    place: (b) => placed.push(b.type),
  });
  assert.equal(scope.icon, "a-board");
  assert.equal(scope.group, "sinks");
  assert.equal(gain.icon, "a-flow");
  assert.equal(gain.group, "Blocks");
  gain.run?.();
  assert.deepEqual(placed, ["gain"]);
});

test("commands first (quiet ones left out, what can't run last), then blocks, stations and variables", () => {
  const opened: string[] = [];
  const shown: string[] = [];
  const items = searchItems({
    commands: [
      cmd("off", { enabled: false, why: "no" }),
      cmd("quiet", { quiet: true }),
      cmd("view.board"),
      cmd("on", { shortcut: "Ctrl O" }),
    ],
    blocks: blockItems([def("gain", "math")], { place: () => {} }),
    stations: [
      { url: "ws://localhost:1", name: "here" },
      { url: "ws://localhost:2", name: "there" },
    ],
    url: "ws://localhost:1",
    openStation: (station) => opened.push(station.url ?? station.path ?? ""),
    variables: [
      { name: "k", value: 2, unit: "m" },
      { name: "f", expr: "k*2" },
    ] as never,
    varValues: {},
    showVariables: (name) => shown.push(name),
  });
  assert.deepEqual(
    items.map((i) => i.id),
    ["view.board", "on", "off", "b:gain", "s:ws://localhost:1", "s:ws://localhost:2", "v:k", "v:f"],
  );
  const byId = Object.fromEntries(items.map((i) => [i.id, i]));
  assert.equal(byId["view.board"].icon, "go");
  assert.equal(byId.on.shortcut, "Ctrl O");
  assert.equal(byId.off.disabled, true);
  assert.equal(byId["b:gain"].group, "Blocks"); // in the full list, under one group
  assert.equal(byId["s:ws://localhost:1"].disabled, true);
  assert.equal(byId["s:ws://localhost:1"].detail, "ws://localhost:1 · open now");
  byId["s:ws://localhost:2"].run?.();
  assert.deepEqual(opened, ["ws://localhost:2"]);
  assert.equal(byId["v:k"].detail, "2 · m");
  assert.equal(byId["v:f"].detail, "ƒ k*2");
  byId["v:f"].run?.();
  assert.deepEqual(shown, ["f"], "to that variable, not only to the card");
});

test("what is picked is named for the first heading: a block, a group, how many; a station object's own doesn't count", () => {
  const block = (label: string, more: object = {}, selected = true) =>
    ({ type: "block", selected, data: { def: { ...def("x"), label, ...more } } }) as unknown as FlowNode;
  const group = { type: "group", selected: true, data: { label: "Controller" } } as unknown as FlowNode;
  assert.equal(pickedOn([]), undefined);
  assert.equal(pickedOn([block("Gain", {}, false), block("Cart", { linked: true })]), undefined);
  assert.deepEqual(pickedOn([block("Gain"), block("Sum", {}, false)]), { kind: "block", name: "Gain" });
  assert.deepEqual(pickedOn([group]), { kind: "block", name: "Controller" });
  assert.deepEqual(pickedOn([block("Gain"), block("Cart", { linked: true }), group]), {
    kind: "block",
    name: "2 blocks",
  });
});

test("Ctrl K exposes a visible, not-yet-running package as a station choice", () => {
  const opened: string[] = [];
  const [item] = searchItems({
    commands: [],
    blocks: [],
    stations: [{ name: "motor", version: "1", path: "stations/motor.pst", sha256: "a".repeat(64) }],
    url: "/h/synthetic/simplicial/ws/station/51301",
    openStation: (station) => opened.push(station.path ?? station.url ?? ""),
    variables: [],
    varValues: {},
    showVariables: () => {},
  });
  assert.equal(item.id, "s:package:stations/motor.pst");
  assert.equal(item.label, "Station: motor 1");
  assert.equal(item.detail, "stations/motor.pst · 1");
  assert.equal(item.disabled, false);
  item.run?.();
  assert.deepEqual(opened, ["stations/motor.pst"]);
});

test("a block of a toolkit installed since the station started waits for its restart, which is the host's in a shared hub", () => {
  const row = (id: string, more = {}) => ({
    id,
    kind: "block",
    label: id,
    package: "control",
    installed: true,
    ...more,
  });
  const rows = [
    row("block:control/kalman", { label: "Kalman filter", description: "Estimates a state.", alias: ["estimator"] }),
    row("block:control/pid"), // the station has it
    row("block:meshop/mesh", { package: "meshop", installed: false }),
    row("block:rig/lift", { package: "rig" }),
    row("package:control", { kind: "package", label: "Control design", alias: ["regulator"] }),
  ];
  const at = { blocks: [def("pid", "control")], toolkits: [], every: true, guest: false };
  const waits = waitingBlocks(rows, at);
  assert.deepEqual(
    waits.map((i) => i.id),
    ["block:control/kalman", "block:rig/lift"],
  );
  const [kalman] = waits;
  assert.equal(kalman.label, "Kalman filter");
  assert.equal(kalman.description, "Estimates a state.");
  assert.deepEqual(kalman.alias?.slice(0, 3), ["estimator", "Control design", "regulator"]);
  assert.equal(kalman.group, "Control design");
  assert.deepEqual(
    [kalman.disabled, kalman.why, kalman.first],
    [true, "The station loads it when it starts again", "run.restart"],
  );
  const [theirs] = waitingBlocks(rows, { ...at, guest: true });
  assert.deepEqual(
    [theirs.disabled, theirs.why, theirs.first],
    [true, "The station loads it when the host starts it again", undefined],
  );
  // a station that said it starts again by itself: nothing to do first, for its host or a guest
  const [later] = waitingBlocks(rows, { ...at, due: "after-runs" });
  assert.deepEqual([later.why, later.first], ["Its blocks come when the run ends", undefined]);
  const [soon] = waitingBlocks(rows, { ...at, guest: true, due: "now" });
  assert.deepEqual([soon.why, soon.first], ["Its blocks come in a moment", undefined]);
  // a station of one's own loads the toolkits it imports, whatever else is installed
  const control = { name: "control", repo: "", installed: true, required: true };
  assert.deepEqual(
    waitingBlocks(rows, { ...at, every: false, toolkits: [control] }).map((i) => i.id),
    ["block:control/kalman"],
  );
  assert.deepEqual(waitingBlocks(rows, { ...at, every: false }), []);
});
