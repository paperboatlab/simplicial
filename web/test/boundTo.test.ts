// What a bound param has now (boundTo.ts), found as a run fills it in (pss.ts resolveMasks), and the value Unbind keeps.
import assert from "node:assert/strict";
import { test } from "node:test";
import { boundTo, heldBy, type Known, type Round } from "../src/flow/boundTo.ts";
import { resolveMasks } from "../src/flow/pss.ts";
import type { Graph, ParamDef, ParamValue } from "../src/protocol.ts";

const known: Known = {
  list: [
    { name: "kp", type: "number", value: 4 },
    { name: "twice", type: "number", expr: "kp * 2" },
    { name: "scheme", type: "enum", value: "back_calc", options: ["clamp", "back_calc"] },
    { name: "unsent", type: "matrix", note: "too large" },
  ],
  values: { kp: 4, twice: 8, scheme: "back_calc", removed: 3 },
};

test("a name stands for its variable's value: a formula's as the station has worked it out", () => {
  assert.deepEqual(boundTo({ var: "scheme" }, known), { value: "back_calc", name: "scheme", group: undefined });
  assert.equal(boundTo({ var: "twice" }, known).value, 8);
  assert.equal(boundTo({ expr: " kp " }, known).value, 4, "a formula that is a name alone");
  assert.equal(boundTo({ var: "kp" }, { list: known.list, values: {} }).value, 4, "the station hasn't said yet");
});

test("what can't be known has no value: a variable that is gone, one without a value, a formula", () => {
  assert.deepEqual(boundTo({ var: "removed" }, known), { value: undefined, name: "removed", group: undefined });
  assert.equal(boundTo({ var: "unsent" }, known).value, undefined);
  assert.deepEqual(boundTo({ expr: "kp / 2" }, known), { value: undefined, name: "", group: undefined });
});

test("inside subsystems a name is the nearest one's parameter, as a run fills it in", () => {
  // `outer` holds `inner`, which holds the block; a frame between them has no parameters
  const flow: Graph = {
    nodes: [
      {
        id: "b",
        type: "x",
        params: {
          own: { var: "mode" },
          default: { var: "size" },
          sibling: { var: "copy" },
          outside: { var: "kp" },
          passed: { var: "scheme" },
          shadowed: { var: "level" },
          formula: { var: "half" },
        },
      },
    ],
    edges: [],
    groups: [
      {
        id: "outer",
        kind: "subsystem",
        nodes: [],
        mask: [
          { name: "level", type: "number", value: 1 },
          { name: "scheme", type: "text", value: "none" },
          { name: "mode", type: "text", value: "slow" },
        ],
        values: { scheme: { var: "scheme" } },
      },
      { id: "frame", kind: "visual", nodes: [], parent: "outer" },
      {
        id: "inner",
        kind: "subsystem",
        nodes: ["b"],
        parent: "frame",
        mask: [
          { name: "mode", type: "text", value: "fast" },
          { name: "size", type: "number", value: 5 },
          { name: "copy", type: "number", value: 0 },
          { name: "level", type: "number", value: 0 },
          { name: "half", type: "number", expr: "size / 2" },
        ],
        values: { mode: { var: "mode" }, copy: { var: "size" }, level: 7 },
      },
    ],
  };
  const groups = new Map(flow.groups!.map((g) => [g.id, g as Round]));
  const now = (param: string) => boundTo(flow.nodes[0].params![param], known, "inner", (id) => groups.get(id));
  assert.deepEqual(now("own"), { value: "slow", name: "", group: "inner" }, "its value is the outer one's own");
  assert.equal(now("default").value, 5);
  assert.equal(now("sibling").value, 5);
  assert.deepEqual(now("outside"), { value: 4, name: "kp", group: undefined }, "no subsystem has a kp");
  assert.deepEqual(now("passed"), { value: "back_calc", name: "scheme", group: "outer" });
  assert.equal(now("shadowed").value, 7);
  assert.deepEqual(now("formula"), { value: undefined, name: "", group: "inner" });
  // the same as what the station is sent
  const run = resolveMasks(flow).nodes[0].params!;
  for (const [param, sent] of Object.entries(run)) {
    const value = typeof sent === "object" ? boundTo(sent, known).value : sent;
    assert.deepEqual(now(param).value, value, param);
  }
});

test("Unbind keeps the value as the param holds it, of every kind; one it can't hold is none", () => {
  const def = (type: string, more: object = {}) => ({ id: "p", type, default: 0, ...more }) as unknown as ParamDef;
  const held: [ParamDef, unknown, ParamValue | undefined][] = [
    [def("number"), 0.123456789, 0.123456789], // not as its row shows it
    [def("number"), true, 1],
    [def("boolean"), true, true],
    [def("boolean"), false, false],
    [def("boolean"), 2, true],
    [def("text"), "400", "400"],
    [def("file"), "rig.csv", "rig.csv"],
    [def("matrix"), "1 0; 0 1", "1 0; 0 1"],
    [
      def("matrix"),
      [
        [1, 2],
        [3, 4],
      ],
      "1 2; 3 4",
    ],
    [def("enum", { options: ["clamp", "back_calc"] }), "back_calc", "back_calc"],
    [def("enum", { options: ["clamp", "back_calc"] }), "other", undefined],
    [def("text"), undefined, undefined],
    [def("number"), "4", undefined],
  ];
  for (const [d, value, kept] of held) assert.deepEqual(heldBy(d, value), kept, `${d.type}: ${JSON.stringify(value)}`);
});
