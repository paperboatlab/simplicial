// The Flow canvas and the wire graph the engine runs (and a project file keeps): from one to the
// other, groups included, and new blocks placed on the level that is open.

import { absolute, frameAround, isFrame, ordered, STORY_DEF, toGroups } from "./groups.ts";
import type { BlockDef, FlowType, Graph, ParamValue } from "../protocol.ts";
import type { LinkedGroup } from "./pssLinks.ts";
import { resolveMasks } from "./pss.ts";
import { readReplaced } from "./replaced.ts";
import {
  freeId,
  inForm,
  isBlock,
  makeNode,
  makeWire,
  missingDef,
  portType,
  viewFromGraph,
  viewToGraph,
  type BlockNode,
  type FlowNode,
  type Wire,
} from "./flowModel.ts";

/** Wire graph → editor state. A node whose type isn't in the catalog is the block that took its place, else it stays, as
 *  a missing block; with `emptied`, so does a group with nothing in it (somebody may be in it, or fill it again). */
export function fromGraph(saved: Graph, blocks: BlockDef[], emptied = false): { nodes: FlowNode[]; edges: Wire[] } {
  const graph = readReplaced(saved, blocks);
  const defs = new Map(blocks.map((b) => [b.type, b]));
  const wires = graph.edges.map(({ from: [s, sp], to: [t, tp] }) => ({
    source: s,
    sourceHandle: sp,
    target: t,
    targetHandle: tp,
  }));
  const nodes = graph.nodes.map((n, i) => {
    const [x, y] = n.pos ?? [0, 120 * i];
    const def = defs.get(n.type);
    const node = makeNode(def ?? missingDef(n.type, n.params ?? {}, wires, n.id), n.id, x, y, n.params);
    return { ...node, data: { ...node.data, ...viewFromGraph(n), ...(def ? {} : { missing: true }) } };
  });
  const byId = new Map<string, BlockDef>(nodes.map((n) => [n.id, inForm(n.data.def, n.data.params)]));
  // Groups round their blocks and the groups in them, innermost first: each is made while
  // everything it holds still has its place on the whole canvas.
  const groups = graph.groups ?? [];
  const parentOf = new Map(groups.flatMap((g) => (g.parent ? [[g.id, g.parent] as const] : [])));
  const depth = (id: string) => {
    let d = 0;
    for (let p = parentOf.get(id); p && d < 64; p = parentOf.get(p)) d++;
    return d;
  };
  let all: FlowNode[] = nodes;
  for (const g of [...groups].sort((a, b) => depth(b.id) - depth(a.id))) {
    const inside = all.filter(
      (n) => !n.parentId && (isBlock(n) ? g.nodes.includes(n.id) : parentOf.get(n.id) === g.id),
    );
    // a linked group whose file is missing stays, to be found
    if (inside.length === 0 && !g.source && !(emptied && g.pos)) continue;
    const { frame, children } = frameAround(g.id, g.kind, inside, {
      label: g.label,
      collapsed: g.collapsed,
      seconds: g.params?.seconds,
      reset: g.params?.reset,
      release: g.release,
      pos: g.pos,
      sides: g.ports,
      expose: g.expose?.map((x) => ({ side: x.side, to: [x.to[0], x.to[1]] as [string, string] })),
      mask: g.mask,
      values: g.values,
      source: g.source,
      lost: (g as LinkedGroup).lost,
    });
    if (g.kind === "story") byId.set(g.id, STORY_DEF);
    const moved = new Map(children.map((c) => [c.id, c]));
    all = [...all.map((n) => moved.get(n.id) ?? n), frame];
  }
  // A frame's children are kept inside it, and so is a group in a frame.
  all = all.map((n) => {
    const p = n.parentId ? all.find((q) => q.id === n.parentId) : undefined;
    return p && isFrame(p) && p.data.kind === "visual" ? { ...n, extent: "parent" as const } : n;
  });
  const edges = wires.map((w, i) => {
    const wire = makeWire(w, portType(byId.get(w.source), w.sourceHandle, "outputs") ?? "signal");
    const points = graph.edges[i].points;
    return points ? { ...wire, data: { type: wire.data!.type, points } } : wire;
  });
  return { nodes: ordered(all), edges };
}

/** A block's params as the graph has them: a switch that adds ports (`if`), off as by default, isn't written, so a flow that doesn't use it stays as it was. */
function written({ def, params }: BlockNode["data"]): Record<string, ParamValue> {
  const byDefault = (id: string) => def.params.find((p) => p.id === id)?.default;
  const off = [...def.inputs, ...def.outputs].flatMap((p) => (p.if && !params[p.if] && !byDefault(p.if) ? [p.if] : []));
  return off.length > 0 ? Object.fromEntries(Object.entries(params).filter(([id]) => !off.includes(id))) : params;
}

/** The canvas as the wire graph; `flow`: the sheet's flow type, if one was chosen (#9). */
export function toGraph(nodes: FlowNode[], edges: Wire[], flow?: FlowType | null): Graph {
  const groups = toGroups(nodes);
  return {
    ...(flow ? { flow } : {}),
    nodes: nodes.filter(isBlock).map((n) => ({
      id: n.id,
      type: n.data.def.type,
      params: written(n.data),
      ...viewToGraph(n.data),
    })),
    edges: edges.map((e) => ({ from: [e.source, e.sourceHandle ?? ""], to: [e.target, e.targetHandle ?? ""] })),
    ...(groups.length > 0 ? { groups } : {}),
  };
}

/** `nodes` with each block's settings as a run takes them: a name its subsystem defines is what the subsystem gives it
 *  (pss.ts resolveMasks). For what the page itself reads of a block's settings, as the Board's instruments do. */
export function filledIn(nodes: FlowNode[]): FlowNode[] {
  const graph = toGraph(nodes, []);
  const filled = resolveMasks(graph);
  if (filled === graph) return nodes;
  const params = new Map(filled.nodes.map((n) => [n.id, n.params]));
  return nodes.map((n) => (isBlock(n) ? { ...n, data: { ...n.data, params: params.get(n.id) ?? n.data.params } } : n));
}

/** `toGraph` and every block's place on the whole canvas, for a project file (a run doesn't need places). */
export function toFlow(nodes: FlowNode[], edges: Wire[], flow?: FlowType | null): Graph {
  const byId = new Map(nodes.map((n) => [n.id, n]));
  const g = toGraph(nodes, edges, flow);
  return {
    ...g,
    nodes: g.nodes.map((n) => {
      const at = absolute(byId.get(n.id)!, byId);
      return { ...n, pos: [Math.round(at.x), Math.round(at.y)] };
    }),
    edges: g.edges.map((e, i) => (edges[i].data?.points ? { ...e, points: edges[i].data!.points } : e)),
  };
}

/**
 * A new block at `at` (flow coordinates on the whole canvas, its top-left), selected and the
 * only one selected; inside subsystem `level` when one is open. `params`: those that aren't its defaults.
 */
export function withBlock(
  nodes: FlowNode[],
  def: BlockDef,
  at: { x: number; y: number },
  level: string | null = null,
  live = false,
  params: Record<string, ParamValue> = {},
): [FlowNode[], string] {
  const id = freeId(def.type, nodes, live);
  const node = {
    ...inLevel(makeNode(def, id, Math.round(at.x), Math.round(at.y), params), level, nodes),
    selected: true,
  };
  return [[...nodes.map((n) => (n.selected ? { ...n, selected: false } : n)), node], id];
}

/** A new node placed in subsystem `level` (its position made relative to it), or as it is. */
export function inLevel<N extends FlowNode>(node: N, level: string | null, nodes: FlowNode[]): N {
  const host = level ? nodes.find((n) => n.id === level) : undefined;
  if (!host) return node;
  const o = absolute(host, nodes);
  return { ...node, parentId: level, position: { x: node.position.x - o.x, y: node.position.y - o.y } };
}
