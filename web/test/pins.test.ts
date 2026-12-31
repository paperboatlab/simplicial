import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph } from "../src/flow/flowGraph.ts";
import type { FlowNode } from "../src/flow/flowModel.ts";
import { freePins, groupPins, heldPins, pinNote, pinOptions, settingKey, takenPins } from "../src/flow/pins.ts";
import type { BlockDef, ParamDef, TargetDef } from "../src/protocol.ts";
import { pinBoardOf } from "../src/target.ts";

const pin = (id: string, pins: "pwm" | "digital" | "interrupt", byDefault = ""): ParamDef => ({
  id,
  type: "text",
  default: byDefault,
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
const PWM = block("pwm", "PWM output", [pin("pin", "pwm", "9")]);
const ENCODER = block("encoder", "Encoder", [pin("a", "interrupt"), pin("b", "digital")]);
const SERVO = block("servo", "Servo", [pin("pin", "digital", "9")]);
// a station's block, whose ports say which pins they are
const MOTOR: BlockDef = {
  ...block("motor", "Motor", []),
  linked: true,
  inputs: [
    { id: "9", type: "signal", pin: "pwm_out" },
    { id: "load", type: "signal" },
  ],
  outputs: [{ id: "4", type: "signal", pin: "analog_in" }],
};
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

test("a station's block holds the pins that its ports say, and a new block gets another", () => {
  const nodes = fromGraph({ nodes: [{ id: "m", type: "motor" }], edges: [] }, [MOTOR]).nodes;
  assert.deepEqual(
    heldPins(nodes).map((h) => [h.block, h.pin, h.label]),
    [
      ["m", "9", "Motor"],
      ["m", "4", "Motor"],
    ],
  );
  const at = { block: "p", setting: "pin", list: "pwm" as const };
  assert.deepEqual(pinNote("9", at, heldPins(nodes), new Set(), BOARD), {
    meta: "Motor",
    disabled: true,
    why: "Motor uses it",
  });
  assert.deepEqual(freePins(PWM, nodes, BOARD), { pin: "3" });
  const off = fromGraph({ nodes: [{ id: "m", type: "motor", commented: true }], edges: [] }, [MOTOR]).nodes;
  assert.deepEqual(heldPins(off), []);
});

test("a block on a pin that another has is marked, in the engine's words; both where neither was first", () => {
  const nodes = (more: { id: string; type: string; params?: Record<string, string>; commented?: boolean }[]) =>
    fromGraph({ nodes: more, edges: [] }, [MOTOR, PWM, ENCODER]).nodes;
  const said = (more: Parameters<typeof nodes>[0]) => Object.fromEntries(takenPins(nodes(more)));
  const motor = { id: "m", type: "motor" };
  const nine = { id: "p", type: "pwm" };
  assert.deepEqual(said([nine, motor]), { p: "9 is already used by Motor" }, "whichever was placed first");
  assert.deepEqual(said([motor, { id: "e", type: "encoder", params: { a: "2", b: "4" } }]), {
    e: "4 is already used by Motor",
  });
  const other = `9 is already used by ${PWM.label}`;
  assert.deepEqual(said([nine, { id: "q", type: "pwm" }]), { p: other, q: other });
  assert.deepEqual(said([motor, { id: "n", type: "motor" }]), {
    m: "9 is already used by Motor",
    n: "9 is already used by Motor",
  });
  assert.deepEqual(said([{ ...motor, commented: true }, nine]), {});
  assert.deepEqual(said([motor, { ...nine, commented: true }]), {});
  assert.deepEqual(said([motor, { id: "e", type: "encoder", params: { a: "2", b: "2" } }]), {}, "a block's own two");
});

test("the pins the blocks hold, with a block commented out left out", () => {
  const nodes = flow([
    { id: "p", type: "pwm" },
    { id: "e", type: "encoder", params: { a: "2", b: "4" } },
    { id: "off", type: "pwm", params: { pin: "3" }, commented: true },
    { id: "new", type: "encoder" }, // no pins yet: it holds none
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
    { id: "e", type: "encoder", params: { a: "2", b: "3" } },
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

test("a pin set in a subsystem's settings is held by that setting, through one subsystem in another", () => {
  const [block] = flow([{ id: "p", type: "pwm" }]);
  const group = (id: string, name: string, value: unknown, parentId?: string) =>
    ({
      id,
      type: "frame",
      parentId,
      data: { mask: [{ name, type: "text", value: "9" }], values: { [name]: value } },
    }) as unknown as FlowNode;
  const nodes = [
    group("outer", "drive", "3"),
    group("inner", "pin", { var: "drive" }, "outer"),
    { ...block, parentId: "inner", data: { ...block.data, params: { pin: { var: "pin" } } } } as FlowNode,
  ];
  assert.deepEqual(
    heldPins(nodes).map((h) => [h.block, h.setting, h.pin]),
    [["outer", "drive", "3"]],
  );
  assert.deepEqual(groupPins(nodes), { [settingKey("inner", "pin")]: "pwm", [settingKey("outer", "drive")]: "pwm" });
});

test("a new block takes a free pin of the board: its own default where it can", () => {
  const nodes = flow([{ id: "p", type: "pwm" }]);
  assert.deepEqual(freePins(PWM, nodes, BOARD), { pin: "3" });
  assert.deepEqual(freePins(PWM, [], BOARD), {});
  // a servo takes the timer of pin 9 away from PWM, not from itself
  assert.deepEqual(freePins(PWM, flow([{ id: "s", type: "servo", params: { pin: "4" } }]), BOARD), { pin: "3" });
  // both of an encoder's pins, one after the other
  assert.deepEqual(freePins(ENCODER, [], BOARD), { a: "2", b: "3" });
  // every pin that could be `a` is had: the first, which a program then refuses by both blocks' names
  assert.deepEqual(freePins(ENCODER, flow([{ id: "e", type: "encoder", params: { a: "2", b: "3" } }]), BOARD), {
    a: "2",
    b: "4",
  });
  // no board to go by: none is made up
  assert.deepEqual(freePins(ENCODER, [], undefined), {});
  assert.deepEqual(freePins(PWM, nodes, undefined), {});
});

test("a pin's list is the board's, with the pin it holds; without a board that one alone", () => {
  assert.deepEqual(pinOptions("pwm", "3", BOARD), ["3", "9"]);
  assert.deepEqual(pinOptions("pwm", "4", BOARD), ["3", "9", "4"]);
  assert.deepEqual(pinOptions("pwm", "", BOARD), ["3", "9"]);
  assert.deepEqual(pinOptions("pwm", "4"), ["4"]);
  assert.deepEqual(pinOptions("pwm", ""), []);
});

test("the board whose pins are listed: the flow's, else the only one installed", () => {
  const other = { ...BOARD, id: "kit/other" };
  assert.equal(pinBoardOf([BOARD, other], "kit/other"), other);
  assert.equal(pinBoardOf([BOARD, other], undefined), undefined);
  assert.equal(pinBoardOf([BOARD], undefined), BOARD);
  // a flow for a board that isn't installed: not another one's pins
  assert.equal(pinBoardOf([BOARD], "kit/other"), undefined);
  assert.equal(pinBoardOf([], undefined), undefined);
});
