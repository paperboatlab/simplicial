// What a picture of a board is given while the flow runs on one: the target's file, which block has which of its pins,
// which blocks are selected, how the board stands, and what the last build and run took, nothing before. The page knows
// no board: the Board picture block draws what the target's file gives, and a package may register an instrument of its
// own, which gets the same. Pure; web/test/boardPicture.test.ts.
import { emulatedName } from "../behindPins.ts";
import type { FlowNode } from "../flow/flowModel.ts";
import { type Held, heldPins } from "../flow/pins.ts";
import type { TargetDef } from "../protocol.ts";
import type { TargetState } from "../target.ts";

export type BoardPicture = {
  target: TargetDef;
  plugged: boolean;
  /** What runs and how it stands, in words: "Mk2 · not plugged in", "Emulated Mk2". */
  says: string;
  pins: readonly Held[];
  /** The blocks selected on the Flow. */
  picked: readonly string[];
  /** The clock step, s: what a step's time is part of. */
  dt: number;
  /** What the last program built takes, bytes. */
  size?: { flash: number; ram: number };
  /** The longest step the board took, µs. */
  step_us?: number;
};

export function boardPicture(
  target: TargetDef | undefined,
  state: TargetState | null,
  nodes: FlowNode[],
  dt: number,
  /** The flow runs on the board's emulator: nothing is plugged in. */
  emulated?: boolean,
): BoardPicture | undefined {
  if (!target) return;
  const now = state?.on === target.id ? state : null;
  const plugged = !emulated && !!now?.plugged;
  return {
    target,
    plugged,
    says: emulated ? emulatedName(target.short) : `${target.short}${plugged ? "" : " · not plugged in"}`,
    pins: heldPins(nodes),
    picked: nodes.filter((n) => n.selected).map((n) => n.id),
    dt,
    ...(now?.size && { size: now.size }),
    ...(now?.step_us !== undefined && { step_us: now.step_us }),
  };
}
