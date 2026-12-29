import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph } from "../src/flow/flowGraph.ts";
import { freePins, heldPins, pinNote } from "../src/flow/pins.ts";
import type { BlockDef, ParamDef, TargetDef } from "../src/protocol.ts";

const pin = (id: string, pins: "pwm" | "digital" | "interrupt", byDefault: string, options: string[]): ParamDef => ({
  id,
  type: "enum",
  default: byDefault,
  options,
  pins,
});
const block = (type: string, label: string, params: ParamDef[]): BlockDef => ({
  type,
  label,
  kind: "function",
  inputs: [],
  outputs: [],
  params,
});
const PWM = block("pwm", "PWM output", [pin("pin", "pwm", "9", ["3", "4", "9"])]);
const ENCODER = block("encoder", "Encoder", [
  pin("a", "interrupt", "2", ["2", "3"]),
  pin("b", "digital", "3", ["2", "3", "4"]),
]);
const SERVO = block("servo", "Servo", [pin("pin", "digital", "9", ["3", "4", "9"])]);
const BOARD = {
  id: "kit/board",
  name: "Example Board",
  short: "Board",
  usb: [],
  flash: 1,
  ram: 1,
  signals: 1,
  step: { min: 1, max: 1, unit: 1, run_max: 1 },
  pins: {
    analog: [],
    digital: ["2", "3", "4", "9"],
    pwm: ["3", "9"],
    interrupt: ["2", "3"],
    taken: [{ pins: ["9"], why: "a servo's timer", of: "pwm", by: "servo" }],
  },
} as TargetDef;

const flow = (nodes: { id: string; type: string; params?: Record<string, string>; commented?: boolean }[]) =>
  fromGraph({ nodes, edges: [] }, [PWM, ENCODER, SERVO]).nodes;

test("the pins the blocks hold, with a block commented out left out", () => {
  const nodes = flow([
    { id: "p", type: "pwm" },
    { id: "e", type: "encoder", params: { b: "4" } },
    { id: "off", type: "pwm", params: { pin: "3" }, commented: true },
  ]);
  assert.deepEqual(
    heldPins(nodes).map((h) => [h.block, h.setting, h.pin]),
    [
      ["p", "pin", "9"],
      ["e", "a", "2"],
      ["e", "b", "4"],
    ],
  );
});

test("a pin says who has it, why it can't be had, or nothing", () => {
  const nodes = flow([
    { id: "p", type: "pwm" },
    { id: "e", type: "encoder" },
  ]);
  const held = heldPins(nodes);
  const at = { block: "p", setting: "pin", list: "pwm" as const };
  const types = new Set(["pwm", "encoder"]);
  assert.deepEqual(pinNote("9", at, held, types, BOARD), {});
  assert.deepEqual(pinNote("3", at, held, types, BOARD), {
    meta: "Encoder",
    disabled: true,
    why: "Encoder uses it",
  });
  assert.deepEqual(pinNote("4", at, held, types, BOARD), { disabled: true, why: "The Board has no PWM pin 4" });
  assert.deepEqual(pinNote("9", at, held, new Set(["pwm", "servo"]), BOARD), {
    disabled: true,
    why: "a servo's timer",
  });
  // the other setting of the same block
  const other = { block: "e", setting: "a", list: "interrupt" as const };
  assert.deepEqual(pinNote("3", other, held, types, BOARD), {
    meta: "this block",
    disabled: true,
    why: "This block uses it",
  });
  // without a board only the flow's own blocks are known
  assert.deepEqual(pinNote("4", at, held, types), {});
});

test("a new block takes a free pin: its own where it can", () => {
  const nodes = flow([{ id: "p", type: "pwm" }]);
  assert.deepEqual(freePins(PWM, nodes, BOARD), { pin: "3" });
  assert.deepEqual(freePins(PWM, [], BOARD), {});
  // a servo takes the timer of pin 9 away from PWM, not from itself
  assert.deepEqual(freePins(PWM, flow([{ id: "s", type: "servo", params: { pin: "4" } }]), BOARD), { pin: "3" });
  // both of an encoder's pins, one after the other
  assert.deepEqual(freePins(ENCODER, flow([{ id: "e", type: "encoder" }]), BOARD), { b: "4" });
  assert.deepEqual(freePins(ENCODER, [], BOARD), {});
});
