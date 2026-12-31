// A flow's board: what is said of it from its target file and how it stands (target.ts), what Run settings offers, and
// the reducer keeping what the station says.
import assert from "node:assert/strict";
import { test } from "node:test";
import type { NeedCheck } from "@paperboatlab/ui/packages";
import { initial, reduce } from "../src/engine.ts";
import type { TargetDef } from "../src/protocol.ts";
import { solverOf, varies } from "../src/runSettings.ts";
import {
  emulatedState,
  inSentences,
  kilobytes,
  boardNeeds,
  missingBoard,
  nextTarget,
  portChoices,
  seconds,
  stepRefusal,
  stepSays,
  type TargetState,
} from "../src/target.ts";

const rover: TargetDef = {
  id: "rover/mk2",
  name: "Rover Mk2",
  short: "Mk2",
  usb: ["1209:0001"],
  flash: 262144,
  ram: 32768,
  signals: 16,
  step: { min: 0.001, max: 60, unit: 0.001, run_max: 0.5 },
  pins: { analog: ["IN1"], digital: ["D2", "D3"], pwm: ["D3"], interrupt: ["D7"], taken: [] },
};
const state = (more: Partial<TargetState> = {}): TargetState => ({
  type: "target.state",
  on: "rover/mk2",
  state: "ready",
  plugged: true,
  ...more,
});

test("a board's numbers are said as a board is called", () => {
  assert.equal(seconds(0.01), "10 ms");
  assert.equal(seconds(0.0003), "0.3 ms");
  assert.equal(seconds(60), "60 s");
  assert.equal(kilobytes(32256), "32 KB");
  assert.equal(kilobytes(2048), "2 KB");
});

test("a clock step the board can't take is refused with why", () => {
  assert.equal(stepRefusal(rover, 0.01), "");
  assert.equal(stepRefusal(rover, 0.001), "");
  const whole = "The Mk2 takes steps of 1 ms to 60 s, in multiples of 1 ms";
  assert.equal(stepRefusal(rover, 0.0005), whole);
  assert.equal(stepRefusal(rover, 0.0015), whole);
  assert.equal(stepRefusal(rover, 61), whole);
  // an upload takes it, a run can't: it would not hear the board in time
  assert.equal(stepRefusal(rover, 0.5), "A run's step has to be shorter than 500 ms: Upload takes this one");
  // a board with no shorter limit for a run takes its longest step in one too
  assert.equal(stepRefusal({ ...rover, step: { ...rover.step, run_max: 60 } }, 60), "");
});

test("the Port setting offers Automatic, this computer's ports, and the flow's own when it is gone", () => {
  const ports = [
    { port: "/dev/ttyACM0", name: "Rover Mk2", board: true },
    { port: "/dev/ttyUSB0", name: "CH340", board: false },
  ];
  assert.deepEqual(portChoices(state({ ports }), undefined), [
    { value: "", label: "Automatic", meta: "/dev/ttyACM0" },
    { value: "/dev/ttyACM0", label: "/dev/ttyACM0", meta: "Rover Mk2" },
    { value: "/dev/ttyUSB0", label: "/dev/ttyUSB0", meta: "CH340" },
  ]);
  assert.deepEqual(portChoices(null, "/dev/ttyACM1"), [
    { value: "", label: "Automatic" },
    { value: "/dev/ttyACM1", label: "/dev/ttyACM1", meta: "not plugged in" },
  ]);
});

test("the Clock step says how full a step is, and the steps that started late once there are any", () => {
  const said = (more: Partial<TargetState>) => stepSays(rover, 0.01, state(more));
  assert.equal(stepSays(rover, 0.01, null), "One step every 10 ms on the Mk2");
  assert.equal(said({ step_us: 300, late: 0 }), "One step every 10 ms on the Mk2. This flow needs about 0.3 ms of it");
  assert.equal(
    said({ step_us: 300, late: 1 }),
    "One step every 10 ms on the Mk2. This flow needs about 0.3 ms of it. 1 step started late",
  );
  assert.equal(said({ late: 12 }), "One step every 10 ms on the Mk2. 12 steps started late");
});

test("the size and the step time stay said until another program is written", () => {
  const built = state({ state: "running", size: { flash: 6200, ram: 496 }, step_us: 320 });
  const after = nextTarget(built, state());
  assert.deepEqual(after.size, { flash: 6200, ram: 496 });
  assert.equal(after.step_us, 320);
  assert.equal(nextTarget(after, state({ step_us: 400 })).step_us, 400);
  assert.equal(nextTarget(nextTarget(built, state({ state: "running", late: 3 })), state()).late, 3);
  assert.equal(nextTarget(after, state({ state: "writing" })).size, undefined);
  assert.equal(nextTarget(after, { ...state(), on: "rover/mk1" }).step_us, undefined);
});

test("on a board a solver whose steps vary gives way to one with fixed steps, for the board alone", () => {
  const station = { solver: "rk45" as const, solvers: ["rk45", "rk4", "cvode", "euler", "discrete"] };
  assert.equal(solverOf({}, station), "rk45");
  assert.equal(solverOf({ on: "rover/mk2" }, station), "rk4");
  assert.equal(solverOf({ on: "rover/mk2", solver: "cvode" }, station), "rk4");
  assert.equal(solverOf({ on: "rover/mk2", solver: "euler" }, station), "euler");
  assert.equal(solverOf({ solver: "rk45" }, station), "rk45");
  assert.deepEqual(
    ["rk4", "rk45", "rk2", "euler", "discrete", "cvode", "ida"].filter((s) => varies(s as "rk4")),
    ["rk45", "cvode", "ida"],
  );
});

test("an emulated board is called so, and nothing of a real one's port is its", () => {
  assert.equal(inSentences(rover, true).short, "emulated Mk2");
  assert.equal(inSentences(rover, undefined), rover);
  assert.equal(
    stepRefusal(rover, 0.5, true),
    "A run's step has to be shorter than 500 ms",
    "there is no upload to take it",
  );
  assert.equal(emulatedState(null), null);
  // what the station says of the real board, asked after: not there, or there with a program left on it
  const out = state({ plugged: false, refused: { why: "unplugged", text: "No Mk2 is found" } });
  assert.deepEqual(emulatedState(out), state({ ports: [] }));
  const left = state({ port: "/dev/ttyACM0", uploaded: 7, refused: { why: "rights", text: "No access" } });
  assert.deepEqual(emulatedState(left), state({ ports: [] }));
  // what the run itself met stays said
  const met = { why: "stopped" as const, text: "the emulated Mk2 stopped: see the Console" };
  assert.deepEqual(emulatedState(state({ refused: met, late: 2 })), state({ ports: [], refused: met, late: 2 }));
});

test("a run on an emulated board is known by the board being there on no port", () => {
  const started = (board: Partial<TargetState>) =>
    reduce(reduce(initial, state({ state: "sending", ...board })), {
      type: "run.started",
      run: "1",
      duration: 1,
    }).run;
  assert.deepEqual([started({})?.board, started({})?.emulated], ["rover/mk2", true]);
  assert.equal(started({ port: "/dev/ttyACM0" })?.emulated, undefined);
  assert.equal(started({ plugged: false })?.emulated, undefined);
  assert.equal(started({ state: "ready" })?.board, undefined, "this computer's run");
});

test("a board the flow names and the station hasn't is said by name, in its package's words", () => {
  assert.equal(missingBoard("rover/mk2", null), "This station has no board mk2 of the package rover");
  const need = { kind: "toolkit" as const, name: "rover", range: "", have: null, from: null, install: null };
  const install = { package: "rover", version: "1.2.0", update: false };
  const row = (check: NeedCheck) => boardNeeds([check], "rover/mk2")[0];
  const offered = row({ ...need, state: "missing", install });
  assert.equal(offered.sub, "toolkit · its board mk2");
  const of = "The board mk2 is in the package rover";
  assert.equal(missingBoard("rover/mk2", offered), `${of}, which isn't installed: package rover 1.2.0 fits`);
  assert.equal(
    missingBoard("rover/mk2", { ...offered, work: { state: "working", text: "installing rover 1.2.0…" } }),
    `${of}: installing rover 1.2.0…`,
  );
  assert.equal(
    missingBoard("rover/mk2", row({ ...need, state: "unlicensed", why: "it needs a licence" })),
    `${of}, which isn't available to you: it needs a licence`,
  );
  // the package is there, and names its board otherwise now
  assert.equal(
    missingBoard("rover/mk2", row({ ...need, state: "ok", have: "2.0.0" })),
    "The package rover is installed, but this station has no board mk2",
  );
});

test("the page keeps the boards the station lists and how the watched one stands", () => {
  const listed = reduce(initial, { type: "catalog", blocks: [], objects: [], targets: [rover] });
  assert.deepEqual(listed.targets, [rover]);
  assert.deepEqual(reduce(listed, { type: "catalog", blocks: [], objects: [] }).targets, []);
  const open = { ...listed, connection: "open" as const };
  const told = reduce(open, state({ plugged: false }));
  assert.equal(told.target?.plugged, false);
  assert.equal(told.logs.length, listed.logs.length); // not an unknown message
  // a lost connection says nothing of the board any more
  assert.equal(reduce(told, { type: "connection", value: "closed" }).target, null);
});
