// What a package's picture of a board is given while the flow runs on one: the target's file, which block has which of
// its pins, how the board stands, and what the last build and run took, nothing before. The page knows no board; the
// picture is the package's. Pure; web/test/boardPicture.test.ts.
import type { FlowNode } from "../flow/flowModel.ts";
import { type Held, heldPins } from "../flow/pins.ts";
import type { TargetDef } from "../protocol.ts";
import type { TargetState } from "../target.ts";

export type BoardPicture = {
  target: TargetDef;
  plugged: boolean;
  pins: readonly Held[];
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
): BoardPicture | undefined {
  if (!target) return;
  const now = state?.on === target.id ? state : null;
  return {
    target,
    plugged: !!now?.plugged,
    pins: heldPins(nodes),
    dt,
    ...(now?.size && { size: now.size }),
    ...(now?.step_us !== undefined && { step_us: now.step_us }),
  };
}
