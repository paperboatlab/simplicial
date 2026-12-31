// Arrange on the Flow canvas: what the open level shows, read for the kit's Arrange (arrangeOff), and its answer put
// back on the nodes. makeRoom, beside them, is what a block unfolded in place does.
import type { Arranged, ArrangeBlock, ArrangeDrawing, ArrangePort } from "@paperboatlab/ui/canvas";
import { isNote } from "./drawn.ts";
import { hasPlate, hasStepPorts, inForm, isBlock, type BlockData, type FlowNode, type Wire } from "./flowModel.ts";
import { absolute, FRAME_W, isFrame, type GroupNode } from "./groups.ts";
import { isPortType, PORT_IN } from "./portBlocks.ts";

const BLOCK_W = 190;
const BLOCK_H = 130;

const positive = (value: number | undefined, fallback: number) =>
  value !== undefined && Number.isFinite(value) && value > 0 ? value : fallback;

const isOpenFrame = (n: FlowNode): n is GroupNode => isFrame(n) && n.data.kind === "visual" && !n.data.collapsed;

/** A node's current size. An open frame's saved size wins over a stale measurement after a refit. */
function sizeOf(n: FlowNode): { width: number; height: number } {
  const open = isOpenFrame(n);
  return {
    width: open ? positive(n.data.size.w, BLOCK_W) : positive(n.measured?.width, positive(n.width, BLOCK_W)),
    height: open ? positive(n.data.size.h, BLOCK_H) : positive(n.measured?.height, positive(n.height, BLOCK_H)),
  };
}

export type Rect = { x: number; y: number; w: number; h: number };

/**
 * Room for a block that grew in place from `was` to `now` (a plate unfolded on the canvas): what
 * sits beside it on its level moves away by what it grew on that side, so nothing ends up under
 * it and the blocks moved keep their places relative to one another. Right of it, in the rows it
 * now spans, moves right; below it, in the columns it spans, moves down; above it, up.
 */
// ponytail: one push per side, no cascade; a block pushed into a third one stays overlapped, arrange (A) tidies that.
export function makeRoom(nodes: FlowNode[], id: string, was: Rect, now: Rect): FlowNode[] {
  const self = nodes.find((n) => n.id === id);
  const right = Math.max(0, now.x + now.w - (was.x + was.w));
  const down = Math.max(0, now.y + now.h - (was.y + was.h));
  const up = Math.max(0, was.y - now.y);
  if (!self || right + down + up === 0) return nodes;
  return nodes.map((n) => {
    if (n.id === id || n.parentId !== self.parentId || n.hidden) return n;
    const { width, height } = sizeOf(n);
    const { x, y } = n.position;
    const rows = y < now.y + now.h && y + height > now.y;
    const cols = x < now.x + now.w && x + width > now.x;
    const dx = rows && x >= was.x + was.w ? right : 0;
    const dy = cols && !dx ? (y >= was.y + was.h ? down : y + height <= was.y ? -up : 0) : 0;
    return dx || dy ? { ...n, position: { x: x + dx, y: y + dy } } : n;
  });
}

/** True when the open level itself has something the arrange action can move. */
export function canArrangeFlow(nodes: FlowNode[], level: string | null): boolean {
  return nodes.some((n) => (n.parentId ?? null) === level);
}

/**
 * Arrange moves the blocks a wire runs between, so the bends the user dragged are no longer where the wire must go: the
 * wires `shown` drop them, and the router draws them square again.
 */
export function clearWireBends(edges: Wire[], shown: ReadonlySet<string>): Wire[] {
  let changed = false;
  const next = edges.map((e) => {
    if (!e.data?.points || !shown.has(e.id)) return e;
    changed = true;
    const { points: _points, ...data } = e.data;
    return { ...e, data };
  });
  return changed ? next : edges;
}

/** A node's size and where each port's wire ends from its top left, as the canvas measured them. */
export type Measured = (id: string) => { width: number; height: number; ports: ArrangePort[] } | undefined;

const sideways = (p: ArrangePort) => p.side === "left" || p.side === "right";

/**
 * Ports where the block puts them itself, or all of them turned to face left: Arrange may turn such a block and move
 * what may move. A port a person put somewhere stays.
 */
function plain(data: BlockData, ports: readonly ArrangePort[]): boolean {
  if (data.rotation) return false;
  if (!data.ports && !data.mirror) return true;
  if (!data.ports || !data.mirror) return false;
  const all = (dir: "in" | "out", list: string[] = []) =>
    list.every((id) => ports.some((p) => p.id === id && p.dir === dir));
  return (
    Object.keys(data.ports).every((side) => side === "left" || side === "right") &&
    all("in", data.ports.right) &&
    all("out", data.ports.left)
  );
}

/** The plate the side ports are spread along, told by where they are: Arrange needs it to move one. */
function plateOf(width: number, ports: readonly ArrangePort[]): ArrangeBlock["plate"] {
  const side = ports.filter(sideways);
  if (!side.length) return;
  const height = Math.round((2 * side.reduce((sum, p) => sum + p.y, 0)) / side.length);
  const left = side.filter((p) => p.side === "left").map((p) => p.x);
  const right = side.filter((p) => p.side === "right").map((p) => p.x);
  const across =
    left.length && right.length ? Math.round(Math.max(...right) - Math.min(...left)) + 2 : Math.min(64, width);
  return { width: across, height, least: 56 };
}

/** A block, or a group drawn as one, as Arrange reads it. */
function blockOf(
  n: FlowNode,
  at: { x: number; y: number },
  { width, height, ports }: NonNullable<ReturnType<Measured>>,
): ArrangeBlock {
  const block = { id: n.id, x: at.x, y: at.y, width, height, ports };
  if (!isBlock(n)) return block; // a subsystem, a story, a frame shut: turned by nobody
  const def = inForm(n.data.def, n.data.params);
  // a level's own In stands in the first column, its Out in the last
  if (isPortType(def.type)) return { ...block, pin: def.type === PORT_IN ? "first" : "last" };
  const turns = plain(n.data, ports);
  const name = def.type.split("/").at(-1)!;
  const sum = turns && name === "sum";
  const resets = turns && (name === "integrator" || name === "discrete_integrator");
  // only a plate is drawn anew with a port somewhere else
  const movable =
    !hasPlate(def, n.data.missing) || n.data.unfolded
      ? []
      : ports.filter((p) => sideways(p) && ((sum && p.dir === "in") || (resets && p.id === "reset"))).map((p) => p.id);
  return {
    ...block,
    note: isNote(n.data),
    plate: plateOf(width, ports),
    turned: !!n.data.mirror,
    turns,
    step: hasStepPorts(def),
    sum,
    backStays: resets,
    movable,
  };
}

/**
 * What the open level shows, as the kit's Arrange reads it: blocks, the wires between them and the open frames, on the
 * canvas's own coordinates. The In and Out the level draws for wires from outside are left out: they go where the blocks
 * go.
 */
export function drawingOf(shown: { nodes: readonly FlowNode[]; edges: Wire[] }, measured: Measured): ArrangeDrawing {
  const nodes = shown.nodes.filter((n) => !n.hidden && (isBlock(n) || isFrame(n)));
  const all = new Map(shown.nodes.map((n) => [n.id, n]));
  const blocks = nodes.flatMap((n) => {
    const m = isOpenFrame(n) ? undefined : measured(n.id);
    return m ? [blockOf(n, absolute(n, all), m)] : [];
  });
  const has = new Set(blocks.map((b) => b.id));
  const frames = nodes.filter(isOpenFrame);
  return {
    blocks,
    wires: shown.edges.flatMap((e) =>
      has.has(e.source) && has.has(e.target)
        ? [
            {
              source: e.source,
              sourceHandle: e.sourceHandle ?? "",
              target: e.target,
              targetHandle: e.targetHandle ?? "",
              step: e.data?.type === "step",
              bends: e.data?.points,
            },
          ]
        : [],
    ),
    frames: frames.map((f) => ({
      id: f.id,
      nodes: nodes.filter((n) => n.parentId === f.id).map((n) => n.id),
      ...absolute(f, all),
      width: f.data.size.w,
      height: f.data.size.h,
      minWidth: FRAME_W,
      minHeight: 120,
    })),
  };
}

/** The nodes with Arrange's answer in them, each at its place in what holds it; the same array when nothing changes. */
export function arranged(nodes: FlowNode[], answer: Arranged): FlowNode[] {
  const byId = new Map(nodes.map((n) => [n.id, n]));
  const to = (id: string) => answer.blocks.get(id) ?? answer.frames.get(id);
  let changed = false;
  const next = nodes.map((n): FlowNode => {
    const q = to(n.id);
    if (!q) return n;
    const holds = n.parentId ? byId.get(n.parentId) : undefined;
    const from = holds ? (to(holds.id) ?? absolute(holds, byId)) : { x: 0, y: 0 };
    const position = { x: q.x - from.x, y: q.y - from.y };
    const still = position.x === n.position.x && position.y === n.position.y;
    const frame = answer.frames.get(n.id);
    if (frame && isFrame(n)) {
      if (still && n.data.size.w === frame.width && n.data.size.h === frame.height) return n;
      changed = true;
      return { ...n, position, data: { ...n.data, size: { w: frame.width, h: frame.height } } };
    }
    const block = answer.blocks.get(n.id);
    if (block?.sides && isBlock(n)) {
      changed = true;
      // the block's own sides are not written
      const own = !block.turned && !block.sides.top && !block.sides.bottom;
      return {
        ...n,
        position,
        data: { ...n.data, mirror: block.turned || undefined, ports: own ? undefined : block.sides },
      };
    }
    if (still) return n;
    changed = true;
    return { ...n, position };
  });
  return changed ? next : nodes;
}
