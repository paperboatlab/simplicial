import assert from "node:assert/strict";
import { test } from "node:test";
import type { Graph, TargetDef } from "../src/protocol.ts";
import type { TargetState } from "../src/target.ts";
import { HOSTS, HOSTS_EMULATED, missingWell, programKey, runsAlone, wellOf, overFlow } from "../src/targetRun.ts";

const rover = { id: "rover/mk2", short: "Mk2" } as TargetDef;
const stands = (more: Partial<TargetState> = {}): TargetState => ({
  type: "target.state",
  on: "rover/mk2",
  state: "ready",
  plugged: true,
  ...more,
});

test("the well says how the board stands", () => {
  assert.deepEqual(wellOf(rover, stands(), false), { state: "ready", says: "Ready", busy: false, why: "" });
  assert.deepEqual(wellOf(rover, stands({ plugged: false }), false), {
    state: "away",
    says: "Not plugged in",
    busy: false,
    why: "No Mk2 is plugged in",
  });
  assert.deepEqual(wellOf(rover, null, false), { state: "away", says: "", busy: false, why: "" }, "not heard of yet");
  const ways = (["writing", "building", "sending"] as const).map((state) => wellOf(rover, stands({ state }), false));
  assert.deepEqual(
    ways.map((w) => [w.state, w.says, w.busy]),
    [
      ["busy", "Writing", true],
      ["busy", "Building", true],
      ["busy", "Sending", true],
    ],
  );
  const [writing = 0, building = 0, sending = 0] = ways.map((w) => w.progress);
  assert.ok(0 < writing && writing < building && building < sending, "the line grows");
  // a sender that says how far it is moves it: on from Building's place, to the end
  const sent = (part: number) => wellOf(rover, stands({ state: "sending", sent: part }), false).progress;
  assert.deepEqual([sent(0), sent(1)], [building, 1]);
  assert.ok(Math.abs((sent(0.5) ?? 0) - (building + 1) / 2) < 1e-9);
  assert.equal(wellOf(rover, stands({ state: "building", sent: 0.5 }), false).progress, building, "only while sending");
  assert.deepEqual(wellOf(rover, stands({ state: "running" }), false), {
    state: "busy",
    says: "",
    busy: true,
    why: "",
  });
});

test("with no board plugged in, Run offers the board's emulator, and Upload says what it did", () => {
  const emulated = { ...rover, emulator: true };
  const offer = "Plug in the Mk2, or choose Emulated Mk2 in Run settings";
  const out = wellOf(emulated, stands({ plugged: false, ports: [] }), false);
  assert.deepEqual([out.why, out.runWhy], ["No Mk2 is plugged in", offer]);
  assert.equal(wellOf(emulated, stands({ plugged: false, ports: [], uploaded: 1 }), false).runWhy, offer);
  // no offer where there is none to take, or something else is to be done first
  const chip = [{ port: "/dev/ttyUSB0", name: "USB serial", board: false }];
  const command = { why: "unplugged" as const, text: "A program has taken the chip", command: "sudo true" };
  for (const none of [
    wellOf(rover, stands({ plugged: false, ports: [] }), false), // no emulator
    wellOf(emulated, stands({ ports: [] }), false), // plugged in
    wellOf(emulated, stands({ plugged: false, ports: chip }), false), // a copy, maybe: its port is to be chosen
    wellOf(emulated, stands({ plugged: false, ports: [], refused: command }), false),
    wellOf(emulated, stands({ plugged: false, ports: [] }), true), // a guest's Run is the host's
    wellOf(emulated, stands({ plugged: false, ports: [] }), false, true), // emulated already
    wellOf(emulated, null, false),
  ])
    assert.equal(none.runWhy, undefined);
});

test("a board the station hasn't got greys the keys with what is said of it", () => {
  assert.deepEqual(missingWell("No such board"), {
    state: "away",
    says: "Not installed",
    busy: false,
    why: "No such board",
  });
});

test("a program left running: when it was, with the board out too", () => {
  const at = new Date(2026, 11, 28, 20, 31).getTime() / 1000;
  assert.equal(wellOf(rover, stands({ uploaded: at }), false).says, "Uploaded 20:31");
  const out = wellOf(rover, stands({ uploaded: at, plugged: false }), false);
  assert.deepEqual([out.state, out.says, out.why], ["holds", "Uploaded 20:31", "No Mk2 is plugged in"]);
});

test("what of the computer stands in the way is said at the board, until it works", () => {
  const rights = { why: "rights" as const, text: "Your account may not use /dev/ttyACM0" };
  const no = wellOf(rover, stands({ refused: rights }), false);
  assert.deepEqual([no.state, no.says, no.why], ["away", "No access", rights.text]);
  // busy is what the last press met: said at the board, and the keys stay on for the next one
  const held = { why: "busy" as const, text: "Another program holds /dev/ttyACM0" };
  const busy = wellOf(rover, stands({ refused: held }), false);
  assert.deepEqual([busy.says, busy.why], ["Port busy", ""]);
  assert.equal(wellOf(rover, stands({ refused: held }), true).why, HOSTS);
  // no port at all: the station's sentence over the plain one, and what was uploaded stays said
  const cable = { why: "unplugged" as const, text: "No Mk2 is found: many USB cables only charge" };
  const none = wellOf(rover, stands({ plugged: false, refused: cable }), false);
  assert.deepEqual([none.says, none.why], ["Not plugged in", cable.text]);
  const left = wellOf(rover, stands({ plugged: false, uploaded: 1, refused: cable }), false);
  assert.deepEqual([left.state, left.why], ["holds", cable.text]);
  // only an unplugged board with nothing to run stays off the line over the flow
  assert.equal(overFlow(cable), false);
  assert.equal(overFlow({ ...cable, command: "sudo true" }), true);
  assert.equal(overFlow(rights), true);
  // another refusal is about what was asked, not the board
  assert.equal(wellOf(rover, stands({ refused: { why: "build", text: "The build failed" } }), false).says, "Ready");
  assert.equal(wellOf(rover, stands({ refused: rights }), true).why, HOSTS);
});
test("a guest sees the board and can't use it", () => {
  const w = wellOf(rover, stands(), true);
  assert.deepEqual([w.state, w.says, w.why], ["ready", "Ready", HOSTS]);
  assert.equal(wellOf(rover, stands({ plugged: false }), true).why, HOSTS);
  // an emulated board is plugged into nothing, and is still the host's
  assert.equal(wellOf(rover, stands(), true, true).why, HOSTS_EMULATED);
});

test("the program's key: the blocks, settings, wires, variables and steps, not where the blocks stand", () => {
  const graph: Graph = {
    nodes: [
      { id: "k", type: "gain", params: { k: 2 }, pos: [0, 0] },
      { id: "s", type: "scope" },
    ],
    edges: [{ from: ["k", "y"], to: ["s", "in"] }],
  };
  const settings = { on: "rover/mk2", dt: 0.01, solver: "rk4" as const };
  const key = programKey(graph, [], settings);
  const moved: Graph = {
    nodes: [{ ...graph.nodes[0], pos: [80, 40], comment: "the gain" }, graph.nodes[1]],
    edges: [{ ...graph.edges[0], points: [[10, 10]] }],
  };
  assert.equal(programKey(moved, [], { ...settings, port: "/dev/ttyUSB0", keep: true }), key);
  for (const other of [
    programKey({ ...graph, nodes: [{ ...graph.nodes[0], params: { k: 3 } }, graph.nodes[1]] }, [], settings),
    programKey({ ...graph, nodes: [{ ...graph.nodes[0], commented: true }, graph.nodes[1]] }, [], settings),
    programKey({ ...graph, edges: [] }, [], settings),
    programKey(graph, [{ name: "m", type: "number", value: 2 }], settings),
    programKey(graph, [], { ...settings, dt: 0.02 }),
  ])
    assert.notEqual(other, key);
});

test("the board runs this flow alone while the station's upload is the one this window made, of this flow", () => {
  const left = { at: 100, program: "a" };
  assert.ok(runsAlone(left, stands({ uploaded: 100 }), "a"));
  assert.ok(!runsAlone(left, stands({ uploaded: 100 }), "b"), "the flow has changed");
  assert.ok(!runsAlone(left, stands({ uploaded: 200 }), "a"), "somebody else's upload since");
  assert.ok(!runsAlone(left, stands(), "a"), "ended");
  assert.ok(!runsAlone(null, stands({ uploaded: 100 }), "a"), "another window left it");
});
