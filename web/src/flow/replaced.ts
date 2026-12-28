// Blocks that became a form of another: Boolean, Text and Matrix are Constant now. And settings a block had once, such
// as a continuous block's own solver. What was saved with one is read as the block is now, by what the catalog has on it
// (`replaces`, `gone_params`), as the engine reads it (descriptor.cpp, with_replaced). And the variables of settings
// that hold a matrix, text before (read_matrix_variables there).
import { inForm, isRef, parseMatrixCells } from "@paperboatlab/ui/canvas";
import { say, type Said } from "../messages.ts";
import type {
  BlockDef,
  Graph,
  GraphEdge,
  GraphNode,
  ObjectDef,
  ParamDef,
  ParamValue,
  Station,
  StationFlow,
  Variables,
} from "../protocol.ts";
import { resolveMasks } from "./pss.ts";

/** A node without the settings its block has no more, and `had`: those of them that may have mattered. All may have,
 *  but null, "", auto, 0, start = zero, realize = solver where the block computes as it did (it has a domain or a
 *  sample_time: a Derivative started from zero then), and the solver and realize of a block that works in samples and
 *  always did. */
function withoutGone(node: GraphNode, def: BlockDef | undefined): { node: GraphNode; had: string } {
  const gone = def?.gone_params;
  const saved = node.params;
  if (!gone || !saved) return { node, had: "" };
  const has = (id: string) => def.params.some((p) => p.id === id);
  const { sample_time: every, realize, domain } = saved;
  // in samples, and always was: z, or a filter with a sample_time it didn't integrate
  const samples = has("domain")
    ? domain === "z"
    : has("sample_time") &&
      typeof every === "number" &&
      every > 0 &&
      (realize == null || (typeof realize === "string" && realize !== "solver"));
  // where realize goes, sample_time stays unless the block surely doesn't sample
  const unsampled = has("domain") ? domain === undefined || domain === "s" : realize === "solver";
  const drop = gone.includes("realize") && "realize" in saved && unsampled ? [...gone, "sample_time"] : gone;
  const dropped = [...new Set(drop)].filter((id) => id in saved);
  if (!dropped.length) return { node, had: "" };
  const quiet = (id: string, value: ParamValue) =>
    value === null ||
    value === "" ||
    value === "auto" ||
    value === 0 ||
    (id === "realize" && value === "solver" && (has("domain") || has("sample_time"))) ||
    (id === "start" && value === "zero") ||
    (id === "sample_time" && realize === "solver") ||
    (samples && (id === "solver" || id === "realize"));
  const said = (v: ParamValue) => (typeof v !== "object" ? String(v) : "var" in v ? `the variable ${v.var}` : v.expr);
  return {
    node: { ...node, params: Object.fromEntries(Object.entries(saved).filter(([id]) => !dropped.includes(id))) },
    had: dropped
      .filter((id) => !quiet(id, saved[id]!))
      .map((id) => `${id} = ${said(saved[id]!)}`)
      .join(", "),
  };
}

/** The ports of a node that wires are on. */
export type Wired = { inputs: string[]; outputs: string[] };

export function wiredPorts(edges: GraphEdge[], id: string): Wired {
  return {
    inputs: edges.filter((e) => e.to[0] === id).map((e) => e.to[1]),
    outputs: edges.filter((e) => e.from[0] === id).map((e) => e.from[1]),
  };
}

const hasPorts = (def: BlockDef, { inputs, outputs }: Wired) =>
  inputs.every((port) => def.inputs.some((p) => p.id === port)) &&
  outputs.every((port) => def.outputs.some((p) => p.id === port));
const hasSettings = (def: BlockDef, node: GraphNode) =>
  Object.keys(node.params ?? {}).every((id) => def.params.some((p) => p.id === id));

/** How this catalog reads a saved node: as it is, without the settings its block has no more, or as the block that took
 *  its place. A type the catalog has is that block, whatever another says it replaces. Where two blocks replace one
 *  type (two toolkits' "save"), it is the one with the ports the node's wires are on, and then with its settings. */
export function readerOf(blocks: BlockDef[]): (node: GraphNode, wired?: Wired) => GraphNode {
  const defs = new Map(blocks.map((b) => [b.type, b]));
  const here = new Set(blocks.map((b) => b.type));
  const table = new Map<string, { def: BlockDef; form: string; params?: Record<string, string> }[]>();
  for (const def of blocks)
    for (const was of def.replaces ?? [])
      if (was.type === def.type || !here.has(was.type))
        table.set(was.type, [...(table.get(was.type) ?? []), { def, form: was.form, params: was.params }]);
  return (saved_node, wired = { inputs: [], outputs: [] }) => {
    const { node } = withoutGone(saved_node, defs.get(saved_node.type));
    const all = table.get(node.type);
    if (!all) return node;
    const wires = all.filter((w) => hasPorts(w.def, wired));
    const was = wires.find((w) => hasSettings(w.def, node)) ?? wires[0] ?? all[0]!;
    const saved = node.params ?? {};
    const params = Object.fromEntries(
      Object.entries(saved).flatMap(([id, value]) => {
        const now = was.params?.[id] ?? id;
        return now !== id && now in saved ? [] : [[now, value]];
      }),
    );
    return { ...node, type: was.def.type, params: was.form ? { form: was.form, ...params } : params };
  };
}

/** A saved graph as this catalog reads it; the graph itself where nothing in it was replaced or is gone. */
export function readReplaced(graph: Graph, blocks: BlockDef[]): Graph {
  const read = readerOf(blocks);
  const nodes = graph.nodes.map((n) => read(n, wiredPorts(graph.edges, n.id)));
  return nodes.every((n, i) => n === graph.nodes[i]) ? graph : { ...graph, nodes };
}

/** What is said once when a saved flow opens and blocks in it may compute otherwise without settings they had. */
export function goneNote(graph: Graph, blocks: BlockDef[]): Said | null {
  const defs = new Map(blocks.map((b) => [b.type, b]));
  const changed = graph.nodes.flatMap((n) => {
    const def = defs.get(n.type);
    const { had } = withoutGone(n, def);
    if (!def || !had) return [];
    // "State space 1" for state_space-1; the id beside the name where somebody gave it one
    const own = n.id.startsWith(`${n.type}-`) ? n.id.slice(n.type.length + 1) : null;
    const block = own === null ? `${def.label} (${n.id})` : /^\d+$/.test(own) ? `${def.label} ${own}` : def.label;
    return [{ block, had }];
  });
  if (!changed.length) return null;
  if (changed.length === 1) return say("simplicial.msg.block-changed", changed[0]!);
  const each = changed.map((c) => `${c.block} had ${c.had}`).join("; ");
  return say("simplicial.msg.blocks-changed", { count: changed.length, blocks: each });
}

/** The text variables that only matrix settings read, their text a matrix: they are matrix variables now. One that
 *  anything else reads stays a text, and the setting refuses it. */
export function matrixNames(
  variables: Variables,
  graph: Graph,
  station: Station | null,
  blocks: BlockDef[],
  objects: ObjectDef[],
): string[] {
  const matrices = new Set<string>(),
    others = new Set<string>();
  const read = (values: object | undefined, defs: ParamDef[]) => {
    for (const [id, value] of Object.entries(values ?? {})) {
      const type = defs.find((p) => p.id === id)?.type;
      if (isRef(value)) {
        if ("var" in value) (type === "matrix" ? matrices : others).add(value.var);
      } else if (type === "variable" && typeof value === "string") others.add(value); // a block that takes it by name
    }
  };
  const defs = new Map(blocks.map((b) => [b.type, b]));
  for (const n of resolveMasks(readReplaced(graph, blocks)).nodes) {
    const def = defs.get(n.type);
    read(n.params, def ? inForm(def, n.params ?? {}).params : []);
  }
  for (const o of station?.objects ?? []) read(o.props, objects.find((d) => d.type === o.type)?.props ?? []);
  return variables
    .filter((v) => (v.type ?? "text") === "text" && matrices.has(v.name) && !others.has(v.name))
    .filter((v) => typeof v.value === "string" && !("error" in parseMatrixCells(v.value)))
    .map((v) => v.name);
}

/** `variables` with the texts in `names` as matrix variables; the list itself where there are none. */
export function asMatrices(variables: Variables, names: string[]): Variables {
  const retyped = (v: Variables[number]) => (v.type ?? "text") === "text" && names.includes(v.name);
  return variables.some(retyped) ? variables.map((v) => (retyped(v) ? { ...v, type: "matrix" } : v)) : variables;
}

/** A flow file with the variables in `names` as matrix variables: its own, and its changes to the station's. */
export function withMatrices(file: StationFlow, names: string[]): StationFlow {
  if (!names.length) return file;
  const own = file.variables ?? [];
  const changes = { ...file.overrides?.variables };
  const theirs = names.filter((name) => !own.some((v) => v.name === name));
  for (const name of theirs) {
    const was = changes[name];
    const fields = was === undefined ? {} : typeof was === "object" ? was : { value: was };
    changes[name] = { ...fields, type: "matrix" };
  }
  return {
    ...file,
    ...(file.variables ? { variables: asMatrices(own, names) } : {}),
    ...(theirs.length ? { overrides: { ...file.overrides, variables: changes } } : {}),
  };
}
