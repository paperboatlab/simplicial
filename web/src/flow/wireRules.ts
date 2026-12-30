// Which wires may join which ports on the Flow canvas, what type a new wire takes, and the port one to a
// subsystem's dashed + adds. Made afresh from the canvas's nodes on each render, like the canvas's other handlers.

import type { Connection, IsValidConnection } from "@xyflow/react";
import { connectError, netWireType, wireMismatch } from "@paperboatlab/ui/canvas";
import { GHOST_IN, GHOST_OUT, splitHandle, STORY_DEF } from "./groups.ts";
import type { BlockDef, Connectors, PortDef } from "../protocol.ts";
import { isBlock, portDef, portsOf, portType, wireEnd, type FlowNode, type Wire } from "./flowModel.ts";

/** Why output `from` may not join input `to`, if it may not: by type and unit. A list joins a matrix's input, as its
 *  column, and a matrix a number's: the run refuses one that is no single number. The engine's wire_mismatch. */
export function mismatch(from: PortDef, to: PortDef): string | null {
  if (to.matrix && (from.type === "numbers" || from.type === "vector")) return null;
  return wireMismatch(from, to);
}

/** Whether the canvas may join them by itself (a block dropped on a wire or beside a port): where they join at all, and
 *  no matrix goes to a number's input, since only the run sees whether it is one number. */
export const joinsUnasked = (from: PortDef, to: PortDef) =>
  !mismatch(from, to) && !(from.matrix && !to.matrix && (to.type ?? "signal") === "signal");

/** A wire to or from a subsystem's dashed + port (GHOST_IN, GHOST_OUT): it adds a port. */
export const isGhost = (c: Connection) => c.targetHandle === GHOST_IN || c.sourceHandle === GHOST_OUT;

/** The type of the port a wire to a dashed + port adds: into a new In, its source's; out of a new Out, its reader's. */
export const newPortType = (
  c: Connection,
  wireType: (c: Connection) => string,
  defOf: (id: string) => BlockDef | undefined,
) =>
  c.targetHandle === GHOST_IN ? wireType(c) : (portDef(defOf(c.target), c.targetHandle, "inputs")?.type ?? "signal");

/** `portBlocks`: the catalog has In and Out, so a subsystem's dashed + port can add one. */
export function wireRules(nodes: FlowNode[], connectors: Connectors, portBlocks = true) {
  const defOf = (id: string): BlockDef | undefined => {
    const n = nodes.find((x) => x.id === id);
    if (!n) return undefined;
    if (isBlock(n)) return portsOf(n);
    return n.data.kind === "story" ? STORY_DEF : undefined;
  };
  // A wire drawn to a collapsed group's port is a wire to the block inside it.
  const real = (c: Connection): Connection => {
    const s = c.sourceHandle ? splitHandle(c.sourceHandle) : null;
    const t = c.targetHandle ? splitHandle(c.targetHandle) : null;
    return {
      source: s ? s[0] : c.source,
      sourceHandle: s ? s[1] : c.sourceHandle,
      target: t ? t[0] : c.target,
      targetHandle: t ? t[1] : c.targetHandle,
    };
  };
  const wireType = (c: Connection | Wire) => {
    const end = wireEnd(defOf(c.source), c.sourceHandle, "outputs", connectors);
    return end && end.kind === "acausal"
      ? netWireType(connectors[end.cls])
      : (portType(defOf(c.source), c.sourceHandle, "outputs") ?? "signal");
  };

  // A wire joins ports of one type (signal to signal, step to step; any to anything but a
  // step), in one unit when both ends have one (#4). The engine checks again.
  const isValidConnection: IsValidConnection<Wire> = (shown) => {
    const c = real(shown as Connection);
    return c.source !== c.target && !refusal(c);
  };
  // Why a wire may not join, in words (null if it may): icon connectors by §4, plain ports by type and unit.
  const refusal = (c: Connection): string | null => {
    const [a, b] = [defOf(c.source), defOf(c.target)];
    // A subsystem's dashed + port takes any wire but a step: it becomes an In or Out block of that wire.
    if (c.targetHandle === GHOST_IN || c.sourceHandle === GHOST_OUT) {
      const [other, handle, side] =
        c.targetHandle === GHOST_IN ? [a, c.sourceHandle, "outputs" as const] : [b, c.targetHandle, "inputs" as const];
      const end = portDef(other, handle, side);
      if (!portBlocks) return "this station has no In and Out blocks (the engine's group package)";
      return !end
        ? "that port is not there"
        : end.type === "step"
          ? "a step wire joins a story's in and next, not a new port"
          : null;
    }
    const [ea, eb] = [
      wireEnd(a, c.sourceHandle, "outputs", connectors),
      wireEnd(b, c.targetHandle, "inputs", connectors),
    ];
    if (!ea || !eb) return "that port is not there";
    const bad = connectError(ea, eb);
    if (bad) return bad;
    const from = portDef(a, c.sourceHandle, "outputs");
    const to = portDef(b, c.targetHandle, "inputs");
    return from && to ? mismatch(from, to) : null;
  };
  // The same for the canvas's wires (the kit's useCanvasWires): null when the ports fit, else why not, "" for a block
  // wired to itself, which gets no words.
  const check = (shown: Connection): string | null => {
    if (shown.source === shown.target) return "";
    const c = real(shown);
    return c.source === c.target ? (refusal(c) ?? "") : refusal(c);
  };
  // What a wire is drawn as. One on a physical port is a net's whatever it was made or loaded as: it has no direction.
  const drawnType = (w: Wire) => {
    const type = wireType(real(w as Connection));
    return type.startsWith("net-") ? type : w.data?.type;
  };
  return { defOf, real, wireType, drawnType, isValidConnection, refusal, check };
}
