// Blocks that became a form of another: Boolean, Text and Matrix are Constant now. And settings a block had once: a
// continuous block's own solver. What was saved with one is read as the block is now, by what the catalog has on it
// (`replaces`, `gone_params`), as the engine reads it (descriptor.cpp, with_replaced).
import { say, type Said } from "../messages.ts";
import type { BlockDef, Graph, GraphNode } from "../protocol.ts";

/** A node without the settings its block had once. */
function withoutGone(node: GraphNode, gone: readonly string[] | undefined): GraphNode {
  if (!gone?.some((id) => node.params && id in node.params)) return node;
  return { ...node, params: Object.fromEntries(Object.entries(node.params!).filter(([id]) => !gone.includes(id))) };
}

/** How this catalog reads a saved node: as it is, without the settings its block has no more, or as the block that took
 *  its place. A type the catalog has is that block, whatever another says it replaces. */
export function readerOf(blocks: BlockDef[]): (node: GraphNode) => GraphNode {
  const gone = new Map(blocks.map((b) => [b.type, b.gone_params]));
  const here = new Set(blocks.map((b) => b.type));
  const table = new Map(
    blocks.flatMap((b) =>
      (b.replaces ?? [])
        .filter((was) => was.type === b.type || !here.has(was.type))
        .map((was) => [was.type, { ...was, now: b.type }] as const),
    ),
  );
  return (saved_node) => {
    const node = withoutGone(saved_node, gone.get(saved_node.type));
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

/** What is said once when a saved flow opens and blocks in it had a solver of their own, other than `auto`. */
export function solverNote(graph: Graph, blocks: BlockDef[]): Said | null {
  const defs = new Map(blocks.map((b) => [b.type, b]));
  const had = graph.nodes.flatMap((n) => {
    const def = defs.get(n.type);
    const value = n.params?.solver;
    if (!def?.gone_params?.includes("solver") || value === undefined || value === "" || value === "auto") return [];
    const solver =
      typeof value !== "object" ? String(value) : "var" in value ? `the variable ${value.var}` : value.expr;
    // "State space 1" for state_space-1; the id beside the name where somebody gave it one
    const own = n.id.startsWith(`${n.type}-`) ? n.id.slice(n.type.length + 1) : null;
    const block = own === null ? `${def.label} (${n.id})` : /^\d+$/.test(own) ? `${def.label} ${own}` : def.label;
    return [{ block, solver }];
  });
  if (!had.length) return null;
  if (had.length === 1) return say("simplicial.msg.solver-dropped", had[0]!);
  const blocksSaid = had.map((h) => `${h.block} (${h.solver})`).join(", ");
  return say("simplicial.msg.solvers-dropped", { count: had.length, blocks: blocksSaid });
}
