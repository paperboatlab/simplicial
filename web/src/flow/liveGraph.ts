import { canvas, type Canvas } from "@paperboatlab/collab/canvas";
import type { Adapter } from "@paperboatlab/collab/session";
import { collapseLinks, insideOf, outerLinks } from "./pssLinks.ts";
import { renameBindings, renameDefinitions, renameFormula, unbound } from "./variableBindings.ts";
import type { Graph, GraphEdge, GraphGroup, GraphNode, Overrides, StationFlow } from "../protocol.ts";

// One step includes the canvas and the definitions its bindings use. Identity is
// independent of array order and React Flow's transient edge IDs. Two
// different ports on the same pair of blocks are different wires.
export type LiveDocument = Pick<StationFlow, "flow" | "variables" | "board"> & {
  variableOverrides?: Overrides["variables"];
};
/** `undo`: it takes one of our own steps back. A variable that took a name the flow already used leaves it again, so
 *  what used that name is without a variable, as it was. No other edit may do that. */
export type Edit = { before: LiveDocument; after: LiveDocument; undo?: true };
export const wireId = (e: GraphEdge) => JSON.stringify([e.from, e.to]);
export const canonical = (x: unknown): string =>
  JSON.stringify(x, (_, v) =>
    v && typeof v === "object" && !Array.isArray(v)
      ? Object.fromEntries(
          Object.keys(v)
            .sort()
            .map((k) => [k, v[k]]),
        )
      : v,
  );

export const same = (a: unknown, b: unknown) => a === b || canonical(a) === canonical(b);

function conflict(): never {
  throw new Error("Another edit changed the same block, wire or variable.");
}

/** Use the shared canvas to validate the topology. A linked subsystem
 * stores its children in the .pss, so model its boundary as one vertex.
 * The canvas takes IDs of 128 characters, less than a wire between blocks
 * with long names has, so the model has its own: `short` gives them. */
export function topology(g: Graph): { model: Canvas; short: (id: string) => string } {
  const ids = new Map<string, string>();
  const short = (id: string) => {
    if (id && !ids.has(id)) ids.set(id, String(ids.size));
    return ids.get(id) ?? id; // an empty one stays, and the canvas refuses it
  };
  const links = new Set(g.groups?.filter((x) => x.source).map((x) => x.id));
  const owner = (id: string) => {
    const prefix = id.split("/")[0];
    return links.has(prefix) ? prefix : id;
  };
  const model = canvas.read(
    JSON.stringify({
      nodes: [...g.nodes, ...(g.groups ?? [])].map((n) => ({
        id: short(n.id),
        name: n.id,
        x: n.pos?.[0] ?? 0,
        y: n.pos?.[1] ?? 0,
      })),
      edges: g.edges.map((e) => ({
        id: short(wireId(e)),
        from: short(owner(e.from[0])),
        to: short(owner(e.to[0])),
      })),
    }),
  );
  return { model, short };
}

// Apply only fields touched by the gesture. Keep absent defaults absent
// and retain any properties the editor doesn't display.
function fields<T extends object>(before: T, after: T, onto: T, strict: boolean): T {
  const out = { ...onto };
  for (const key of new Set([...Object.keys(before), ...Object.keys(after)]) as Set<keyof T>) {
    if (same(before[key], after[key])) continue;
    if (strict && !same(onto[key], before[key])) conflict();
    if (Object.hasOwn(after, key))
      Object.defineProperty(out, key, { value: after[key], writable: true, enumerable: true, configurable: true });
    else delete out[key];
  }
  return out;
}

/** A subsystem, story or frame: its blocks are a set, and each of its values is a field of its own, as a block's params. */
function groupFields(prev: GraphGroup, change: GraphGroup, current: GraphGroup, strict: boolean): GraphGroup {
  const { nodes: held, values: p, ...from } = prev;
  const { nodes: holds, values: q, ...to } = change;
  // two windows that saw a linked file change or move write the same source: no clash
  if (same(current.source, change.source)) from.source = to.source;
  const group = fields<Partial<GraphGroup>>(from, to, current, strict) as GraphGroup;
  const kept = current.nodes.filter((id) => holds.includes(id) || !held.includes(id));
  group.nodes = [...kept, ...holds.filter((id) => !held.includes(id) && !kept.includes(id))];
  if (!same(p, q)) {
    const values = fields(p ?? {}, q ?? {}, current.values ?? {}, strict);
    if (Object.keys(values).length) group.values = values;
    else delete group.values;
  }
  return group;
}

/** Each block is in one group at most, and each group in one that is there, never in itself. */
function checkGroups(g: Graph) {
  const groups = new Map(g.groups?.map((x) => [x.id, x]));
  const owned = new Set<string>();
  for (const x of groups.values()) {
    for (const id of x.nodes) {
      if (owned.has(id)) conflict();
      owned.add(id);
    }
    for (let up = x.parent, depth = 0; up; up = groups.get(up)!.parent, depth++)
      if (!groups.has(up) || depth >= 64) conflict();
  }
}

function nodeFields(prev: GraphNode, change: GraphNode, current: GraphNode, strict: boolean): GraphNode {
  // An old block that the editor holds as the one that took its place (replaced.ts): the edit writes it as it is read.
  if (!strict && prev.type === change.type && current.type !== prev.type)
    current = { ...current, type: prev.type, params: prev.params };
  const { params: p, ...from } = prev;
  const { params: q, ...to } = change;
  const node = fields<GraphNode>(from, to, current, strict);
  if (!same(p, q)) {
    const params = fields(p ?? {}, q ?? {}, current.params ?? {}, strict);
    if (Object.keys(params).length || q) node.params = params;
    else delete node.params;
  }
  return node;
}

function patch<T extends object>(
  before: T[],
  after: T[],
  onto: T[],
  id: (v: T) => string,
  strict: boolean,
  merge = fields<T>,
  carried = false,
) {
  const index = (list: T[]) => new Map(list.map((v) => [id(v), v]));
  const next = index(onto),
    a = index(before),
    b = index(after);
  if (next.size !== onto.length || a.size !== before.length || b.size !== after.length) conflict();
  for (const [key, prev] of a) {
    const change = b.get(key);
    if (same(prev, change)) continue;
    const current = next.get(key);
    if (!current) {
      // carried: it is gone already, or ours is what stays of it
      if (!carried) conflict();
      if (change) next.set(key, change);
      continue;
    }
    if (!change) {
      if (strict && !same(current, prev)) conflict();
      next.delete(key);
    } else next.set(key, merge(prev, change, current, strict));
  }
  for (const [key, added] of b) {
    if (a.has(key)) continue;
    if (next.has(key)) {
      // carried: it is there already, with what was done to it since
      if (carried) continue;
      conflict();
    }
    next.set(key, added);
  }
  return [...next.values()];
}

/** `onto` with the blocks a step of ours needs that are gone from it (another took them out meanwhile): the ones it
 *  changed or wired, each with the wires and the group it had. */
function putBack(before: Graph, after: Graph, onto: Graph): Graph {
  const had = new Map(before.nodes.map((n) => [n.id, n]));
  const wires = new Map(before.edges.map((e) => [wireId(e), e]));
  const need = new Set([
    ...after.nodes.filter((n) => had.has(n.id) && !same(had.get(n.id), n)).map((n) => n.id),
    ...after.edges.filter((e) => !same(wires.get(wireId(e)), e)).flatMap((e) => [e.from[0], e.to[0]]),
  ]);
  for (const n of onto.nodes) need.delete(n.id);
  const nodes = [...onto.nodes, ...before.nodes.filter((n) => need.has(n.id))];
  if (nodes.length === onto.nodes.length) return onto;
  const there = new Set([...nodes, ...(onto.groups ?? [])].map((n) => n.id));
  const kept = new Set(onto.edges.map(wireId));
  const edges = before.edges.filter(
    (e) =>
      !kept.has(wireId(e)) &&
      (need.has(e.from[0]) || need.has(e.to[0])) &&
      there.has(e.from[0].split("/")[0]!) &&
      there.has(e.to[0].split("/")[0]!),
  );
  const result: Graph = { ...onto, nodes, edges: [...onto.edges, ...edges] };
  if (onto.groups)
    result.groups = onto.groups.map((g) => {
      const held = before.groups?.find((x) => x.id === g.id)?.nodes ?? [];
      const back = held.filter((id) => need.has(id) && !g.nodes.includes(id));
      return back.length ? { ...g, nodes: [...g.nodes, ...back] } : g;
    });
  return result;
}

/** Strict when rebasing an unconfirmed step or undo. For the editor ↔ file
 * conversion the two representations can have different implicit defaults.
 * `carried`: a step that may be in `onto` already, or not fit it any more, goes on it without a clash. */
export function applyGraphEdit(
  { before, after }: { before: Graph; after: Graph },
  file: Graph,
  strict = true,
  carried = false,
): Graph {
  const onto = carried ? putBack(before, after, file) : file;
  const nodes = patch(before.nodes, after.nodes, onto.nodes, (n) => n.id, strict, nodeFields, carried);
  const there = new Set(nodes.map((n) => n.id));
  const groups = patch(
    before.groups ?? [],
    after.groups ?? [],
    onto.groups ?? [],
    (x: GraphGroup) => x.id,
    strict,
    groupFields,
    carried,
  ).map((x) => (x.nodes.every((id) => there.has(id)) ? x : { ...x, nodes: x.nodes.filter((id) => there.has(id)) }));
  let edges = patch(before.edges, after.edges, onto.edges, wireId, strict, fields, carried);
  const kept = new Set([...nodes, ...groups].map((n) => n.id));
  let { model, short } = topology(onto);
  for (const n of [...onto.nodes, ...(onto.groups ?? [])]) {
    if (kept.has(n.id)) continue;
    model = canvas.apply(model, { op: { kind: "remove", id: short(n.id) } }, "peer");
  }
  const gone = new Set(onto.edges.filter((e) => !model.edges.has(short(wireId(e)))).map(wireId));
  // A local delete removes incident wires in the same step. An inverse
  // or stale delete must never silently remove a new wire from a peer.
  if (strict && edges.some((e) => gone.has(wireId(e)))) conflict();
  edges = edges.filter((e) => !gone.has(wireId(e)));
  const result: Graph = { ...onto, nodes, edges };
  if (groups.length || onto.groups) result.groups = groups;
  topology(result);
  if (!same(result.groups, onto.groups)) checkGroups(result);
  return result;
}

// A snapshot can span several accepted steps. Overlay what they changed by
// ID onto the canvas as it was opened, keeping its defaults, and give each
// linked group its inside again, where the group is now. `known`: the insides.
export function expandGraph(before: Graph, after: Graph, initial: Graph, known = insidesOf(initial, before)): Graph {
  if (before.flow !== after.flow) throw new Error("The flow's type changed. Open the file again.");
  return withInsides(applyGraphEdit({ before, after }, collapseLinks(initial), false), known);
}

/** What linked groups hold, from their files. `links`: the sources each one's inside goes by, by the group's id. */
export type Insides = Graph & { links: Map<string, GraphGroup["source"][]> };

/** The insides of the flow as it was `opened`. A link there names its file as it is now, and in the `saved` flow as it was
 *  then (another version, say): the inside goes by both. */
export function insidesOf(opened: Graph, saved: Graph): Insides {
  const was = new Map(saved.groups?.map((x) => [x.id, x.source]));
  return { ...opened, links: new Map(outerLinks(opened).map((x) => [x.id, [x.source, was.get(x.id)]])) };
}

/** A linked group whose inside `known` doesn't have, or has of another file. */
export const unknownLinks = (g: Graph, known: Insides): GraphGroup[] =>
  outerLinks(g).filter((x) => !known.links.get(x.id)?.some((source) => same(source, x.source)));

/** What a linked group on the canvas has from its file, not from the flow. */
const OF_FILE = ["mask", "expose", "release", "params", "lost"] as const;

function withInsides(g: Graph, known: Insides): Graph {
  const links = outerLinks(g);
  if (!links.length) return g;
  if (unknownLinks(g, known).length) throw new Error("A subsystem's file couldn't be read. Open the flow again.");
  const nodes = [...g.nodes],
    edges = [...g.edges],
    inner: GraphGroup[] = [];
  const linked = new Map<string, GraphGroup>();
  for (const x of links) {
    const was = known.groups!.find((k) => k.id === x.id)!;
    const dx = (x.pos?.[0] ?? 0) - (was.pos?.[0] ?? 0),
      dy = (x.pos?.[1] ?? 0) - (was.pos?.[1] ?? 0);
    const by = ([left, top]: [number, number]): [number, number] => [left + dx, top + dy];
    const at = <T extends { pos?: [number, number] }>(item: T): T => (item.pos ? { ...item, pos: by(item.pos) } : item);
    const { blocks, groups } = insideOf(known, x.id);
    nodes.push(...known.nodes.filter((n) => blocks.has(n.id)).map(at));
    inner.push(...known.groups!.filter((k) => groups.has(k.id)).map(at));
    for (const e of known.edges)
      if (blocks.has(e.from[0]) && blocks.has(e.to[0])) edges.push(e.points ? { ...e, points: e.points.map(by) } : e);
    const file = was as Record<string, unknown>;
    linked.set(x.id, {
      ...x,
      nodes: was.nodes,
      ...Object.fromEntries(OF_FILE.flatMap((k) => (file[k] === undefined ? [] : [[k, file[k]]]))),
    });
  }
  return { ...g, nodes, edges, groups: [...g.groups!.map((x) => linked.get(x.id) ?? x), ...inner] };
}

/** `known` with the insides `g` has of its linked groups, in the place of those it had of them. */
export function learnInsides(known: Insides, g: Graph) {
  for (const x of outerLinks(g)) {
    known.links.set(x.id, [x.source]);
    const was = insideOf(known, x.id),
      now = insideOf(g, x.id);
    known.nodes = [...known.nodes.filter((n) => !was.blocks.has(n.id)), ...g.nodes.filter((n) => now.blocks.has(n.id))];
    known.edges = [
      ...known.edges.filter((e) => !(was.blocks.has(e.from[0]) && was.blocks.has(e.to[0]))),
      ...g.edges.filter((e) => now.blocks.has(e.from[0]) && now.blocks.has(e.to[0])),
    ];
    known.groups = [
      ...(known.groups ?? []).filter((k) => k.id !== x.id && !was.groups.has(k.id)),
      x,
      ...g.groups!.filter((k) => now.groups.has(k.id)),
    ];
  }
}

function removed(before: LiveDocument, after: LiveDocument) {
  const kept = new Set(after.variables?.map((v) => v.name));
  return (before.variables ?? []).map((v) => v.name).filter((name) => !kept.has(name));
}

function renamed(doc: LiveDocument, from: string, to?: string, linked?: Graph): LiveDocument {
  const variableOverrides =
    doc.variableOverrides &&
    Object.fromEntries(
      Object.entries(doc.variableOverrides).map(([k, v]) => [
        k,
        v && typeof v === "object" && typeof v.expr === "string" ? { ...v, expr: renameFormula(v.expr, from, to) } : v,
      ]),
    );
  return {
    ...doc,
    flow: renameBindings(doc.flow, from, to, linked),
    variables: doc.variables && renameDefinitions(doc.variables, from, to),
    ...(variableOverrides && { variableOverrides }),
  };
}

function isRename(before: LiveDocument, after: LiveDocument, from: string, to: string, linked?: Graph) {
  try {
    return same(renamed(before, from, to, linked), after);
  } catch {
    return false;
  }
}

// A rename is one gesture. Derive its complete result independently of what
// was submitted, including local bindings that must stay exactly as they were.
// The undo of one that met its new name in use is that rename, read backwards.
function checkBindings({ before, after, undo }: Edit, linked?: Graph) {
  const gone = removed(before, after);
  const added = removed(after, before);
  if (gone.length && added.length) {
    const [from] = gone,
      [to] = added;
    const one = gone.length === 1 && added.length === 1;
    if (one && undo && isRename(after, before, to, from, linked)) return { from, to };
    if (!one || !same(renamed(before, from, to, linked), after))
      throw new Error("The rename conflicts with another change. Check the variable and its bindings.");
    return { from, to };
  }
  if (!undo) for (const name of gone) renamed(after, name, undefined, linked);
}

const unboundIn = ({ flow, variables, variableOverrides }: LiveDocument, linked?: Graph) =>
  unbound({ flow, variables, overrides: { variables: variableOverrides } }, [], linked);

// Each ordinary history entry pairs the editable graph with its file records.
// Neither the expanded defaults nor React Flow's parent-first order are edits.
export type GraphSource = { view: Graph; file: Graph };

export function ordinaryGraph({ view: before, file: graph }: GraphSource, after: Graph): Graph {
  if (before === after) return graph;
  const flow = fields(before, after, graph, false);
  const byId = (item: GraphGroup | GraphNode) => item.id;
  if (!same(before.nodes, after.nodes))
    flow.nodes = patch(before.nodes, after.nodes, graph.nodes, byId, false, nodeFields);
  if (!same(before.edges, after.edges)) flow.edges = patch(before.edges, after.edges, graph.edges, wireId, false);
  if (!same(before.groups, after.groups)) {
    const groups = patch(before.groups ?? [], after.groups ?? [], graph.groups ?? [], byId, false);
    if (groups.length) flow.groups = groups;
    else delete flow.groups;
  }
  return flow;
}

// The on-disk baseline for settings and compare-and-write can be newer
// than the canvas restored by Undo. Use its own graph source when available.
export function ordinaryDocument(
  original: StationFlow,
  baseline: StationFlow,
  next: StationFlow,
  source?: GraphSource,
): StationFlow {
  const { flow: before, ...from } = baseline;
  const { flow: after, ...to } = next;
  const file = fields(from, to, original, false);
  const flow = ordinaryGraph(source ?? { view: before, file: original.flow }, after);
  if (!same(from.overrides, to.overrides) && original.overrides) {
    const overrides = fields(from.overrides ?? {}, to.overrides ?? {}, original.overrides, false);
    if (Object.keys(overrides).length) file.overrides = overrides;
    else delete file.overrides;
  }
  // Defaults may be absent from the file, but explicit bindings and values
  // must agree with the view being saved, even on an otherwise untouched node.
  const nodes = new Map(after.nodes.map((n) => [n.id, n]));
  const groups = new Map(after.groups?.map((g) => [g.id, g]));
  if (
    !same(file.variables ?? [], next.variables ?? []) ||
    flow.nodes.some((n) => {
      const view = nodes.get(n.id);
      return (
        !view || view.type !== n.type || Object.entries(n.params ?? {}).some(([k, v]) => !same(view.params?.[k], v))
      );
    }) ||
    flow.groups?.some((g) => groups.has(g.id) && !same(groups.get(g.id)?.values ?? {}, g.values ?? {}))
  )
    throw new Error("The file and the edited flow disagree. Check the variables and their bindings.");
  return { ...file, station: next.station, flow };
}

// Drafts record the base and final document only. Split a combined
// rename and move only if positions account for the entire remaining delta.
// Both steps must still pass the ordinary live adapter and writer checks.
export function recoveryEdits(before: LiveDocument, after: LiveDocument, linked?: Graph): Edit[] {
  const gone = removed(before, after);
  const added = removed(after, before);
  if (gone.length === 1 && added.length === 1) {
    const middle = renamed(before, gone[0], added[0], linked);
    if (!same(middle, after)) {
      const nodes = middle.flow.nodes.map((node, i) => {
        const pos = after.flow.nodes[i]?.pos;
        return pos ? { ...node, pos } : node;
      });
      if (!same({ ...middle, flow: { ...middle.flow, nodes } }, after)) conflict();
      return [
        { before, after: middle },
        { before: middle, after },
      ];
    }
  }
  return [{ before, after }];
}

export function applyEdit(
  edit: Edit,
  onto: LiveDocument,
  strict = true,
  linked?: Graph,
  carried = false,
): LiveDocument {
  const { before, after } = edit;
  const rename = checkBindings(edit, linked);
  if (rename && !strict) {
    const done = carried && !onto.variables?.some((v) => v.name === rename.from);
    return done ? onto : renamed(onto, rename.from, rename.to, linked);
  }
  const { flow: from, board: oldBoard, variableOverrides: prev, ...oldDefinitions } = before;
  const { flow: to, board: newBoard, variableOverrides: next, ...definitions } = after;
  const result: LiveDocument = {
    // Flow variables have names but no stable IDs across a rename. Keep
    // their ordered list together, including dependent formulas.
    ...fields(oldDefinitions, definitions, onto, strict),
    flow: applyGraphEdit({ before: from, after: to }, onto.flow, strict, carried),
  };
  // carried: a variable another added or changed meanwhile stays beside ours
  if (carried && onto.variables && !same(oldDefinitions.variables, definitions.variables))
    result.variables = patch(
      before.variables ?? [],
      after.variables ?? [],
      onto.variables,
      (v) => v.name,
      false,
      fields,
      true,
    );
  // Cards have stable monitor ids. Preserve independent moves, sizes and
  // settings when rebasing an arrangement or undoing our own gesture.
  if (!same(oldBoard, newBoard) && !(carried && same(newBoard, onto.board))) {
    if (same(oldBoard, onto.board) || (carried && !(oldBoard && newBoard && onto.board))) {
      if (newBoard) result.board = newBoard;
      else delete result.board;
    } else {
      if (!oldBoard || !newBoard || !onto.board) conflict();
      const { instruments: fromCards, ...oldLayout } = oldBoard;
      const { instruments: toCards, ...nextLayout } = newBoard;
      const board = fields(oldLayout, nextLayout, onto.board, strict);
      result.board = {
        ...board,
        instruments: patch(
          fromCards ?? [],
          toCards ?? [],
          onto.board.instruments ?? [],
          (c) => c.block,
          strict,
          fields,
          carried,
        ),
      };
    }
  }
  if (!same(prev, next)) {
    // Keep overrides the current station doesn't expose to the editor.
    const overrides = fields(prev ?? {}, next ?? {}, onto.variableOverrides ?? {}, strict);
    if (Object.keys(overrides).length || next) result.variableOverrides = overrides;
    else delete result.variableOverrides;
  }
  if (strict) {
    // On rebase and undo, the projected edit must still be a complete
    // rename. A peer may have introduced a use that we don't own.
    checkBindings({ ...edit, before: onto, after: result }, linked);
    // A pending binding can also reintroduce a name a peer removed. Only what
    // was without its variable on either side may be so in the result.
    const gone = new Set(removed(before, result));
    if (gone.size) {
      const was = new Set([...unboundIn(after, linked), ...unboundIn(onto, linked)].map(canonical));
      const lost = unboundIn(result, linked).find((u) => gone.has(u.name) && !was.has(canonical(u)));
      if (lost) throw new Error(`${lost.where} still uses "${lost.name}". Change its bindings first.`);
    }
  }
  return result;
}

/** `theirs`, a file as it is now, with the steps of ours the live flow hadn't confirmed. Its writer may have had some
 *  of them (their answers were lost): what is there is not there twice, what is gone is not missed, and a block of ours
 *  that another took out meanwhile comes back as we have it. */
export const carry = (steps: readonly Edit[], theirs: LiveDocument, linked?: Graph): LiveDocument =>
  steps.reduce((onto, step) => applyEdit(step, onto, false, linked, true), theirs);

export function flowAdapter(
  check: (g: Graph) => void,
  reject: (error: unknown) => void,
  linked?: Graph,
): Adapter<LiveDocument, Edit> {
  const guarded = <T>(fn: () => T): T => {
    try {
      return fn();
    } catch (error) {
      reject(error);
      throw error;
    }
  };
  return {
    read: (text) => JSON.parse(text) as LiveDocument,
    write: canonical,
    encode: (edit) => edit,
    decode: (edit) => edit as Edit,
    apply: (g, edit) =>
      guarded(() => {
        if (!same(g, edit.before)) conflict();
        checkBindings(edit, linked);
        check(edit.after.flow);
        return edit.after;
      }),
    rebase: (local, peer) =>
      guarded(() => {
        // the very change another made: ours is in already, and nothing is left to choose
        const merged = same(local.after, peer.after) ? peer.after : applyEdit(local, peer.after, true, linked);
        const theirs = { ...peer, before: local.after, after: merged };
        checkBindings(theirs, linked);
        check(merged.flow);
        return [{ ...local, before: peer.after, after: merged }, theirs];
      }),
  };
}

/** A local inverse is conditional on the fields it edits. Once a peer takes
 * one of them the inverse is gone, even if a later edit restores its value. */
export class FlowHistory {
  past: Edit[] = [];
  future: Edit[] = [];
  private current?: LiveDocument;
  private readonly check: (g: Graph) => void;
  private readonly linked?: Graph;

  constructor(check: (g: Graph) => void, linked?: Graph) {
    this.linked = linked;
    this.check = check;
  }

  private inverse(edit: Edit, onto: LiveDocument) {
    const after = applyEdit(edit, onto, true, this.linked);
    this.check(after.flow);
    return after;
  }

  add(edit: Edit) {
    this.current = edit.after;
    this.past = [...this.past.slice(-99), { before: edit.after, after: edit.before, undo: true }];
    this.future = [];
  }
  peer(graph: LiveDocument) {
    const previous = this.current;
    this.current = graph;
    if (!previous) return;
    // Walk both sides of this peer step in parallel. An inverse must fit
    // both, even when a newer inverse was dropped. Otherwise a move back
    // to an older position could revive that move or even a block removal.
    const safe = (stack: Edit[]) => {
      let prior = previous;
      let at = graph;
      const kept: Edit[] = [];
      for (const item of stack.toReversed()) {
        try {
          const before = this.inverse(item, prior);
          at = this.inverse(item, at);
          prior = before;
          kept.unshift(item);
        } catch {
          // A conflicting inverse can't be used again.
        }
      }
      return kept;
    };
    this.past = safe(this.past);
    this.future = safe(this.future);
  }
  step(current: LiveDocument, redo: boolean): Edit | null {
    const stack = redo ? this.future : this.past;
    for (let item = stack.pop(); item; item = stack.pop()) {
      let after: LiveDocument;
      try {
        after = this.inverse(item, current);
      } catch {
        // A port or binding can also become unavailable before reconciliation.
        continue;
      }
      this.current = after;
      const [back, step]: Edit[] = [
        { before: after, after: current },
        { before: current, after },
      ];
      (redo ? back : step).undo = true;
      (redo ? this.past : this.future).push(back);
      return step;
    }
    return null;
  }
}
