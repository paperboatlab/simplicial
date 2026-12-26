// What editing the Variables card does to the list, and to the blocks bound to it (Variables.tsx): pure, so it is tested.
import { freeName, refersTo, renameRef } from "@paperboatlab/ui/canvas";
import { isBlock, type FlowNode } from "./flow/flowModel.ts";
import { toGraph } from "./flow/flowGraph.ts";
import { renameBindings, renameDefinitions } from "./flow/variableBindings.ts";
import type { Misfit } from "./project.ts";
import type { ClientMsg, Overrides, ParamValue, Station, Variable, Variables } from "./protocol.ts";

export { renameRef };

/** Rewrite just the bindings. Keep canvas state, including selections and positions. `others`: see renameBindings. */
export function renamedIn(nodes: FlowNode[], from: string, to: string, others?: Variables): FlowNode[] {
  for (const n of nodes) {
    if (
      !isBlock(n) &&
      n.data.lost &&
      Object.values(n.data.values ?? {}).some((v) => refersTo(v, from) || refersTo(v, to))
    )
      throw new Error(`Locate the linked subsystem "${n.id}" before renaming.`);
  }
  const flow = renameBindings(toGraph(nodes, []), from, to, undefined, others);
  const blocks = new Map(flow.nodes.map((n) => [n.id, n.params]));
  const groups = new Map(flow.groups?.map((g) => [g.id, g.values]));
  return nodes.map((n) => {
    if (isBlock(n)) {
      const params = blocks.get(n.id) ?? n.data.params;
      return params === n.data.params ? n : { ...n, data: { ...n.data, params } };
    }
    const values = groups.get(n.id) ?? n.data.values;
    return values === n.data.values ? n : { ...n, data: { ...n.data, values } };
  });
}

/** An object, or an override of one, with what `change` makes of each property's value; itself when nothing differs. */
function withValues<T extends { props?: Record<string, ParamValue> }>(
  object: T,
  change: (value: ParamValue, key: string) => ParamValue,
): T {
  const entries = Object.entries(object.props ?? {});
  const next = entries.map(([key, value]) => [key, change(value, key)] as const);
  return next.every(([, value], i) => value === entries[i][1])
    ? object
    : { ...object, props: Object.fromEntries(next) };
}

/** The station with what `change` makes of each object property's value; the same station when nothing differs. */
function withProps(station: Station | null, change: (value: ParamValue, id: string, key: string) => ParamValue) {
  if (!station) return station;
  const objects = station.objects.map((o) => withValues(o, (value, key) => change(value, o.id, key)));
  return objects.every((o, i) => o === station.objects[i]) ? station : { ...station, objects };
}

/** What a rename of `from` to `to` makes of a property's value; with no `to`, a removal, refused when it uses `from`. */
const renamedValue =
  (from: string, to?: string, others: Variables = []) =>
  (value: ParamValue) => {
    if (to && others.some((v) => v.name === to) && refersTo(value, to))
      throw new Error(`The flow already uses "${to}". Choose another name.`);
    if (!refersTo(value, from)) return value;
    if (!to) throw new Error(`The flow still uses "${from}". Change its bindings first.`);
    return renameRef(value, from, to);
  };

/** renamedIn for the station's objects, whose properties have no scopes. With no `to`, a removal: refused while a
 *  property uses the variable, in the words a block's param has. */
export function renamedObjects(station: Station | null, from: string, to?: string, others?: Variables) {
  return withProps(station, renamedValue(from, to, others));
}

/** renamedObjects for the changes to objects that don't fit the station (project.ts Misfit). Save writes them back, so
 *  they follow a rename, and a variable they use stays. */
export function renamedKept(kept: Misfit[], from: string, to?: string, others?: Variables): Misfit[] {
  const change = renamedValue(from, to, others);
  return kept.map((m) => {
    const { objects, added } = m.part;
    if (!objects && !added) return m;
    const part = { ...m.part };
    if (objects)
      part.objects = Object.fromEntries(Object.entries(objects).map(([id, o]) => [id, withValues(o, change)]));
    if (added) part.added = added.map((o) => withValues(o, change));
    return { ...m, part };
  });
}

/** A live flow's windows don't share the station's objects, so no step rebinds them: there a variable that one uses
 *  keeps its name, and stays. Throws when a property uses `name`: of `saved`, what the flow's file says of the objects,
 *  or of `station`, this window's own. */
export function keptByObjects(name: string, change: "rename" | "remove", saved?: Overrides, station?: Station | null) {
  const objects = [...Object.values(saved?.objects ?? {}), ...(saved?.added ?? []), ...(station?.objects ?? [])];
  if (objects.some((o) => Object.values(o.props ?? {}).some((value) => refersTo(value, name))))
    throw new Error(`The station uses "${name}": ${change} it when this flow isn't edited live.`);
}

/** The rename that takes the variables from `list` to `next`, as [from, to]; null when the change is no rename. */
export function renameBetween(list: Variables, next: Variables): [string, string] | null {
  const gone = list.filter((v) => !next.some((x) => x.name === v.name));
  const come = next.filter((v) => !list.some((x) => x.name === v.name));
  return gone.length === 1 && come.length === 1 ? [gone[0].name, come[0].name] : null;
}

/** Undo or Redo takes the variables from `list` to `next`, and `then` are the objects of the step it goes to. Changes on
 *  the Station page are no steps, so only a rename goes back: a property that differs from the step's by that alone
 *  takes the step's value, and one bound to the new name since takes the old one, as a block's param does. One that
 *  used that name before the rename keeps it. */
export function restoredObjects(now: Station | null, then: Station | null, list: Variables, next: Variables) {
  const renamed = renameBetween(list, next);
  if (!renamed) return now;
  const [from, to] = renamed;
  const were = new Map(then?.objects.map((o) => [o.id, o.props]));
  const same = (a: ParamValue, b: ParamValue) => JSON.stringify(a) === JSON.stringify(b);
  return withProps(now, (value, id, key) => {
    const was = were.get(id)?.[key];
    if (was !== undefined) {
      if (same(was, value)) return value;
      if (same(renameRef(value, from, to), was) || same(renameRef(was, to, from), value)) return was;
      if (refersTo(was, from)) return value;
    }
    return refersTo(value, from) ? renameRef(value, from, to) : value;
  });
}

/** What tells a station `variables` and `station`'s objects while it holds other variables, `held`: it checks each
 *  against the other, so it has the names of both while the objects change. */
export function withObjects(held: Variables, variables: Variables, station: Station): ClientMsg[] {
  const old = held.filter((v) => !variables.some((x) => x.name === v.name));
  return [
    { type: "variables.set", variables: [...variables, ...old] },
    { type: "station.set", station },
    ...(old.length ? [{ type: "variables.set" as const, variables }] : []),
  ];
}

/** Whether a property of the station's objects uses a variable that `list` has and `old` didn't, by name and type: the
 *  station may have refused that property before, and is told its objects again. */
export function usedAnew(station: Station | null, old: Variables, list: Variables): boolean {
  const fresh = list.filter((v) => !old.some((x) => x.name === v.name && x.type === v.type));
  return !!station?.objects.some((o) =>
    Object.values(o.props ?? {}).some((value) => fresh.some((v) => refersTo(value, v.name))),
  );
}

/** Why `v` can't be changed now, or "": nothing can (`readOnly`), or the list waits for a run and it isn't tunable. The
 *  Variables card and Tune's Apply go by it. */
export const variableLock = (v: Variable, locked: boolean, readOnly?: string) =>
  readOnly || (locked && !v.tunable ? "Not tunable: it changes after the run" : "");

/** A list with one variable changed: a rename also rewrites the formulas that use it. */
export function withVariable(list: Variables, name: string, next: Variable): Variables {
  if (next.name !== name) return renameDefinitions(list, name, next.name);
  return list.map((v) => (v.name === name ? next : v));
}

/** A new number variable, with a name that neither the flow's variables nor another app's live ones have. */
export const newVariable = (list: Variables, live: Variables = []): Variable => ({
  name: freeName("x", [...list, ...live]),
  type: "number",
  value: 0,
});

/** Another app's live variables (Julix's session) under the flow's own, as Simulink takes the base workspace under the
 *  model's: a name the flow has is the flow's, so the live one is `shadowed` (greyed in the card, never used). */
export function liveRows(own: Variables, live: Variables): { v: Variable; shadowed: boolean }[] {
  const mine = new Set(own.map((v) => v.name));
  return live.map((v) => ({ v, shadowed: mine.has(v.name) }));
}

/** Julix's variables as the station has them, then those only the page's server has (no station yet, or one Julix
 *  hasn't found): the same list once the page has handed them to its station. */
export function liveOf(station: Variables, page: Variables): Variables {
  const have = new Set(station.map((v) => v.name));
  return [...station, ...page.filter((v) => !have.has(v.name))];
}

/** What a param can be bound to: the flow's variables, then the live ones they don't hide and that carry a value. */
export function bindable(own: Variables, live: Variables): Variables {
  return [
    ...own,
    ...liveRows(own, live)
      .filter(({ v, shadowed }) => !shadowed && v.value !== undefined)
      .map(({ v }) => v),
  ];
}

/** The app a live source names ("julix" → "Julix"). */
export const sourceLabel = (source: string) => (source ? source[0].toUpperCase() + source.slice(1) : "another app");
