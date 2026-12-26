// Blocks that became a form of another: Boolean, Text and Matrix are Constant now. And settings a block had once, such
// as a continuous block's own solver. What was saved with one is read as the block is now, by what the catalog has on it
// (`replaces`, `gone_params`), as the engine reads it (descriptor.cpp, with_replaced).
import { say, type Said } from "../messages.ts";
import type { BlockDef, Graph, GraphNode, ParamValue } from "../protocol.ts";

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

/** How this catalog reads a saved node: as it is, without the settings its block has no more, or as the block that took
 *  its place. A type the catalog has is that block, whatever another says it replaces. */
export function readerOf(blocks: BlockDef[]): (node: GraphNode) => GraphNode {
  const defs = new Map(blocks.map((b) => [b.type, b]));
  const here = new Set(blocks.map((b) => b.type));
  const table = new Map(
    blocks.flatMap((b) =>
      (b.replaces ?? [])
        .filter((was) => was.type === b.type || !here.has(was.type))
        .map((was) => [was.type, { ...was, now: b.type }] as const),
    ),
  );
  return (saved_node) => {
    const { node } = withoutGone(saved_node, defs.get(saved_node.type));
    const was = table.get(node.type);
    if (!was) return node;
    const saved = node.params ?? {};
    const params = Object.fromEntries(
      Object.entries(saved).flatMap(([id, value]) => {
        const now = was.params?.[id] ?? id;
        return now !== id && now in saved ? [] : [[now, value]];
      }),
    );
    return { ...node, type: was.now, params: { form: was.form, ...params } };
  };
}

/** A saved graph as this catalog reads it; the graph itself where nothing in it was replaced or is gone. */
export function readReplaced(graph: Graph, blocks: BlockDef[]): Graph {
  const nodes = graph.nodes.map(readerOf(blocks));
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
