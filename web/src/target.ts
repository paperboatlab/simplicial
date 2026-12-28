// A flow can run on a board instead of on this computer (simplicial#229; protocol/README.md "Boards"): the board a flow
// names among the station's, how it stands, and what is said of it. What the page knows of a board comes from its target
// file (catalog.targets). Pure; web/test/target.test.ts.
import { formatNumber } from "@paperboatlab/ui";
import type { ServerMsg, TargetDef } from "./protocol.ts";

export type TargetState = Extract<ServerMsg, { type: "target.state" }>;

/** How a board stands after `next`. The size and the step time stay said until another program is written: the step
 *  time is only what was measured since the state before, so a state between two has none. */
export function nextTarget(was: TargetState | null, next: TargetState): TargetState {
  if (was?.on !== next.on || next.state === "writing") return next;
  const size = next.size ?? was.size,
    step_us = next.step_us ?? was.step_us;
  return { ...next, ...(size ? { size } : {}), ...(step_us === undefined ? {} : { step_us }) };
}

export const targetOf = (targets: TargetDef[], on: string | undefined) => targets.find((t) => t.id === on);

/** Seconds as a board's numbers are said: "10 ms", "60 s". */
export const seconds = (s: number) => (s < 1 ? `${formatNumber(s * 1000)} ms` : `${formatNumber(s)} s`);

/** Bytes as a board's memory is called: 32256 is its "32 KB". */
export const kilobytes = (bytes: number) => `${Math.round(bytes / 1024)} KB`;

/** Why a board can't take a clock step of `dt`, or "". */
export function stepRefusal({ short, step }: TargetDef, dt: number): string {
  const units = dt / step.unit;
  if (dt < step.min - 1e-12 || dt > step.max + 1e-12 || Math.abs(units - Math.round(units)) > 1e-6)
    return `The ${short} takes steps of ${seconds(step.min)} to ${seconds(step.max)}, in multiples of ${seconds(step.unit)}`;
  // a run stays with the board and hears it between two steps: it may need a shorter one than an upload (where the two
  // limits are one, a run takes every step the board does)
  if (step.run_max < step.max && dt >= step.run_max)
    return `A run's step has to be shorter than ${seconds(step.run_max)}: Upload takes this one`;
  return "";
}

/** What the Port setting offers: Automatic, which only takes a board that says itself what it is, then this computer's
 *  ports. The flow's own stays listed when it isn't there. */
export function portChoices(state: TargetState | null, chosen: string | undefined) {
  const ports = state?.ports ?? [];
  const found = ports.find((p) => p.board)?.port;
  return [
    { value: "", label: "Automatic", ...(found ? { meta: found } : {}) },
    ...ports.map((p) => ({ value: p.port, label: p.port, meta: p.name })),
    ...(chosen && !ports.some((p) => p.port === chosen)
      ? [{ value: chosen, label: chosen, meta: "not plugged in" }]
      : []),
  ];
}
