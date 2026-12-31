// A block for hardware has stand-in ports: what goes through one is only there in a simulation. A station's block whose
// ports say which pins they are is the board at those ports and the model at its others. Which blocks of the canvas a
// board's program leaves out, by the engine's own rule, which wires are only the model's, and which go to a stand-in.
// Pure; web/test/standIns.test.ts.
import type { BlockDef, PortDef } from "../protocol.ts";
import { type BlockNode, type FlowNode, inForm, isBlock, type Wire } from "./flowModel.ts";
import { isFrame } from "./groups.ts";
import { withoutPortBlocks } from "./portBlocks.ts";

const at = (port: PortDef | undefined) => !!port?.stand_in;
const forHardware = ({ inputs, outputs }: BlockDef) => inputs.some(at) || outputs.some(at);
const out = (n: BlockNode) => !!n.data.commented && n.data.commentMode !== "through";
const through = (n: BlockNode) => !!n.data.commented && n.data.commentMode === "through";
/** The ports of a station's block that say which pin they are. */
const pinPorts = (n: BlockNode, side: "inputs" | "outputs") =>
  n.data.def.linked ? inForm(n.data.def, n.data.params)[side].filter((p) => p.pin) : [];
const onPins = (n: BlockNode) => pinPorts(n, "inputs").length + pinPorts(n, "outputs").length > 0;
const isPin = (n: BlockNode, port: string, side: "inputs" | "outputs") => pinPorts(n, side).some((p) => p.id === port);

/** Whether a wire ends at a stand-in: it is drawn dashed. */
export function isStandIn(wire: Wire, defOf: (node: string) => BlockDef | undefined): boolean {
  return (
    at(defOf(wire.target)?.inputs.find((p) => p.id === wire.targetHandle)) ||
    at(defOf(wire.source)?.outputs.find((p) => p.id === wire.sourceHandle))
  );
}

/** The wires to and from the model's own ports of a station's block with pins, by id: on a board they carry nothing. */
export function modelWires(nodes: FlowNode[], edges: Wire[]): ReadonlySet<string> {
  const flat = withoutPortBlocks(nodes, edges);
  const blocks = new Map(flat.nodes.filter(isBlock).map((n) => [n.id, n]));
  const model = (id: string, port: string | null | undefined, side: "inputs" | "outputs") => {
    const n = blocks.get(id);
    return !!n && onPins(n) && !isPin(n, port ?? "", side);
  };
  return new Set(
    flat.wires
      .filter((w) => model(w.source, w.sourceHandle, "outputs") || model(w.target, w.targetHandle, "inputs"))
      .map((w) => w.id),
  );
}

/**
 * The blocks, and the closed groups with nothing else inside, that a board's program has none of: those that only feed
 * stand-ins, a station's objects and what only they give. A block for hardware stays, and so do a station's block with
 * pins and one that anything else reads, a Scope or nothing at all.
 */
export function onlySimulated(nodes: FlowNode[], edges: Wire[]): ReadonlySet<string> {
  const flat = withoutPortBlocks(nodes, edges);
  const blocks = new Map(flat.nodes.filter(isBlock).map((n) => [n.id, n]));
  const feeding = new Map(flat.wires.map((w) => [`${w.target}\u0000${w.targetHandle}`, w]));
  // The block whose value the input reads, through bypassed ones, and whether the way there goes through a stand-in.
  const source = (block: string, port: string, seen = 0): { from: string; port: string; standIn: boolean } | null => {
    const standIn = at(blocks.get(block)?.data.def.inputs.find((p) => p.id === port));
    const wire = feeding.get(`${block}\u0000${port}`);
    const from = wire && blocks.get(wire.source);
    if (!wire || !from || out(from) || seen > 64) return null;
    if (!through(from)) return { from: from.id, port: wire.sourceHandle ?? "", standIn };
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
    return on && { ...on, standIn: standIn || on.standIn };
  };

  // A pin of a station's block is an end of its own here, like a block for hardware.
  const pins = new Set<string>();
  const end = (id: string, port: string, side: "inputs" | "outputs") => {
    const n = blocks.get(id);
    if (!n || !isPin(n, port, side)) return id;
    const pin = `${id}\u0000${port}`;
    pins.add(pin);
    return pin;
  };
  const running = [...blocks.values()].filter((n) => !out(n) && !through(n));
  const wires: { from: string; to: string; standIn: boolean }[] = [];
  for (const n of running)
    for (const port of n.data.def.inputs) {
      const found = source(n.id, port.id);
      if (found)
        wires.push({
          from: end(found.from, found.port, "outputs"),
          to: end(n.id, port.id, "inputs"),
          standIn: found.standIn,
        });
    }
  // With a block for hardware in the flow, or a station's block with pins, the station's objects are behind the pins.
  const behind = new Set(
    running.some((n) => forHardware(n.data.def) || onPins(n))
      ? running.filter((n) => n.data.def.linked).map((n) => n.id)
      : [],
  );
  if (!behind.size && !wires.some((w) => w.standIn)) return new Set();

  // What only the model has: what they give on ports that are no pins, and all that is computed from it. A monitor that
  // reads something else too only loses that wire.
  const shows = (id: string) => {
    const def = blocks.get(id)?.data.def;
    return def?.kind === "monitor" && !def.outputs.length;
  };
  const model = new Set<string>();
  for (let more = behind.size > 0; more; ) {
    more = false;
    for (const w of wires)
      if (
        !w.standIn &&
        !behind.has(w.to) &&
        !model.has(w.to) &&
        !shows(w.to) &&
        (behind.has(w.from) || model.has(w.from))
      ) {
        model.add(w.to);
        more = true;
      }
  }
  // A monitor that reads nothing else has nothing to show on the board.
  for (const n of running) {
    const reads = wires.filter((w) => w.to === n.id);
    if (shows(n.id) && reads.length && reads.every((w) => behind.has(w.from) || model.has(w.from))) model.add(n.id);
  }
  // A pin block that would have to write such a value is refused when the flow runs, not left out.
  for (const n of running) if (forHardware(n.data.def)) model.delete(n.id);
  const only = (id: string) => behind.has(id) || model.has(id);

  const fed = new Set(wires.map((w) => w.from));
  const kept = new Set([
    ...pins,
    ...[...blocks.values()].filter((n) => !only(n.id) && (forHardware(n.data.def) || !fed.has(n.id))).map((n) => n.id),
  ]);
  const left = new Set([...behind, ...model]);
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
  grow(kept, (w) => !w.standIn && kept.has(w.to) && !only(w.from));
  grow(left, (w) => !kept.has(w.from) && (w.standIn || left.has(w.to)));
  // A station's block with pins is the board's pins: it stays.
  for (const n of running) if (behind.has(n.id) && onPins(n)) left.delete(n.id);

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
