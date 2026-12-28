// The Tune window's rules: where the sliders stand and what they ask, the table, the plots' axes, and where Apply writes.
import assert from "node:assert/strict";
import { test } from "node:test";
import { fromGraph, toFlow } from "../src/flow/flowGraph.ts";
import {
  type Answer,
  asked,
  axisFor,
  changes,
  isPid,
  keptAt,
  keyOf,
  onlyShows,
  labelsOf,
  outputsShown,
  ownSpeed,
  padded,
  placeIn,
  plantRests,
  plantText,
  rows,
  runKey,
  type Stands,
  START,
  strengthAt,
  type Swinging,
  swingSpan,
  ticksIn,
  tune,
  type TuneAction,
  unread,
  valueAt,
  writes,
  written,
} from "../src/flow/tune.ts";
import type { BlockDef, Graph, TunedLoop, Variables } from "../src/protocol.ts";
import { runTakes } from "../src/runNotch.ts";

const number = (id: string, value: number) => ({ id, type: "number" as const, default: value });
const PID: BlockDef = {
  type: "pid",
  label: "PID",
  kind: "function",
  inputs: [{ id: "e", type: "signal" }],
  outputs: [{ id: "u", type: "signal" }],
  params: [
    ...[number("kp", 1), number("ki", 0), number("kd", 0), number("u_min", -10), number("u_max", 10)],
    { id: "anti_windup", type: "enum", default: "clamp", options: ["clamp", "back"] },
  ],
};
const gains = (kp: number, ki = 0, kd = 0) => ({ kp, ki, kd });
const loop = (g: TunedLoop["gains"], more: Partial<TunedLoop> = {}): TunedLoop => ({
  gains: g,
  stable: true,
  crossover: 8,
  gain_margin: null,
  phase_margin: 43,
  rise_time: 0.2134,
  overshoot: 9.84,
  settling_time: 1.21,
  drop: 9.52,
  y: [0, 1],
  u: [0, 1],
  ...more,
});
const plant = { num: [400], den: [1, 12, 20], delay: 0 };
const answer = (more: Partial<Answer>): Answer => ({
  type: "tune.result",
  id: "tune-1",
  pid: "c",
  plant,
  kind: "PI",
  t: [0, 1],
  now: loop(gains(0.4, 0.8)),
  new: loop(gains(0.1, 0.2), { crossover: 3, phase_margin: 60 }),
  ...more,
});
const after = (...actions: TuneAction[]) => actions.reduce(tune, START);
// `key`: of the flow it was asked about
const answers = (a: Answer, moved = false, measured = false, key = "a"): TuneAction => ({
  type: "answer",
  answer: a,
  moved,
  measured,
  key,
});
const ends = (measured: Partial<Extract<TuneAction, { type: "measured" }>["measured"]>, key = "a"): TuneAction => ({
  type: "measured",
  measured: { type: "tune.measured", id: "m", pid: "c", ...measured },
  key,
});
const flows = (key: string): TuneAction => ({ type: "flow", key });

test("the block is a PID by its ports and its params, whatever its type is called", () => {
  assert.equal(isPid(PID), true);
  assert.equal(isPid({ ...PID, type: "heater_pid" }), true);
  assert.equal(isPid({ ...PID, inputs: [{ id: "u", type: "signal" }] }), false);
  assert.equal(isPid({ ...PID, params: PID.params.filter((p) => p.id !== "ki") }), false);
});

test("on a stable loop the sliders stand where its gains are, and nothing is changed", () => {
  const s = after(answers(answer({})));
  assert.deepEqual([s.kind, s.speed, s.damping, s.moved], ["PI", 8, 43, false]);
  assert.deepEqual(s.tuned?.gains, gains(0.4, 0.8));
  assert.deepEqual(asked(s), {});
  assert.deepEqual(changes(s.answer?.now?.gains, s.tuned?.gains), [
    { gain: "kp", from: "0.4", to: undefined },
    { gain: "ki", from: "0.8", to: undefined },
  ]);
  // both ends are well beyond the present loop and the one it proposes
  assert.deepEqual(s.ends, { speed: [0.5, 48], damping: [35, 80] });
});

test("on a loop that isn't stable, or without numbers, they stand at the gains it proposes", () => {
  for (const now of [loop(gains(9, 9), { stable: false }), loop(gains(9), { crossover: null }), undefined]) {
    const s = after(answers(answer({ now })));
    assert.deepEqual([s.speed, s.damping, s.tuned?.gains.kp], [3, 60, 0.1]);
  }
  // no gains at all: at the plant's own speed, for the person to go on from
  const none = after(answers(answer({ now: undefined, new: undefined, error: "No PI was found" })));
  assert.deepEqual([none.speed.toFixed(3), none.damping, none.tuned], ["4.472", 60, null]);
  assert.equal(unread(none), false);
  assert.equal(ownSpeed({ num: [1], den: [60, 1], delay: 4 }), 0.25, "not faster than its dead time lets it");
});

test("a slider asks for its place, and keeps it when the answer comes", () => {
  const moved = after(answers(answer({})), { type: "speed", value: 4 });
  assert.deepEqual(asked(moved), { kind: "PI", crossover: 4, phase_margin: 43 });
  const s = tune(moved, answers(answer({ new: loop(gains(0.2, 0.5), { crossover: 4.1 }) }), true));
  assert.deepEqual([s.speed, s.tuned?.gains, s.moved], [4, gains(0.2, 0.5), true]);
  assert.deepEqual(asked(tune(s, { type: "kind", kind: "PID" })), { kind: "PID", crossover: 4, phase_margin: 43 });
  assert.equal(tune(s, { type: "kind", kind: "PI" }), s);
  // what was asked before the slider moved says where the sliders stood: it doesn't take the knob back
  const late = tune(s, answers(answer({}), true));
  assert.equal(late.speed, 4);
});

test("other gains in the PID, by Apply or an undo, are a new start on the same ends", () => {
  const s = after(answers(answer({})), { type: "speed", value: 4 }, answers(answer({}), true));
  const applied = tune(s, answers(answer({ now: loop(gains(0.2, 0.5), { crossover: 4, phase_margin: 50 }) }), true));
  assert.deepEqual([applied.speed, applied.damping, applied.moved], [4, 50, false]);
  assert.deepEqual(applied.ends, s.ends);
  assert.deepEqual(asked(applied), {});
  // far off, they go where the gains are
  const far = tune(s, answers(answer({ now: loop(gains(9, 9), { crossover: 100, phase_margin: 20.4 }) }), true));
  assert.deepEqual(far.ends, { speed: [100 / 6, 600], damping: [20, 80] });
});

test("a plant that can't be read is measured, and its answers are a new start with it", () => {
  const no = after(answers(answer({ plant: undefined, now: undefined, new: undefined, error: "f(t) isn't linear" })));
  assert.equal(unread(no), true);
  const swing = (t: number[]): Swinging => ({
    ...{ type: "tune.measuring", id: "m", pid: "c", measured: ["tank", "y"] },
    ...{ around: 1.5, held: 0.37, push: 0.1, band: 0.4, done: 0, of: 4, t, y: t, u: t },
  });
  let s = tune(no, { type: "measure" });
  s = tune(tune(s, { type: "swing", swing: swing([1, 2]) }), { type: "swing", swing: swing([3]) });
  assert.deepEqual([s.measuring, s.swing?.t, s.swing?.last?.around], [true, [1, 2, 3], 1.5]);
  const measured = { num: [1], den: [1, 0.124], delay: 0, around: 1.5, held: 0.37 };
  const got = tune(s, ends({ plant: measured, fit: 99.9 }));
  assert.deepEqual([got.measuring, got.answer, got.ends], [false, null, null]);
  assert.deepEqual(asked(got), { plant: measured });
  const other = tune(got, flows("b"));
  assert.deepEqual([other.plant, other.swing], [null, null], "another flow round the PID: it is measured again");
  assert.equal(tune(no, flows("b")), no);
  // stopped, or out of its band: why, and what was seen stays
  const why = tune(s, ends({ error: "Stopped" }));
  assert.deepEqual([why.measuring, why.plant, why.why, why.swing?.t.length], [false, null, "Stopped", 3]);
  assert.equal(tune(why, { type: "measure" }).why, "");
});

test("a change to the flow while it measured: why there is no plant stays, or is said", () => {
  const no = answers({ ...answer({ plant: undefined, now: undefined, new: undefined }), error: "x is not linear" });
  const found = ends({ plant: { ...plant, around: 1, held: 0 }, fit: 99 });
  // stopped or failed: the station's words, of the flow they were said in; the swing goes with its flow, and what the
  // station last said of the flow stays
  const failed = after(no, { type: "measure" }, ends({ error: "Stopped" }, "a"), flows("b"));
  assert.deepEqual([failed.why, failed.whyFor, failed.swing], ["Stopped", "a", null]);
  assert.equal(failed.answer?.error, "x is not linear");
  // it measured the flow before: thrown away, and said of the flow as it is now
  const gone = after(no, { type: "measure" }, found, flows("b"));
  assert.deepEqual([gone.plant, gone.swing], [null, null]);
  assert.deepEqual([gone.why, gone.whyFor], ["The flow changed while it measured: measure the plant again", "b"]);
  // once its answer is there, a change is not one while it measured
  const seen = answers(answer({}), false, true);
  assert.equal(after(no, { type: "measure" }, found, seen, flows("b")).why, "");
  // what was asked before the plant was there is not its answer, nor what was asked with it once it has gone
  assert.equal(after(no, { type: "measure" }, found, no).answer, null);
  assert.equal(after(no, { type: "measure" }, found, flows("b"), seen).answer, null);
  // an answer is of the flow it was asked about
  assert.equal(after(answers(answer({}), false, false, "b")).answered, "b");
});

test("what the window holds belongs to a key: of the flow, the station's objects and its build, not of looks", () => {
  const graph: Graph = {
    nodes: [
      { id: "c", type: "pid", params: { kp: 1, ki: 0, kd: 0 } },
      { id: "tank", type: "integrator" },
      { id: "seen", type: "scope" },
    ],
    edges: [{ from: ["c", "u"], to: ["tank", "u"] }],
    groups: [{ id: "g", kind: "subsystem", label: "Vessel", nodes: ["tank"], pos: [0, 0] }],
  };
  const object = { id: "o", type: "tiny", props: { k: 1 }, pos: [0, 0] as [number, number] };
  const stands: Stands = {
    ...{ graph, variables: [], julix: [], station: { objects: [object] }, build: 0 },
    unseen: new Set(["seen"]),
  };
  const key = (more: Partial<Stands>, pid = "c") => keyOf({ ...stands, ...more }, pid);
  const was = key({});
  const group = (more: object) => ({ graph: { ...graph, groups: [{ ...graph.groups![0], ...more }] } });
  const looks = [{ label: "Barrel" }, { pos: [40, 0] }, { collapsed: true }, { ports: { "tank::u": "top" } }];
  for (const look of [...looks, { nodes: ["tank", "seen"] }]) assert.equal(key(group(look)), was, JSON.stringify(look));
  const frame = { id: "f", kind: "visual" as const, label: "Round", nodes: ["tank"], parent: "g" };
  const framed = { ...graph, groups: [{ ...graph.groups![0], nodes: [] }, frame] };
  assert.equal(key({ graph: framed }), was, "a frame is only drawn round blocks");
  assert.equal(key({ station: { objects: [{ ...object, pos: [9, 9] }] } }), was);
  const others: Partial<Stands>[] = [
    group({ nodes: [] }),
    group({ values: { area: 2 } }),
    { station: { objects: [{ ...object, props: { k: 3 } }] } },
    { station: { objects: [] } },
    { variables: [{ name: "level", type: "number", value: 1 }] },
    { build: 1 },
  ];
  for (const other of others) assert.notEqual(key(other), was, JSON.stringify(other));
  // one of Julix's that only an object of the station is bound to
  const bound = { station: { objects: [{ ...object, props: { k: { var: "drag" } } }] } };
  const live = (value: number) => key({ ...bound, julix: [{ name: "drag", type: "number", value }] });
  assert.notEqual(live(2), live(3));
  // the PID's gains count for an answer, not for what was measured
  const tuned = { graph: { ...graph, nodes: [{ ...graph.nodes[0], params: { kp: 2 } }, ...graph.nodes.slice(1)] } };
  assert.equal(
    key({ graph: { ...graph, nodes: [{ ...graph.nodes[0], params: { kp: 3 } }, ...graph.nodes.slice(1)] } }),
    key(tuned),
  );
  assert.notEqual(key(tuned, ""), key({}, ""));
});

test("a run that goes has the key of what it was given, but for the variables that can be moved during it", () => {
  const graph: Graph = {
    nodes: [
      { id: "c", type: "pid", params: { kp: 1, ki: 0, kd: 0 } },
      { id: "tank", type: "transfer_fn", params: { den: { var: "area" } } },
    ],
    edges: [{ from: ["c", "u"], to: ["tank", "u"] }],
  };
  const variables: Variables = [
    { name: "area", type: "number", value: 2 },
    { name: "leak", type: "number", value: 1, tunable: true },
  ];
  const object = { id: "o", type: "tiny", props: { k: 1 } };
  const took = { graph, variables, julix: [], station: { objects: [object] }, unseen: new Set<string>() };
  const now = (more: Partial<Stands>): Stands => ({ ...took, build: 0, ...more });
  const same = (more: Partial<Stands>) => runKey(took, now(more), "c") === keyOf(now(more), "c");
  assert.ok(same({}));
  assert.ok(same({ variables: [variables[0], { ...variables[1], value: 5 }] }), "a tunable value reaches the run");
  const gained = { graph: { ...graph, nodes: [{ ...graph.nodes[0], params: { kp: 3 } }, graph.nodes[1]] } };
  assert.ok(same(gained), "the PID's gains are no part of its plant");
  const others: Partial<Stands>[] = [
    { variables: [{ ...variables[0], value: 3 }, variables[1]] },
    { variables: [variables[0], { name: "leak", type: "number", value: 5 }] },
    { graph: { ...graph, nodes: [graph.nodes[0], { ...graph.nodes[1], params: { den: "1 3" } }] } },
    { station: { objects: [{ ...object, props: { k: 3 } }] } },
  ];
  for (const other of others) assert.ok(!same(other), JSON.stringify(other));
});

test("a plant rests on no note, plot or card, and on no gain of its PID", () => {
  const c = { id: "c", type: "pid", params: { kp: 1, ki: 0, kd: 0 } };
  const tank = { id: "tank", type: "integrator", params: {} };
  const bare: Graph = { nodes: [c, tank], edges: [{ from: ["c", "u"], to: ["tank", "u"] }] };
  const level: Variables = [{ name: "level", type: "number", value: 1 }];
  const noted: Graph = {
    nodes: [
      { ...c, params: { kp: 2, ki: 3, kd: 4 }, comment: "mine", unfolded: true },
      tank,
      { id: "words", type: "comment", params: { text: "A tank" } },
      { id: "seen", type: "scope", params: {} },
    ],
    edges: [...bare.edges, { from: ["tank", "y"], to: ["seen", "in"] }],
  };
  const words = [{ ...level[0], note: "the set point", group: "tank", min: 0, max: 2, step: 0.1 }];
  const unseen = new Set(["words", "seen"]);
  const rests = (graph: Graph, variables: Variables) => runTakes(...plantRests(graph, variables, "c", unseen));
  assert.equal(rests(noted, words), rests(bare, level));
  assert.notEqual(rests({ ...bare, nodes: [c, { ...tank, params: { initial: 1 } }] }, level), rests(bare, level));
  assert.notEqual(rests(bare, [{ ...level[0], value: 2 }]), rests(bare, level));
  assert.notEqual(rests({ ...bare, nodes: [c, { ...tank, commented: true }] }, level), rests(bare, level));
});

test("a Note, and a block that only shows what it gets, are what no plant rests on", () => {
  const monitor: BlockDef = { ...PID, type: "scope", kind: "monitor", inputs: [{ id: "in", type: "signal" }] };
  assert.equal(onlyShows({ ...monitor, outputs: [] }), true);
  assert.equal(onlyShows({ ...PID, type: "comment", inputs: [], outputs: [] }), true);
  assert.equal(onlyShows(monitor), false, "a Switch of the Board gives a signal");
  assert.equal(onlyShows({ ...PID, outputs: [] }), false, "an output of a station's hardware has no wire back either");
});

test("a slider's place and its value go both ways; the push goes from a quarter to four times", () => {
  for (const ratio of [true, false])
    for (const v of [0.5, 3, 48]) {
      const back = valueAt(placeIn(v, [0.5, 48], ratio), [0.5, 48], ratio);
      assert.ok(Math.abs(back / v - 1) < 1e-12, `${v}`);
    }
  assert.equal(placeIn(1000, [0.5, 48], true), 1);
  assert.deepEqual([0, 0.5, 1].map(strengthAt), [0.25, 1, 4]);
});

test("the table has two digits, whole numbers from 100 on, and a dash for what a loop never gets to", () => {
  const r = rows(loop(gains(1), { rise_time: null, settling_time: 1234.5, phase_margin: null }), loop(gains(1)));
  assert.deepEqual(
    r.map((x) => [x.label, x.now, x.tuned]),
    [
      ["90 % after", "–", "0.21 s"],
      ["Overshoot", "9.8 %", "9.8 %"],
      ["Settled after", "1235 s", "1.2 s"],
      ["Drop under load", "9.5", "9.5"],
      ["Phase margin", "–", "43°"],
    ],
  );
  assert.ok(rows(undefined, null).every((x) => x.now === "–" && x.tuned === "–"));
});

test("the plant is written as its plate writes it", () => {
  assert.equal(plantText(plant), "400 / (s² + 12s + 20)");
  assert.equal(plantText({ num: [2, 1], den: [1, 0], delay: 0.25 }), "(2s + 1) / s after 0.25 s");
  assert.equal(plantText({ num: [0.0166667], den: [1, 0.0166667], delay: 0 }), "0.01667 / (s + 0.01667)");
  assert.equal(plantText({ num: [3], den: [1], delay: 0 }), "3");
});

test("only the gains that change have a new number, of three digits", () => {
  assert.deepEqual(changes(gains(0.4, 0.8), gains(0.086432, 0.8, 0.0123456)), [
    { gain: "kp", from: "0.4", to: 0.0864 },
    { gain: "ki", from: "0.8", to: undefined },
    { gain: "kd", from: "0", to: 0.0123 },
  ]);
  assert.deepEqual(changes(undefined, gains(2)), [{ gain: "kp", from: undefined, to: 2 }]);
});

test("an axis has round ticks and stands still while its data stay in it", () => {
  assert.deepEqual(ticksIn(-3, 105, 4), [0, 50, 100]);
  assert.deepEqual(ticksIn(0, 0.3, 3), [0, 0.1, 0.2, 0.3]);
  const y = axisFor([0, 100], 4, null);
  assert.ok(y.lim[0] < 0 && y.lim[1] > 100);
  assert.equal(axisFor([0, 90, NaN, Infinity], 4, y), y);
  assert.notEqual(axisFor([0, 130], 4, y), y, "it holds more");
  assert.notEqual(axisFor([0, 30], 4, y), y, "it was far too large");
  assert.deepEqual(axisFor([], 4, null).lim, [0, 1]);
  assert.ok(axisFor([5, 5], 4, null).lim[1] > 5, "a flat line has room too");
  assert.deepEqual(padded(["0", "150"], 4), ["   0", " 150"]);
  // room for the rest of the swing, in steps
  assert.equal(swingSpan(1, 0), 2);
  assert.equal(swingSpan(1.9, 2), 2);
  assert.equal(swingSpan(2.1, 2), 4);
});

test("an axis's numbers never read the same, however close its ends are", () => {
  for (const values of [
    [101325, 101326],
    [1766700000, 1766700600],
  ]) {
    const labels = labelsOf(axisFor(values, 4, null).ticks);
    assert.equal(new Set(labels).size, labels.length, labels.join(" "));
  }
});

test("a loop that runs away doesn't flatten the other one's output", () => {
  const calm = loop(gains(1), { stable: true, u: [0, 4, 2] });
  const runs = loop(gains(9), { stable: false, u: [0, 900, -1e6] });
  const shown = outputsShown([runs, calm], 0);
  assert.ok(Math.max(...shown) <= 8 && Math.min(...shown) >= -4, String(shown));
  assert.deepEqual(outputsShown([calm], 0), [0, 4, 2]);
  assert.deepEqual(outputsShown([runs], 0), runs.u, "nothing calm to keep in sight");
});

test("PD stays among the terms once it was the loop's", () => {
  const pd = after(answers(answer({ now: loop(gains(1, 0, 0.2)) })));
  assert.equal(pd.kind, "PD");
  const pi = tune(pd, { type: "kind", kind: "PI" });
  assert.deepEqual([pi.kind, pi.pd], ["PI", true]);
  assert.equal(after(answers(answer({ now: loop(gains(1, 1)) }))).pd, false);
});

// ── what Apply writes ──

const flow = (params: Graph["nodes"][number]["params"], groups: Graph["groups"] = []): Graph => ({
  nodes: [
    { id: "c", type: "pid", params, pos: [0, 0] },
    { id: "other", type: "pid", params: { kp: { var: "g" } }, pos: [0, 200] },
  ],
  edges: [],
  groups,
});
const VARS: Variables = [
  { name: "g", type: "number", value: 0.4 },
  { name: "twice", type: "number", expr: "g * 2" },
];
const NOW = gains(0.4, 0.8),
  NEW = gains(0.110123, 0.202456);
const apply = (params: Graph["nodes"][number]["params"], groups?: Graph["groups"]) => {
  const { nodes } = fromGraph(flow(params, groups), [PID]);
  const list = writes(nodes, VARS, "c", NOW, NEW);
  const next = written(nodes, VARS, "c", list);
  const graph = toFlow(next.nodes, []);
  const own = (id: string) => {
    const { kp, ki } = graph.nodes.find((n) => n.id === id)!.params!;
    return { kp, ki };
  };
  return {
    list,
    kept: list.map((w) => w.kept),
    params: own("c"),
    other: own("other"),
    values: graph.groups?.map((g) => g.values),
    variables: next.variables,
  };
};

test("a number in the PID becomes the new one, of three digits; a gain that stays isn't written", () => {
  const a = apply({ kp: 0.4, ki: 0.8, kd: 0 });
  assert.deepEqual(a.params, { kp: 0.11, ki: 0.202 });
  assert.deepEqual(a.kept, [{ at: "param" }, { at: "param" }]);
  assert.equal(a.variables, VARS);
});

test("a gain that is a variable changes the variable, and the PID keeps its name", () => {
  const a = apply({ kp: { var: "g" }, ki: 0.8 });
  assert.deepEqual(a.kept, [{ at: "variable", name: "g" }, { at: "param" }]);
  assert.deepEqual(a.params, { kp: { var: "g" }, ki: 0.202 });
  assert.deepEqual(a.variables, [{ name: "g", type: "number", value: 0.11 }, VARS[1]]);
  // one that is a formula itself becomes a number, and the window says that its formula goes
  const b = apply({ kp: { expr: " twice " }, ki: 0.8 });
  assert.deepEqual(b.kept[0], { at: "variable", name: "twice", formula: "g * 2" });
  assert.deepEqual(b.variables[1], { name: "twice", type: "number", value: 0.11 });
});

test("a formula, and a name that isn't the flow's, are replaced by the number", () => {
  const a = apply({ kp: { expr: "g / 2" }, ki: { var: "elsewhere" } });
  assert.deepEqual(a.kept, [
    { at: "param", formula: "g / 2" },
    { at: "param", formula: "elsewhere" },
  ]);
  assert.deepEqual(a.params, { kp: 0.11, ki: 0.202 });
  assert.equal(a.variables, VARS);
});

test("two gains on one variable can't both have it: they become numbers", () => {
  const a = apply({ kp: { var: "g" }, ki: { var: "g" } });
  assert.deepEqual(a.params, { kp: 0.11, ki: 0.202 });
  assert.equal(a.variables, VARS);
  assert.deepEqual(a.other.kp, { var: "g" });
});

const box = (more: object) => ({ kind: "subsystem" as const, pos: [0, 0] as [number, number], ...more });
test("in a subsystem, its parameter gets it for this one of it, or the variable that parameter has", () => {
  const mask = [
    { name: "kp", type: "number" as const, value: 2 },
    { name: "ki", type: "number" as const, value: 1 },
  ];
  const at = (values: object) => [box({ id: "ctl", label: "Controller", nodes: ["c"], mask, values })];
  const a = apply({ kp: { var: "kp" }, ki: { var: "ki" } }, at({ kp: 0.4 }) as Graph["groups"]);
  assert.deepEqual(a.kept[0], { at: "mask", group: "ctl", label: "Controller", name: "kp" });
  assert.deepEqual(a.values, [{ kp: 0.11, ki: 0.202 }]);
  assert.deepEqual(a.params, { kp: { var: "kp" }, ki: { var: "ki" } });
  const b = apply({ kp: { var: "kp" }, ki: 0.8 }, at({ kp: { var: "g" } }) as Graph["groups"]);
  assert.deepEqual(b.kept[0], { at: "variable", name: "g" });
  assert.deepEqual([b.values, b.variables[0].value], [[{ kp: { var: "g" } }], 0.11]);
  // a parameter that is a formula loses it, which is said too
  const f = apply({ kp: { var: "kp" }, ki: 0.8 }, at({ kp: { expr: "g / 2" } }) as Graph["groups"]);
  assert.deepEqual(f.kept[0], { at: "mask", group: "ctl", label: "Controller", name: "kp", formula: "g / 2" });
  // the parameter of this name nearest to the PID is the one meant
  const outer = box({ id: "out", label: "Plant", nodes: [], mask: [{ name: "kp", type: "number", value: 9 }] });
  const inner = { ...at({ kp: { expr: "kp" } })[0], parent: "out" };
  const c = apply({ kp: { var: "kp" }, ki: 0.8 }, [outer, inner] as Graph["groups"]);
  assert.deepEqual(c.kept[0], { at: "mask", group: "out", label: "Plant", name: "kp" });
});

test("nothing to write leaves the canvas and the variables as they are", () => {
  const { nodes } = fromGraph(flow({ kp: 0.4, ki: 0.8 }), [PID]);
  const list = writes(nodes, VARS, "c", NOW, NOW);
  assert.deepEqual(list, []);
  const next = written(nodes, VARS, "c", list);
  assert.ok(next.nodes === nodes && next.variables === VARS);
  assert.deepEqual(keptAt(nodes, VARS, "gone", "kp"), { at: "param" });
});
