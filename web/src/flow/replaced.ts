// Blocks that became a form of another: Boolean, Text and Matrix are Constant now. And settings a block had once, such
// as a continuous block's own solver. What was saved with one is read as the block is now, by what the catalog has on it
// (`replaces`, `gone_params`), as the engine reads it (descriptor.cpp, with_replaced).
import { say, type Said } from "../messages.ts";
import type { BlockDef, Graph, GraphNode, ParamValue } from "../protocol.ts";

/** A node without the settings its block has no more. `had` and `now`: those it computes otherwise without, and what
 *  it does instead; what changes nothing goes without a word. */
function withoutGone(node: GraphNode, def: BlockDef | undefined): { node: GraphNode; had: string; now: string } {
  const gone = def?.gone_params;
  const saved = node.params;
  if (!gone || !saved) return { node, had: "", now: "" };
  // Transfer function and Zero-pole-gain are the ones with a domain
  const domains = def.params.some((p) => p.id === "domain");
  // where realize goes, sample_time stays only if the block works in samples as before: z, or a filter not integrated
  const sampled = domains ? saved.domain === "z" : saved.realize !== "solver";
  const drop = gone.includes("realize") && "realize" in saved && !sampled ? [...gone, "sample_time"] : gone;
  const dropped = [...new Set(drop)].filter((id) => id in saved);
  if (!dropped.length) return { node, had: "", now: "" };
  const changes = dropped.filter((id) => {
    const value = saved[id];
    if (value === "" || value === "auto" || value === 0) return false;
    if (id === "realize") return domains && value === "tustin" && saved.domain !== "z";
    if (id === "start") return domains && value === "steady";
    return id !== "sample_time" || saved.realize !== "solver";
  });
  const said = (v: ParamValue) => (typeof v !== "object" ? String(v) : "var" in v ? `the variable ${v.var}` : v.expr);
  return {
    node: { ...node, params: Object.fromEntries(Object.entries(saved).filter(([id]) => !dropped.includes(id))) },
    had: changes.map((id) => `${id} = ${said(saved[id]!)}`).join(", "),
    now: [
      changes.some((id) => id !== "start") && "the run's solver integrates it now",
      changes.includes("start") && "it starts at rest now",
    ]
      .filter(Boolean)
      .join(" and "),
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

/** What is said once when a saved flow opens and blocks in it compute otherwise without settings they had. */
export function goneNote(graph: Graph, blocks: BlockDef[]): Said | null {
  const defs = new Map(blocks.map((b) => [b.type, b]));
  const changed = graph.nodes.flatMap((n) => {
    const def = defs.get(n.type);
    const { had, now } = withoutGone(n, def);
    if (!def || !had) return [];
    // "State space 1" for state_space-1; the id beside the name where somebody gave it one
    const own = n.id.startsWith(`${n.type}-`) ? n.id.slice(n.type.length + 1) : null;
    const block = own === null ? `${def.label} (${n.id})` : /^\d+$/.test(own) ? `${def.label} ${own}` : def.label;
    return [{ block, had, now }];
  });
  if (!changed.length) return null;
  if (changed.length === 1) return say("simplicial.msg.block-changed", changed[0]!);
  const each = changed.map((c) => `${c.block} had ${c.had}: ${c.now}`).join("; ");
  return say("simplicial.msg.blocks-changed", { count: changed.length, blocks: each });
}
