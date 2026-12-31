// The run controls of a flow on a board (protocol/README.md "Boards"): what the board's well says, whether Run and
// Upload can be pressed and why not, and whether what the board runs alone is still this flow. Pure;
// web/test/targetRun.test.ts.
import { clockTime, type NotchWellState } from "@paperboatlab/ui";
import { emulatedName } from "./behindPins.ts";
import type { Graph, RunSettings, TargetDef, Variables } from "./protocol.ts";
import type { TargetState } from "./target.ts";

export const HOSTS = "The board is plugged into the host's computer: only the host can run a flow on it.";
export const HOSTS_EMULATED = "An emulated board runs on the host's computer: only the host can run a flow on it.";

export type Well = {
  state: NotchWellState;
  says: string;
  /** How far writing, building and sending have got, 0 to 1. */
  progress?: number;
  /** The program is on its way, or the board runs it and the station follows: Run is Stop. */
  busy: boolean;
  /** Why Run, Upload and End it can't be pressed, or "". */
  why: string;
  /** What Run says instead, where it has a way on that Upload hasn't: the board's emulator. */
  runWhy?: string;
};

const ON_ITS_WAY = {
  writing: ["Writing", 0.25],
  building: ["Building", 0.58],
  sending: ["Sending", 0.92],
} as const;

/** What of the computer's stands between the station and the board, as the station says it: no port at all, the port's
 *  rights, another program. */
export function inTheWay(state: TargetState | null) {
  const refused = state?.state === "ready" ? state.refused : undefined;
  return refused && ["unplugged", "rights", "busy"].includes(refused.why) ? refused : null;
}

/** Whether what the station refuses stands over the flow too. A board that just isn't plugged in is said at the board
 *  and at Port alone: that line would stand for as long as nobody plugs one in. */
export const overFlow = (refused: NonNullable<TargetState["refused"]>) =>
  refused.why !== "unplugged" || !!refused.command;

/** A board's state as a guest of a shared hub is shown it. They aren't at the board's computer, so they aren't offered
 *  the command that clears the way there. */
export function withoutCommand(state: TargetState | null): TargetState | null {
  if (!state?.refused?.command) return state;
  const { command: _command, ...refused } = state.refused;
  return { ...state, refused };
}

/** The well of a board that the flow names and the station hasn't; `why`: what is said of it. */
export const missingWell = (why: string): Well => ({ state: "away", says: "Not installed", busy: false, why });

/** How the board's well stands. `state`: what the station last said of this board, null until it has. A guest of a
 *  shared hub sees it, and can't use it. */
export function wellOf(def: TargetDef, state: TargetState | null, guest: boolean, emulated?: boolean): Well {
  const blocked = inTheWay(state);
  // The station watches a port's rights and whether a board is there, and takes those back by itself: they grey the
  // keys. Whether another program has the port it learns only by opening it, which starts the board again: that is what
  // the last press met, and the next one tries again.
  const unplugged = state && !state.plugged ? `No ${def.short} is plugged in` : "";
  const hosts = emulated ? HOSTS_EMULATED : HOSTS;
  const why = guest ? hosts : blocked?.why === "busy" ? unplugged : (blocked?.text ?? unplugged);
  // With nothing on any serial port there is no board to look for, and the emulator needs none. Where the station has
  // a command that clears the way to a port, its own sentence stands.
  const offer =
    def.emulator && !emulated && !guest && state && !state.plugged && !state.ports?.length && !blocked?.command
      ? { runWhy: `Plug in the ${def.short}, or choose ${emulatedName(def.short)} in Run settings` }
      : {};
  if (!state) return { state: "away", says: "", busy: false, why };
  if (state.state === "running") return { state: "busy", says: "", busy: true, why };
  if (state.state !== "ready") {
    const [says, mark] = ON_ITS_WAY[state.state];
    // a send that says how far it is takes the line the rest of the way, from where Building leaves it
    const from = ON_ITS_WAY.building[1];
    const progress = state.state === "sending" && state.sent !== undefined ? from + (1 - from) * state.sent : mark;
    return { state: "busy", says, progress, busy: true, why };
  }
  if (blocked && blocked.why !== "unplugged")
    return { state: "away", says: blocked.why === "busy" ? "Port busy" : "No access", busy: false, why };
  if (state.uploaded)
    return { state: "holds", says: `Uploaded ${clockTime(state.uploaded * 1000)}`, busy: false, why, ...offer };
  if (!state.plugged) return { state: "away", says: "Not plugged in", busy: false, why, ...offer };
  return { state: "ready", says: "Ready", busy: false, why };
}

/** What a program is made of: the blocks, their settings and wires, the variables and how it steps. Where the blocks
 *  stand and what the flow's file says besides are no part of it. */
export function programKey(graph: Graph, variables: Variables, settings: RunSettings): string {
  const { on, dt, solver, late, solver_options } = settings;
  return JSON.stringify([
    graph.nodes.map((n) => [n.id, n.type, n.params, n.commented && (n.comment_mode ?? "out")]),
    graph.edges.map((e) => [e.from, e.to]),
    variables,
    [on, dt, solver, late, solver_options?.sub_steps],
  ]);
}

/** What this window left running on a board: when the station says it was left, and the program's key. */
export type Left = { at: number; program: string };

/** Whether the board runs this flow alone, so far as this window knows: it left it there, and neither has changed. */
export const runsAlone = (left: Left | null, state: TargetState | null, program: string) =>
  !!left && state?.uploaded === left.at && left.program === program;
