// The Tune window's rules (TuneWindow.tsx draws them): where its sliders stand and what they ask of the station, the
// answers as its table and its plots say them, and what Apply writes and where. Pure; web/test/tune.test.ts runs it.
import { formatNumber } from "@paperboatlab/ui";
import { captionValue, isRef, refersTo } from "@paperboatlab/ui/canvas";
import { say } from "../messages.ts";
import type { BlockDef, Graph, LoopPlant, ParamValue, ServerMsg, Station, TunedLoop, Variables } from "../protocol.ts";
import { runTakes } from "../runNotch.ts";
import { bindable } from "../variableEdits.ts";
import { NOTE } from "./drawn.ts";
import { type FlowNode, isBlock } from "./flowModel.ts";
import { type GroupNode, isFrame } from "./groups.ts";

export type Kind = "PI" | "PID" | "PD";
export type Gain = "kp" | "ki" | "kd";
export type Gains = TunedLoop["gains"];
export type Answer = Extract<ServerMsg, { type: "tune.result" }>;
export type Swinging = Extract<ServerMsg, { type: "tune.measuring" }>;
export type Measured = Extract<ServerMsg, { type: "tune.measured" }>;

const GAINS: Gain[] = ["kp", "ki", "kd"];
const PARAMS = [...GAINS, "u_min", "u_max", "anti_windup"];
/** The PID, or a station's block made from it. */
export const isPid = (def: BlockDef) =>
  def.inputs.some((p) => p.id === "e") &&
  def.outputs.some((p) => p.id === "u") &&
  PARAMS.every((id) => def.params.some((p) => p.id === id));

// ── what it all belongs to ──

/** A block no plant rests on: a Note, and one that only shows what it gets (a plot: a monitor without outputs). */
export const onlyShows = (def: BlockDef) => def.type === NOTE || (def.kind === "monitor" && !def.outputs.length);

/** What a plant rests on, round the PID `id`: the flow without the blocks `unseen` (onlyShows) and their wires, without
 *  notes on blocks or a card's unfolding, without a variable's words and its slider's ends, and whatever gains the PID
 *  has. Of subsystems and stories: which blocks are in them and their settings, not how they look; a frame is only
 *  drawn round blocks. Places are left out as a run leaves them out (runTakes). */
export function plantRests(graph: Graph, variables: Variables, id: string, unseen: Set<string>): [Graph, Variables] {
  const nodes = graph.nodes
    .filter((n) => !unseen.has(n.id))
    .map(({ comment: _comment, unfolded: _unfolded, ...n }) =>
      n.id === id ? { ...n, params: { ...n.params, kp: 0, ki: 0, kd: 0 } } : n,
    );
  const byId = new Map(graph.groups?.map((g) => [g.id, g]));
  const home = (group: string | undefined): string | undefined => {
    const g = group ? byId.get(group) : undefined;
    return g?.kind === "visual" ? home(g.parent) : g?.id;
  };
  const groups = (graph.groups ?? [])
    .filter((g) => g.kind !== "visual")
    .map(({ id, kind, parent, values, params, release }) => ({
      id,
      kind,
      parent: home(parent),
      values,
      params,
      release,
      nodes: (graph.groups ?? [])
        .filter((g) => home(g.id) === id)
        .flatMap((g) => g.nodes)
        .filter((n) => !unseen.has(n))
        .sort(),
    }));
  return [
    { ...graph, nodes, edges: graph.edges.filter((e) => !unseen.has(e.to[0])), groups },
    variables.map(({ note: _note, group: _group, min: _min, max: _max, step: _step, ...v }) => v),
  ];
}

/** The flow as it stands round a PID, and what it runs on. */
export type Stands = {
  graph: Graph;
  variables: Variables;
  /** Julix's live ones, which a run takes under the flow's. */
  julix: Variables;
  /** The station's objects. */
  station: Station | null | undefined;
  /** How often the station has come back: each time it may run another build. */
  build: number;
  /** The blocks that only show (onlyShows). */
  unseen: Set<string>;
};

/** The blocks that only show, of those on the canvas. */
export const unseenIn = (nodes: FlowNode[]) =>
  new Set(nodes.filter((n) => isBlock(n) && onlyShows(n.data.def)).map((n) => n.id));

/** What a run was given as it started. */
export type Took = Omit<Stands, "build">;

/** The key that all the window holds belongs to: what plantRests keeps, every variable's value (one that can be moved
 *  during a run too, and one of Julix's that something names), the station's objects and its build. With `pid`, the key
 *  of its measured plant and of why there is none, whatever its gains; without, the key of an answer, which says what
 *  the gains do. */
export function keyOf(at: Stands, pid = ""): string {
  const [rests, own] = plantRests(at.graph, at.variables, pid, at.unseen);
  const objects = (at.station?.objects ?? []).map(({ pos: _pos, ...o }) => o);
  const params = [...rests.nodes.map((n) => n.params), ...objects.map((o) => o.props)];
  const names = (name: string) =>
    params.some((of) => Object.values(of ?? {}).some((v) => refersTo(v, name))) ||
    own.some((v) => v.expr !== undefined && refersTo({ expr: v.expr }, name));
  const all = bindable(
    own,
    at.julix.filter((v) => names(v.name)),
  );
  return JSON.stringify([
    at.build,
    objects,
    rests.groups,
    runTakes(
      rests,
      all.map((v) => ({ ...v, tunable: false })),
    ),
  ]);
}

/** The key (keyOf, with `pid`) of what a run that goes has: what it was given, but for the variables that can be moved
 *  during a run, whose values reach it. */
export function runKey(took: Took, now: Stands, pid: string): string {
  const moved = new Map(now.variables.filter((v) => v.tunable).map((v) => [v.name, v.value]));
  const variables = took.variables.map((v) =>
    v.tunable && moved.has(v.name) ? { ...v, value: moved.get(v.name) } : v,
  );
  return keyOf({ ...took, variables, build: now.build }, pid);
}

/** Why there is no plant when it is, or would be, of another flow than the one here. */
export function flowChanged(): string {
  const { title, detail } = say("simplicial.msg.tune-flow-changed", {});
  return `${title}: ${detail}`;
}

// ── the two sliders ──

/** What each slider goes from and to: how fast (rad/s) and how calm (degrees of phase margin). */
export type Ends = { speed: [number, number]; damping: [number, number] };
export type TuneState = {
  /** The last answer. */
  answer: Answer | null;
  /** The key it was asked for (keyOf). */
  answered: string;
  /** The tuned loop as it shows: the present one until a slider moves, when that one is stable. */
  tuned: TunedLoop | null;
  kind: Kind;
  /** It was the loop's before another kind was picked: PD stays among the terms. */
  pd: boolean;
  speed: number;
  damping: number;
  ends: Ends | null;
  /** A slider or the kind was moved since the PID last got other gains. */
  moved: boolean;
  /** The plant as the PID measured it, and how much of the swing it explains, %. */
  plant: (LoopPlant & { fit?: number }) | null;
  /** The swing going on, or the last one's: its points, and the station's last word on it. */
  swing: { t: number[]; y: number[]; u: number[]; last: Swinging | Measured | null } | null;
  measuring: boolean;
  /** How hard it pushes, 0 to 1; the middle is what the station chooses. */
  push: number;
  /** Why the last measuring gave no plant. */
  why: string;
  /** The key of the flow that is said of. */
  whyFor: string;
};
export const START: TuneState = {
  answer: null,
  answered: "",
  tuned: null,
  kind: "PI",
  pd: false,
  speed: 1,
  damping: 60,
  ends: null,
  moved: false,
  plant: null,
  swing: null,
  measuring: false,
  push: 0.5,
  why: "",
  whyFor: "",
};
export type TuneAction =
  /** `moved`: it was asked for a place of the sliders, not for the gains as they are. `measured`: with a measured
   *  plant. `key`: of the flow it was asked about. */
  | { type: "answer"; answer: Answer; moved: boolean; measured?: boolean; key: string }
  | { type: "speed" | "damping"; value: number }
  | { type: "kind"; kind: Kind }
  | { type: "push"; value: number }
  | { type: "measure" }
  | { type: "swing"; swing: Swinging }
  /** `key`: of the flow as it stands when the measuring ends. */
  | { type: "measured"; measured: Measured; key: string }
  /** The flow round the PID changed, to `key`: the measured plant, and its swing, are of the one before. A plant whose
   *  answer isn't there yet was measured while the flow changed, and that is said. */
  | { type: "flow"; key: string };

const kindOf = (g: Gains): Kind => (!g.kd ? "PI" : g.ki ? "PID" : "PD");
const same = (a: Gains, b: Gains) => GAINS.every((g) => a[g] === b[g]);
/** Its speed and damping, when it has both and is stable: the sliders can stand there. */
const placeOf = (loop: TunedLoop | undefined) =>
  loop?.stable && loop.crossover && loop.phase_margin !== null ? [loop.crossover, loop.phase_margin] : null;

/** About how fast a plant is by itself, rad/s, for a slider with nothing better to stand at. */
export function ownSpeed(p: LoopPlant): number {
  const last = Math.abs(p.den.at(-1) ?? 0),
    order = p.den.length - 1;
  const own = p.speed ?? (last > 0 && order > 0 ? last ** (1 / order) : 1);
  return p.delay > 0 ? Math.min(own, 1 / p.delay) : own;
}

const STRETCH = 6; // the speeds' ends, that many times below and above what is there to compare
export const within = (v: number, [a, b]: [number, number]) => v >= a && v <= b;
function endsOf(speeds: number[], damping: number, was: Ends | null): Ends {
  const lo = Math.min(...speeds),
    hi = Math.max(...speeds);
  return {
    // the same ends while they still hold the knob, so that nothing jumps after Apply
    speed: was && within(lo, was.speed) && within(hi, was.speed) ? was.speed : [lo / STRETCH, hi * STRETCH],
    damping: [Math.min(35, Math.floor(damping)), Math.max(80, Math.ceil(damping))],
  };
}

function answered(s: TuneState, m: Answer, moved: boolean): TuneState {
  const next = { ...s, answer: m };
  // other gains in the PID (Apply, an undo, a variable) are a new start: the sliders go where they are
  const other = !!m.now && !!s.answer?.now && !same(m.now.gains, s.answer.now.gains);
  if (moved && !other) return { ...next, tuned: m.new ?? null };
  const now = placeOf(m.now);
  const at = now ?? placeOf(m.new);
  if (!at && !m.plant) return { ...next, tuned: null, moved: false };
  const [speed, damping] = at ?? [ownSpeed(m.plant!), 60];
  const speeds = [speed, ...(!moved && m.new?.crossover ? [m.new.crossover] : [])];
  return {
    ...next,
    tuned: (now ? m.now : m.new) ?? null,
    kind: now ? kindOf(m.now!.gains) : (m.kind ?? s.kind),
    speed,
    damping,
    ends: endsOf(speeds, damping, s.ends),
    moved: false,
  };
}

export function tune(s: TuneState, a: TuneAction): TuneState {
  switch (a.type) {
    case "answer":
      // asked with a measured plant that has gone meanwhile, or without the one that is here by now: not about it
      return !!a.measured === !!s.plant ? { ...answered(s, a.answer, a.moved), answered: a.key } : s;
    case "speed":
    case "damping":
      return { ...s, [a.type]: a.value, moved: true };
    case "kind":
      return a.kind === s.kind ? s : { ...s, kind: a.kind, pd: s.pd || s.kind === "PD", moved: true };
    case "push":
      return { ...s, push: a.value };
    case "measure":
      return { ...s, measuring: true, plant: null, why: "", swing: { t: [], y: [], u: [], last: null } };
    case "swing": {
      const { t, y, u } = s.swing ?? { t: [], y: [], u: [] };
      const m = a.swing;
      return { ...s, swing: { t: [...t, ...m.t], y: [...y, ...m.y], u: [...u, ...m.u], last: m } };
    }
    case "measured": {
      const m = a.measured;
      const swing = s.swing && { ...s.swing, last: m.around === undefined ? s.swing.last : m };
      if (!m.plant) return { ...s, measuring: false, swing, why: m.error ?? "", whyFor: a.key };
      // its answers start afresh: another plant, so other places for the sliders
      return {
        ...s,
        measuring: false,
        swing,
        plant: { ...m.plant, fit: m.fit },
        answer: null,
        ends: null,
        moved: false,
      };
    }
    case "flow": {
      if (s.measuring || !(s.plant || s.swing)) return s;
      // a swing that gave no plant goes alone: the answer is the station's word on the flow, not on the swing
      if (!s.plant) return { ...s, swing: null };
      const said = s.answer ? {} : { why: flowChanged(), whyFor: a.key };
      return { ...s, ...said, plant: null, swing: null, answer: null, tuned: null, ends: null, moved: false };
    }
  }
}

/** What the sliders ask for, beside the flow: nothing of their own until one moves. */
export function asked(s: TuneState): { kind?: Kind; crossover?: number; phase_margin?: number; plant?: LoopPlant } {
  const { fit: _fit, ...plant } = s.plant ?? { num: [], den: [], delay: 0 };
  return {
    ...(s.plant ? { plant } : {}),
    ...(s.moved ? { kind: s.kind, crossover: s.speed, phase_margin: s.damping } : {}),
  };
}
/** The plant can't be read from the wires, and the PID hasn't measured it. */
export const unread = (s: TuneState) => !!s.answer?.error && !s.answer.plant;

/** Where `v` is between its ends, 0 to 1, and back; the speed's slider goes by ratio. */
export const placeIn = (v: number, [a, b]: [number, number], ratio: boolean) =>
  Math.min(1, Math.max(0, ratio ? Math.log(v / a) / Math.log(b / a) : (v - a) / (b - a)));
export const valueAt = (p: number, [a, b]: [number, number], ratio: boolean) =>
  ratio ? a * (b / a) ** p : a + p * (b - a);
/** The push slider's place as `tune.measure` takes it: a quarter to four times what the station chooses. */
export const strengthAt = (p: number) => valueAt(p, [0.25, 4], true);

// ── what it says ──

const digits = (v: number, n: number) => Number(v.toPrecision(n));
/** Two digits, or a whole number: what a table is compared by. */
const short = (v: number) => formatNumber(Math.abs(v) >= 100 ? Math.round(v) : digits(v, 2));
const said = (v: number | null | undefined, unit: string) => (v === null || v === undefined ? "–" : short(v) + unit);

/** The table: what each loop does, and "–" for what it doesn't get to. */
export function rows(now: TunedLoop | undefined, tuned: TunedLoop | null) {
  const row = (label: string, of: (l: TunedLoop) => string) => ({
    label,
    now: now ? of(now) : "–",
    tuned: tuned ? of(tuned) : "–",
  });
  return [
    row("90 % after", (l) => said(l.rise_time, " s")),
    row("Overshoot", (l) => said(l.overshoot, " %")),
    row("Settled after", (l) => said(l.settling_time, " s")),
    row("Drop under load", (l) => said(l.drop, "")),
    row("Phase margin", (l) => said(l.phase_margin === null ? null : Math.round(l.phase_margin), "°")),
  ];
}

/** Coefficients as a plate writes them; `alone`: a sum of several terms is in brackets. */
function polynomial(c: number[], alone: boolean) {
  const text = captionValue("{c:poly}", { c: c.map((v) => digits(v, 4)).join(" ") });
  return alone || c.filter((v) => v !== 0).length < 2 ? text : `(${text})`;
}
/** "400 / (s² + 12s + 20)", its dead time after it. */
export function plantText(p: LoopPlant): string {
  const over = p.den.length > 1 ? ` / ${polynomial(p.den, false)}` : "";
  return polynomial(p.num, !over) + over + (p.delay > 0 ? ` after ${short(p.delay)} s` : "");
}

/** A gain as it shows and as Apply writes it: three digits. */
export const rounded = (g: Gains): Gains => ({ kp: digits(g.kp, 3), ki: digits(g.ki, 3), kd: digits(g.kd, 3) });
/** The gains that say something: those that aren't 0 both before and after. */
export function changes(now: Gains | undefined, tuned: Gains | undefined) {
  const to = tuned && rounded(tuned);
  return GAINS.filter((g) => now?.[g] || to?.[g]).map((gain) => ({
    gain,
    from: now && formatNumber(now[gain]),
    // the present gains show as they are, whatever digits they have
    to: to && !(now && same(now, tuned)) && digits(now?.[gain] ?? NaN, 3) !== to[gain] ? to[gain] : undefined,
  }));
}

// ── its plots ──

export type Axis = { lim: [number, number]; ticks: number[] };
/** The PID's outputs that the lower plot makes room for: the stable loops', and of one that runs away no more than half
 *  their span beyond them, so that it doesn't leave them flat. */
export function outputsShown(loops: TunedLoop[], held: number): number[] {
  const all = loops.flatMap((l) => l.u);
  const calm = loops.filter((l) => l.stable).flatMap((l) => l.u);
  if (!calm.length) return all;
  const lo = Math.min(held, ...calm),
    hi = Math.max(held, ...calm),
    room = 0.5 * (hi - lo || Math.abs(hi) || 1);
  return all.map((u) => Math.min(hi + room, Math.max(lo - room, u)));
}
/** Round numbers from `lo` to `hi`, about `count` of them. */
export function ticksIn(lo: number, hi: number, count: number): number[] {
  const raw = (hi - lo) / count,
    power = 10 ** Math.floor(Math.log10(raw)),
    unit = raw / power;
  const step = (unit <= 1 ? 1 : unit <= 2 ? 2 : unit <= 5 ? 5 : 10) * power;
  const out: number[] = [];
  for (let k = Math.ceil(lo / step - 1e-9); k * step <= hi + step * 1e-9; k++) out.push(digits(k * step, 12));
  return out;
}
/** An axis for `values`, `above` of their span left free over them. The one it had stays while they are in it and fill
 *  most of it: the plot stands still under a slider. */
export function axisFor(values: number[], count: number, was: Axis | null, above = 0.06): Axis {
  let lo = Infinity,
    hi = -Infinity;
  for (const v of values) if (Number.isFinite(v)) (lo = Math.min(lo, v)), (hi = Math.max(hi, v));
  if (!(hi >= lo)) return { lim: [0, 1], ticks: [0, 1] };
  const span = hi - lo || Math.abs(hi) || 1;
  const lim: [number, number] = [lo - 0.03 * span, hi + above * span];
  if (was && lim[0] >= was.lim[0] - 0.02 * span && lim[1] <= was.lim[1] + 0.02 * span)
    if (lim[1] - lim[0] > 0.6 * (was.lim[1] - was.lim[0])) return was;
  return { lim, ticks: ticksIn(...lim, count) };
}
/** The ticks' labels, as long in both plots (`width`), so that their times stand under each other. */
export const labelsOf = (ticks: number[]) => ticks.map((v) => formatNumber(v, 6));
export const padded = (labels: string[], width: number) => labels.map((l) => l.padStart(width, " "));
/** The seconds a swing's plot shows: room for what is to come, in steps, so it doesn't crawl. */
export function swingSpan(last: number, was: number): number {
  if (was > 0 && last <= was) return was;
  const need = Math.max(last, 1e-9) * 1.6,
    power = 10 ** Math.floor(Math.log10(need));
  return power * [1, 2, 3, 4, 6, 8, 10].find((k) => k * power >= need)!;
}

// ── what Apply writes ──

/** Where a gain is kept: in the PID; a variable of the flow; a parameter of a subsystem round it, for this one of it. */
export type Kept =
  | { at: "param"; formula?: string }
  | { at: "variable"; name: string; formula?: string }
  | { at: "mask"; group: string; label: string; name: string; formula?: string };

export function keptAt(nodes: FlowNode[], variables: Variables, id: string, gain: Gain): Kept {
  const byId = new Map(nodes.map((n) => [n.id, n]));
  const pid = byId.get(id);
  const nameOf = (v: ParamValue | undefined) =>
    isRef(v) ? ("var" in v ? v.var : /^[A-Za-z_]\w*$/.test(v.expr.trim()) ? v.expr.trim() : "") : "";
  let value = pid && isBlock(pid) ? pid.data.params[gain] : undefined;
  if (!isRef(value)) return { at: "param" };
  const written = (v: ParamValue & object) => ("var" in v ? v.var : v.expr);
  let found: Kept = { at: "param", formula: written(value) };
  // outwards through the groups, as a run looks a name up (resolveMasks); its value there may name one further out
  for (let p = pid?.parentId, guard = 0; p && guard < 64 && nameOf(value); p = byId.get(p)?.parentId, guard++) {
    const name = nameOf(value);
    const group = byId.get(p);
    if (!group || !isFrame(group)) continue;
    const own = group.data.mask?.find((m) => m.name === name);
    if (!own) continue;
    found = { at: "mask", group: p, label: group.data.label, name };
    value = group.data.values?.[name] ?? (own.expr !== undefined ? { expr: own.expr } : own.value);
    if (!isRef(value)) return found;
  }
  const name = nameOf(value);
  const variable = name ? variables.find((v) => v.name === name) : undefined;
  if (variable) return { at: "variable", name, ...(variable.expr === undefined ? {} : { formula: variable.expr }) };
  // a subsystem's parameter that is a formula itself, or names none of the flow's: Apply writes over that
  return found.at === "mask" ? { ...found, formula: written(value as ParamValue & object) } : found;
}

const placeName = (k: Kept) => (k.at === "param" ? "" : k.at === "variable" ? k.name : `${k.group} ${k.name}`);
/** Where each changed gain goes. Two that share a variable can't both have it: they become numbers in the PID. */
export function writes(nodes: FlowNode[], variables: Variables, id: string, now: Gains | undefined, tuned: Gains) {
  const to = rounded(tuned);
  const list = GAINS.filter((g) => !now || rounded(now)[g] !== to[g]).map((gain) => ({
    gain,
    value: to[gain],
    kept: keptAt(nodes, variables, id, gain),
  }));
  const taken = GAINS.map((g) => ({ g, k: placeName(keptAt(nodes, variables, id, g)) }));
  return list.map((w) => {
    const shared = taken.some((t) => t.g !== w.gain && t.k && t.k === placeName(w.kept));
    const pid = nodes.find((n) => n.id === id);
    const was = pid && isBlock(pid) ? pid.data.params[w.gain] : undefined;
    const formula = isRef(was) ? ("var" in was ? was.var : was.expr) : undefined;
    return shared ? { ...w, kept: { at: "param", formula } as Kept } : w;
  });
}
export type Writes = ReturnType<typeof writes>;

/** The canvas and the variables with those written; what doesn't change is the same object. */
export function written(nodes: FlowNode[], variables: Variables, id: string, list: Writes) {
  const inPid = list.filter((w) => w.kept.at === "param");
  const inGroup = (g: string) => list.filter((w) => w.kept.at === "mask" && w.kept.group === g);
  const values = (ws: Writes) => Object.fromEntries(ws.map((w) => [(w.kept as { name: string }).name, w.value]));
  const inList = values(list.filter((w) => w.kept.at === "variable"));
  const changed = inPid.length > 0 || list.some((w) => w.kept.at === "mask");
  return {
    nodes: !changed
      ? nodes
      : nodes.map((n): FlowNode => {
          if (n.id === id && isBlock(n) && inPid.length)
            return {
              ...n,
              data: {
                ...n.data,
                params: { ...n.data.params, ...Object.fromEntries(inPid.map((w) => [w.gain, w.value])) },
              },
            };
          const own = isFrame(n) ? inGroup(n.id) : [];
          return own.length
            ? {
                ...(n as GroupNode),
                data: { ...(n as GroupNode).data, values: { ...(n as GroupNode).data.values, ...values(own) } },
              }
            : n;
        }),
    variables: Object.keys(inList).length
      ? variables.map((v) => {
          if (!(v.name in inList)) return v;
          const { expr: _expr, ...plain } = v;
          return { ...plain, value: inList[v.name] };
        })
      : variables,
  };
}
