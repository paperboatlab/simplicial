// A flow can run on a board instead of on this computer (simplicial#229; protocol/README.md "Boards"): the board a flow
// names among the station's, how it stands, and what is said of it. What the page knows of a board comes from its target
// file (catalog.targets). Pure; web/test/target.test.ts.
import { formatNumber } from "@paperboatlab/ui";
import { needMet, needWords, type NeedCheck, type NeedRow } from "@paperboatlab/ui/packages";
import type { ServerMsg, TargetDef } from "./protocol.ts";

export type TargetState = Extract<ServerMsg, { type: "target.state" }>;

/** How a board stands after `next`. The size, the step time and the late steps stay said until another program is
 *  written: the step time is only what was measured since the state before, so a state between two has none, and the
 *  late steps are a run's, said no more once it ends. */
export function nextTarget(was: TargetState | null, next: TargetState): TargetState {
  if (was?.on !== next.on || next.state === "writing") return next;
  const size = next.size ?? was.size,
    step_us = next.step_us ?? was.step_us,
    late = next.late ?? was.late;
  return {
    ...next,
    ...(size ? { size } : {}),
    ...(step_us === undefined ? {} : { step_us }),
    ...(late === undefined ? {} : { late }),
  };
}

export const targetOf = (targets: TargetDef[], on: string | undefined) => targets.find((t) => t.id === on);
/** The board whose pins a setting lists: the flow's, or the only one installed while the flow names none. */
export const pinBoardOf = (targets: TargetDef[], on: string | undefined) =>
  on ? targetOf(targets, on) : targets.length === 1 ? targets[0] : undefined;

/** A board as the sentences about a flow call it: an emulated one says so. */
export const inSentences = <B extends Pick<TargetDef, "short">>(board: B, emulated: boolean | undefined): B =>
  emulated ? { ...board, short: `emulated ${board.short}` } : board;

/** What is said of a board the flow names and the station hasn't, `id` being "<package>/<board>"; `need`: its package's
 *  row (boardNeeds), null while nothing is heard or there is nobody to ask. */
export function missingBoard(id: string, need: NeedRow | null): string {
  const [pkg, board = id] = id.split("/");
  if (!need) return `This station has no board ${board} of the package ${pkg}`;
  if (needMet(need) && !need.work) return `The package ${pkg} is installed, but this station has no board ${board}`;
  const of = `The board ${board} is in the package ${pkg}`;
  return need.work ? `${of}: ${need.work.text}` : `${of}, which ${need.detail ?? needWords(need)}`;
}

/** The rows of its package's check, as the notice over the flow shows them: the board is named under the package. */
export const boardNeeds = (checks: NeedCheck[], id: string): NeedRow[] =>
  checks.map((c) => ({
    ...c,
    sub: `${c.kind} · its board ${id.split("/")[1] ?? id}`,
    // why it isn't to be had, where the CLI says
    ...(c.state === "unlicensed" && c.why ? { detail: `isn't available to you: ${c.why}` } : {}),
  }));

/** How an emulated board stands. Nothing is plugged in for it, so what the station says of the real one (its port, what
 *  it keeps, what stands in its way) is none of it. */
export function emulatedState(state: TargetState | null): TargetState | null {
  if (!state) return null;
  const { port: _port, uploaded: _uploaded, refused, ...rest } = state;
  const met = refused && !["unplugged", "rights", "busy"].includes(refused.why);
  return { ...rest, plugged: true, ports: [], ...(met ? { refused } : {}) };
}

/** Seconds as a board's numbers are said: "10 ms", "60 s". */
export const seconds = (s: number) => (s < 1 ? `${formatNumber(s * 1000)} ms` : `${formatNumber(s)} s`);

/** Bytes as a board's memory is called: 32256 is its "32 KB". */
export const kilobytes = (bytes: number) => `${Math.round(bytes / 1024)} KB`;

/** The Clock step of a flow on a board: how full a step is, once the board has run one, and the steps of that run that
 *  started late, if any did. */
export function stepSays({ short }: TargetDef, dt: number, state: TargetState | null): string {
  const { step_us, late } = state ?? {};
  return [
    `One step every ${seconds(dt)} on the ${short}`,
    step_us === undefined ? "" : `This flow needs about ${seconds(step_us / 1e6)} of it`,
    late ? `${late} ${late === 1 ? "step" : "steps"} started late` : "",
  ]
    .filter(Boolean)
    .join(". ");
}

/** Why a board can't take a clock step of `dt`, or "". */
export function stepRefusal({ short, step }: TargetDef, dt: number, emulated?: boolean): string {
  const units = dt / step.unit;
  if (dt < step.min - 1e-12 || dt > step.max + 1e-12 || Math.abs(units - Math.round(units)) > 1e-6)
    return `The ${short} takes steps of ${seconds(step.min)} to ${seconds(step.max)}, in multiples of ${seconds(step.unit)}`;
  // a run stays with the board and hears it between two steps: it may need a shorter one than an upload (where the two
  // limits are one, a run takes every step the board does)
  if (step.run_max < step.max && dt >= step.run_max)
    return `A run's step has to be shorter than ${seconds(step.run_max)}${emulated ? "" : ": Upload takes this one"}`;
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
