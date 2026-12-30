// Which wires may join which ports on the Flow canvas, and what type a new wire takes (src/flow/wireRules.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import type { Connection } from "@xyflow/react";
import type { FlowNode, Wire } from "../src/flow/flowModel.ts";
import { makeNode, makeWire } from "../src/flow/flowModel.ts";
import { GHOST_IN, GHOST_OUT, portHandle, STORY_DEF } from "../src/flow/groups.ts";
import { isGhost, newPortType, wireRules } from "../src/flow/wireRules.ts";
import type { BlockDef, PortDef } from "../src/protocol.ts";

const def = (type: string, inputs: PortDef[], outputs: PortDef[]): BlockDef => ({
  type,
  label: type,
  kind: "function",
  inputs,
  outputs,
  params: [],
});
const nodes: FlowNode[] = [
  makeNode(def("sine", [], [{ id: "y", type: "signal" }]), "sine", 0, 0),
  makeNode(
    def(
      "gain",
      [{ id: "u", type: "signal" }],
      [
        { id: "y", type: "signal" },
        { id: "m", type: "signal", unit: "m" },
        { id: "t", type: "signal", matrix: true },
        { id: "l", type: "numbers" },
      ],
    ),
    "gain",
    200,
    0,
  ),
  makeNode(
    def(
      "scope",
      [
        { id: "a", type: "signal" },
        { id: "s", type: "signal", unit: "s" },
        { id: "q", type: "signal", matrix: true },
        { id: "z", type: "any" },
      ],
      [],
    ),
    "scope",
    400,
    0,
  ),
  makeNode(def("camera", [], [{ id: "img", type: "image" }]), "camera", 0, 200),
  makeNode(def("act", [{ id: "in", type: "step" }], [{ id: "next", type: "step" }]), "act", 200, 200),
  {
    id: "story",
    type: "frame",
    position: { x: 0, y: 400 },
    data: { kind: "story", name: "story" },
  } as unknown as FlowNode,
];
const wire = (source: string, sourceHandle: string, target: string, targetHandle: string): Connection => ({
  source,
  sourceHandle,
  target,
  targetHandle,
});
const rules = wireRules(nodes, {});

test("a block's ports are its def's; a story's are its step in and next; anything else has none", () => {
  assert.equal(rules.defOf("gain")?.type, "gain");
  assert.equal(rules.defOf("story"), STORY_DEF);
  assert.equal(rules.defOf("nowhere"), undefined);
});

test("signal to signal joins, and the wire is a signal; a block never wires to itself", () => {
  const c = wire("sine", "y", "gain", "u");
  assert.equal(rules.refusal(c), null);
  assert.equal(rules.isValidConnection(c), true);
  assert.equal(rules.wireType(c), "signal");
  assert.equal(rules.isValidConnection(wire("gain", "y", "gain", "u")), false);
});

test("a port that isn't there, a step to a signal and two units refuse, saying why", () => {
  assert.equal(rules.refusal(wire("sine", "nope", "gain", "u")), "that port is not there");
  assert.equal(rules.refusal(wire("sine", "y", "gain", "nope")), "that port is not there");
  assert.equal(rules.refusal(wire("act", "next", "gain", "u")), "joins a step port to a signal port");
  assert.equal(rules.refusal(wire("gain", "m", "scope", "s")), "carries m into a port in s");
  assert.equal(rules.refusal(wire("gain", "m", "scope", "a")), null); // a port with no unit takes any
  assert.equal(rules.isValidConnection(wire("act", "next", "gain", "u")), false);
});

test("a matrix joins a matrix's input, one of any type, and a number's: the run sees its size", () => {
  assert.equal(rules.refusal(wire("gain", "t", "scope", "a")), null);
  assert.equal(rules.isValidConnection(wire("gain", "t", "scope", "a")), true);
  assert.equal(rules.refusal(wire("gain", "t", "scope", "q")), null);
  assert.equal(rules.refusal(wire("gain", "t", "scope", "z")), null);
});

test("a list joins a matrix's input, as its column, and no input for one number", () => {
  assert.equal(rules.refusal(wire("gain", "l", "scope", "q")), null);
  assert.equal(rules.refusal(wire("gain", "l", "scope", "a")), "joins a numbers port to a signal port");
});

test("a wire takes its source port's type: an image wire from an image port", () => {
  assert.equal(rules.wireType(wire("camera", "img", "scope", "a")), "image");
  assert.equal(rules.wireType(wire("nowhere", "y", "scope", "a")), "signal"); // no def: a signal
});

test("a wire to a collapsed group's port is a wire to the block inside it", () => {
  const shown: Connection = {
    source: "group",
    sourceHandle: portHandle("sine", "y"),
    target: "gain",
    targetHandle: "u",
  };
  assert.deepEqual(rules.real(shown), wire("sine", "y", "gain", "u"));
  assert.equal(rules.isValidConnection(shown), true);
  const into: Connection = {
    source: "sine",
    sourceHandle: "y",
    target: "group",
    targetHandle: portHandle("sine", "y"),
  };
  assert.equal(rules.isValidConnection(into), false); // inside, it is the same block
});

test("a subsystem's dashed + port takes any wire but a step, and only where In and Out blocks are", () => {
  assert.equal(rules.refusal(wire("sine", "y", "sub", GHOST_IN)), null);
  assert.equal(rules.refusal(wire("sub", GHOST_OUT, "scope", "a")), null);
  assert.equal(
    rules.refusal(wire("act", "next", "sub", GHOST_IN)),
    "a step wire joins a story's in and next, not a new port",
  );
  assert.equal(rules.refusal(wire("sine", "nope", "sub", GHOST_IN)), "that port is not there");
  assert.equal(
    wireRules(nodes, {}, false).refusal(wire("sine", "y", "sub", GHOST_IN)),
    "this station has no In and Out blocks (the engine's group package)",
  );
});

test("the canvas's check: null when the ports fit, words when not, none for a block wired to itself", () => {
  assert.equal(rules.check(wire("sine", "y", "gain", "u")), null);
  assert.equal(rules.check(wire("act", "next", "gain", "u")), "joins a step port to a signal port");
  assert.equal(rules.check(wire("gain", "y", "gain", "u")), "");
  // inside a collapsed group, it is the same block: no wire, and no words
  assert.equal(
    rules.check({ source: "gain", sourceHandle: "y", target: "group", targetHandle: portHandle("gain", "u") }),
    "",
  );
});

test("a wire to or from a dashed + port adds a port; any other wire doesn't", () => {
  assert.equal(isGhost(wire("sine", "y", "sub", GHOST_IN)), true);
  assert.equal(isGhost(wire("sub", GHOST_OUT, "scope", "a")), true);
  assert.equal(isGhost(wire("sine", "y", "scope", "a")), false);
});

test("a new In takes its source's type; a new Out its reader's, a signal when the reader has no such port", () => {
  const { defOf } = rules;
  assert.equal(
    newPortType(wire("camera", "img", "sub", GHOST_IN), () => "image", defOf),
    "image",
  );
  assert.equal(
    newPortType(wire("sub", GHOST_OUT, "scope", "s"), () => "wrong", defOf),
    "signal",
  );
  assert.equal(
    newPortType(wire("sub", GHOST_OUT, "act", "in"), () => "wrong", defOf),
    "step",
  );
  assert.equal(
    newPortType(wire("sub", GHOST_OUT, "other", "x"), () => "wrong", defOf),
    "signal",
  );
});

test("a physical port's wire is drawn as its net's, whatever it was loaded as; any other as its own type", () => {
  const port = (id: string): PortDef => ({ id, type: "signal" });
  const resistor: BlockDef = {
    ...def("resistor", [port("p")], [port("n")]),
    view: {
      compact: true,
      icon: {
        g: [],
        ports: [
          { id: "p", class: "Pin", side: "left", at: 50 },
          { id: "n", class: "Pin", side: "right", at: 50 },
        ],
      },
    },
  };
  const physical = wireRules([makeNode(resistor, "r1", 0, 0), makeNode(resistor, "r2", 200, 0), ...nodes], {
    Pin: { kind: "acausal", handle: "square", size: 8, weight: 1.2 },
  });
  const loaded = (source: string, sourceHandle: string, target: string, targetHandle: string): Wire =>
    makeWire(wire(source, sourceHandle, target, targetHandle), "signal");
  assert.equal(physical.drawnType(loaded("r1", "n", "r2", "p")), "net-12");
  assert.equal(physical.drawnType(loaded("sine", "y", "gain", "u")), "signal");
  assert.equal(physical.drawnType(makeWire(wire("act", "next", "act", "in"), "step")), "step");
});
