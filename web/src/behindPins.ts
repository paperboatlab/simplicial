// What is behind the pins (protocol/README.md "Boards"): a flow's pin blocks on a station with ports of the same names
// run against the station, or on a board against its real pins. Whether there is that choice, by the engine's own rule
// (engine/core/src/join.cpp), and what the run controls say of it. Pure; web/test/behindPins.test.ts.
import type { BlockDef, ObjectDef, RunSettings, Station, TargetDef } from "./protocol.ts";
import { type BlockNode, type FlowNode, inForm, isBlock } from "./flow/flowModel.ts";
import { isFrame } from "./flow/groups.ts";
import { heldPins } from "./flow/pins.ts";

const PIN_NAME = /^[DA]\d+$/;
const commentedOut = (n: BlockNode) => !!n.data.commented && n.data.commentMode !== "through";

/** Whether the flow's station has a port that one of the flow's pin blocks, or a pin by its name, joins: only then is
 *  there anything to choose. A flow without a pin block has nothing to do with pins. */
export function onPins(nodes: FlowNode[], station: Station | null, objects: ObjectDef[], blocks: BlockDef[]): boolean {
  const frames = nodes.filter(isFrame);
  const used = new Set(
    nodes
      .filter(isBlock)
      .filter((n) => [...n.data.def.inputs, ...n.data.def.outputs].some((p) => p.stand_in))
      // a block of two pins joins by its first one
      .flatMap((n) => heldPins([...frames, n]).slice(0, 1))
      .map((h) => h.pin),
  );
  if (!used.size) return false;
  return !!station?.objects.some((object) => {
    const type = objects.find((o) => o.type === object.type)?.block;
    const def = blocks.find((b) => b.type === type);
    const node = nodes.filter(isBlock).find((n) => n.id === object.id);
    if (!def || (node && commentedOut(node))) return false;
    const { inputs, outputs } = inForm(def, node?.data.params ?? {});
    return [...inputs, ...outputs].some((p) => p.type !== "step" && (PIN_NAME.test(p.id) || used.has(p.id)));
  });
}

/** What a board's emulator is called, after the board's name: "Emulated Uno". */
export const emulatedName = (name: string) => `Emulated ${name}`;

/** A board's emulator among the places a flow can run: no board's id has a colon. */
const EMULATOR = "emulator:";
export const emulatorOf = (on: string) => `${EMULATOR}${on}`;

/** Where a flow runs, as Runs on names it: "" this computer, a board by its id, or that board's emulator. */
export const placeOf = ({ on, emulated }: RunSettings) => (!on ? "" : emulated ? emulatorOf(on) : on);

/** What a flow that runs somewhere else starts from: the model behind its pins and no port of the last one's, and this
 *  computer keeps nothing of a board's. */
export function runsOn(place: string): RunSettings {
  const emulated = place.startsWith(EMULATOR);
  const on = emulated ? place.slice(EMULATOR.length) : place;
  const from = { on: on || undefined, emulated: emulated || undefined, behind: undefined, port: undefined };
  return on ? from : { ...from, late: undefined, keep: undefined };
}

/** What Runs on offers after this computer: each board, with its emulator under it where its file has one, and then the
 *  flow's own place where the station offers no such one, with why. `called`: what a board's own row calls it. An
 *  emulator's row takes the short name: a closed list cuts "Emulated" before a whole one. */
export function places(targets: TargetDef[], value: RunSettings, called: (t: TargetDef) => string) {
  const offered: { value: string; label: string; meta?: string }[] = targets.flatMap((t) => [
    { value: t.id, label: called(t) },
    ...(t.emulator ? [{ value: emulatorOf(t.id), label: emulatedName(t.short) }] : []),
  ]);
  const now = placeOf(value);
  if (now && !offered.some((o) => o.value === now)) {
    // a board that no package here has, as the flow names it, or one without an emulator
    const board = targets.find((t) => t.id === value.on);
    const name = board?.short ?? value.on!;
    offered.push({
      value: now,
      label: value.emulated ? emulatedName(name) : name,
      meta: board ? "no emulator" : "not installed",
    });
  }
  return offered;
}

/** What the run controls call where the flow runs and what is behind its pins. */
export function targetSays({ on, emulated, behind }: RunSettings, board: Pick<TargetDef, "short"> | undefined) {
  if (!on) return "Simulation";
  const name = board?.short ?? on;
  return `${emulated ? emulatedName(name) : name} · ${behind === "real" ? "Real pins" : "Model"}`;
}

/** What the real pins need, while the flow runs on this computer. */
export const realPinsNeed = (targets: TargetDef[]) => (targets.length === 1 ? `the ${targets[0].short}` : "a board");
