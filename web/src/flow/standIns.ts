// A block for hardware has stand-in ports: what goes through one is only there in a simulation. Which blocks of the canvas
// a board's program leaves out, by the engine's own rule, and which wires go to a stand-in. Pure; web/test/standIns.test.ts.
import type { BlockDef, PortDef } from "../protocol.ts";
import { type BlockNode, type FlowNode, isBlock, type Wire } from "./flowModel.ts";
import { isFrame } from "./groups.ts";
import { withoutPortBlocks } from "./portBlocks.ts";

const at = (port: PortDef | undefined) => !!port?.stand_in;
const forHardware = ({ inputs, outputs }: BlockDef) => inputs.some(at) || outputs.some(at);
const out = (n: BlockNode) => !!n.data.commented && n.data.commentMode !== "through";
const through = (n: BlockNode) => !!n.data.commented && n.data.commentMode === "through";

/** Whether a wire ends at a stand-in: it is drawn dashed. */
export function isStandIn(wire: Wire, defOf: (node: string) => BlockDef | undefined): boolean {
  return (
    at(defOf(wire.target)?.inputs.find((p) => p.id === wire.targetHandle)) ||
    at(defOf(wire.source)?.outputs.find((p) => p.id === wire.sourceHandle))
  );
}

/**
 * The blocks, and the closed groups with nothing else inside, that only feed stand-ins: a board's program has none of
 * them. A block for hardware stays, and so does one that anything else reads, a Scope or nothing at all.
 */
export function onlySimulated(nodes: FlowNode[], edges: Wire[]): ReadonlySet<string> {
  const flat = withoutPortBlocks(nodes, edges);
  const blocks = new Map(flat.nodes.filter(isBlock).map((n) => [n.id, n]));
  const feeding = new Map(flat.wires.map((w) => [`${w.target}\u0000${w.targetHandle}`, w]));
  // The block whose value the input reads, through bypassed ones, and whether the way there goes through a stand-in.
  const source = (block: string, port: string, seen = 0): { from: string; standIn: boolean } | null => {
    const standIn = at(blocks.get(block)?.data.def.inputs.find((p) => p.id === port));
    const wire = feeding.get(`${block}\u0000${port}`);
    const from = wire && blocks.get(wire.source);
    if (!wire || !from || out(from) || seen > 64) return null;
    if (!through(from)) return { from: from.id, standIn };
    const { inputs, outputs } = from.data.def;
    const same = wire.sourceHandle ?? "";
    const id = inputs.some((p) => p.id === same)
      ? same
      : same === "out" && inputs.some((p) => p.id === "in")
        ? "in"
        : inputs.length === 1 && outputs.length === 1
          ? inputs[0].id
          : null;
    const on = id === null ? null : source(from.id, id, seen + 1);
    return on && { from: on.from, standIn: standIn || on.standIn };
  };

  const wires: { from: string; to: string; standIn: boolean }[] = [];
  for (const n of blocks.values()) {
    if (out(n) || through(n)) continue;
    for (const port of n.data.def.inputs) {
      const found = source(n.id, port.id);
      if (found) wires.push({ ...found, to: n.id });
    }
  }
  if (!wires.some((w) => w.standIn)) return new Set();

  const fed = new Set(wires.map((w) => w.from));
  const kept = new Set([...blocks.values()].filter((n) => forHardware(n.data.def) || !fed.has(n.id)).map((n) => n.id));
  const left = new Set<string>();
  const grow = (set: Set<string>, takes: (w: (typeof wires)[number]) => boolean) => {
    for (let more = true; more; ) {
      more = false;
      for (const w of wires)
        if (!set.has(w.from) && takes(w)) {
          set.add(w.from);
          more = true;
        }
    }
  };
  grow(kept, (w) => !w.standIn && kept.has(w.to));
  grow(left, (w) => !kept.has(w.from) && (w.standIn || left.has(w.to)));

  // a closed subsystem or story fades when every block in it does
  const inside = (group: string): BlockNode[] =>
    nodes.flatMap((n) => (n.parentId !== group ? [] : isFrame(n) ? inside(n.id) : isBlock(n) ? [n] : []));
  for (const n of nodes)
    if (isFrame(n)) {
      const own = inside(n.id).filter((b) => blocks.has(b.id));
      if (own.length && own.every((b) => left.has(b.id))) left.add(n.id);
    }
  return left;
}

/** The nodes of the canvas with those in `left` faded, each saying why. */
export function faded<N extends FlowNode>(shown: N[], left: ReadonlySet<string>, board: string): N[] {
  if (!left.size) return shown;
  const title = `Only in a simulation: on the ${board} the real thing takes its place`;
  return shown.map((n) =>
    left.has(n.id) ? { ...n, className: `${n.className ?? ""} sim-only`.trim(), domAttributes: { title } } : n,
  );
}
