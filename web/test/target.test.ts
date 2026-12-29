// A flow's board: what is said of it from its target file and how it stands (target.ts), what Run settings offers, and
// the reducer keeping what the station says.
import assert from "node:assert/strict";
import { test } from "node:test";
import { initial, reduce } from "../src/engine.ts";
import type { TargetDef } from "../src/protocol.ts";
import { solverOf, varies } from "../src/runSettings.ts";
import { kilobytes, nextTarget, portChoices, seconds, stepRefusal, stepSays, type TargetState } from "../src/target.ts";

const uno: TargetDef = {
  id: "arduino/uno",
  name: "Arduino Uno R3",
  short: "Uno R3",
  usb: ["2341:0043"],
  flash: 32256,
  ram: 2048,
  signals: 28,
  step: { min: 0.001, max: 60, unit: 0.001, run_max: 0.5 },
  pins: { analog: ["A0"], digital: ["2", "3"], pwm: ["3"], interrupt: ["2"], taken: [] },
};
const state = (more: Partial<TargetState> = {}): TargetState => ({
  type: "target.state",
  on: "arduino/uno",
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
  assert.equal(stepRefusal(uno, 0.01), "");
  assert.equal(stepRefusal(uno, 0.001), "");
  const whole = "The Uno R3 takes steps of 1 ms to 60 s, in multiples of 1 ms";
  assert.equal(stepRefusal(uno, 0.0005), whole);
  assert.equal(stepRefusal(uno, 0.0015), whole);
  assert.equal(stepRefusal(uno, 61), whole);
  // an upload takes it, a run can't: it would not hear the board in time
  assert.equal(stepRefusal(uno, 0.5), "A run's step has to be shorter than 500 ms: Upload takes this one");
  // a board with no shorter limit for a run takes its longest step in one too
  assert.equal(stepRefusal({ ...uno, step: { ...uno.step, run_max: 60 } }, 60), "");
});

test("the Port setting offers Automatic, this computer's ports, and the flow's own when it is gone", () => {
  const ports = [
    { port: "/dev/ttyACM0", name: "Arduino Uno", board: true },
    { port: "/dev/ttyUSB0", name: "CH340", board: false },
  ];
  assert.deepEqual(portChoices(state({ ports }), undefined), [
    { value: "", label: "Automatic", meta: "/dev/ttyACM0" },
    { value: "/dev/ttyACM0", label: "/dev/ttyACM0", meta: "Arduino Uno" },
    { value: "/dev/ttyUSB0", label: "/dev/ttyUSB0", meta: "CH340" },
  ]);
  assert.deepEqual(portChoices(null, "/dev/ttyACM1"), [
    { value: "", label: "Automatic" },
    { value: "/dev/ttyACM1", label: "/dev/ttyACM1", meta: "not plugged in" },
  ]);
});

test("the Clock step says how full a step is, and the steps that started late once there are any", () => {
  const said = (more: Partial<TargetState>) => stepSays(uno, 0.01, state(more));
  assert.equal(stepSays(uno, 0.01, null), "One step every 10 ms on the Uno R3");
  assert.equal(
    said({ step_us: 300, late: 0 }),
    "One step every 10 ms on the Uno R3. This flow needs about 0.3 ms of it",
  );
  assert.equal(
    said({ step_us: 300, late: 1 }),
    "One step every 10 ms on the Uno R3. This flow needs about 0.3 ms of it. 1 step started late",
  );
  assert.equal(said({ late: 12 }), "One step every 10 ms on the Uno R3. 12 steps started late");
});

test("the size and the step time stay said until another program is written", () => {
  const built = state({ state: "running", size: { flash: 6200, ram: 496 }, step_us: 320 });
  const after = nextTarget(built, state());
  assert.deepEqual(after.size, { flash: 6200, ram: 496 });
  assert.equal(after.step_us, 320);
  assert.equal(nextTarget(after, state({ step_us: 400 })).step_us, 400);
  assert.equal(nextTarget(nextTarget(built, state({ state: "running", late: 3 })), state()).late, 3);
  assert.equal(nextTarget(after, state({ state: "writing" })).size, undefined);
  assert.equal(nextTarget(after, { ...state(), on: "arduino/nano" }).step_us, undefined);
});

test("on a board a solver whose steps vary gives way to one with fixed steps, for the board alone", () => {
  const station = { solver: "rk45" as const, solvers: ["rk45", "rk4", "cvode", "euler", "discrete"] };
  assert.equal(solverOf({}, station), "rk45");
  assert.equal(solverOf({ on: "arduino/uno" }, station), "rk4");
  assert.equal(solverOf({ on: "arduino/uno", solver: "cvode" }, station), "rk4");
  assert.equal(solverOf({ on: "arduino/uno", solver: "euler" }, station), "euler");
  assert.equal(solverOf({ solver: "rk45" }, station), "rk45");
  assert.deepEqual(
    ["rk4", "rk45", "rk2", "euler", "discrete", "cvode", "ida"].filter((s) => varies(s as "rk4")),
    ["rk45", "cvode", "ida"],
  );
});

test("the page keeps the boards the station lists and how the watched one stands", () => {
  const listed = reduce(initial, { type: "catalog", blocks: [], objects: [], targets: [uno] });
  assert.deepEqual(listed.targets, [uno]);
  assert.deepEqual(reduce(listed, { type: "catalog", blocks: [], objects: [] }).targets, []);
  const open = { ...listed, connection: "open" as const };
  const told = reduce(open, state({ plugged: false }));
  assert.equal(told.target?.plugged, false);
  assert.equal(told.logs.length, listed.logs.length); // not an unknown message
  // a lost connection says nothing of the board any more
  assert.equal(reduce(told, { type: "connection", value: "closed" }).target, null);
});
