// Blocks that became a form of another: Boolean, Text and Matrix are Constant now. What was saved with one is read as
// the block that took its place, by the table the catalog has on that block (`replaces`), as the engine reads it
// (descriptor.cpp, with_replaced).
import type { BlockDef, Graph, GraphNode } from "../protocol.ts";

/** How this catalog reads a saved node: as it is, or as the block that took its place. A type the catalog has is that
 *  block, whatever another says it replaces. */
export function readerOf(blocks: BlockDef[]): (node: GraphNode) => GraphNode {
  const here = new Set(blocks.map((b) => b.type));
  const table = new Map(
    blocks.flatMap((b) =>
      (b.replaces ?? [])
        .filter((was) => was.type === b.type || !here.has(was.type))
        .map((was) => [was.type, { ...was, now: b.type }] as const),
    ),
  );
  return (node) => {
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

/** A saved graph as this catalog reads it; the graph itself where nothing in it was replaced. */
export function readReplaced(graph: Graph, blocks: BlockDef[]): Graph {
  const nodes = graph.nodes.map(readerOf(blocks));
  return nodes.every((n, i) => n === graph.nodes[i]) ? graph : { ...graph, nodes };
}
