// Why the flow can't be edited, or run, in the words the page shows (the canvas's lock, the Run key's and the menus'
// greyed items). Pure; web/test/locks.test.ts runs it.
import { type FlowNode, isBlock } from "./flow/flowModel.ts";
import { type GroupNode, isFrame, levelPath } from "./flow/groups.ts";

export const LOCKED = "A run is in progress: cancel it to edit the flow";
/** Why Tune can't measure in your run after a reload: the station takes that only from the window that started it. */
export const NOT_STARTED_HERE = "This window didn't start the run: stop it to measure";
/** Why nothing in an example's window can be edited or saved (paperboat#75): it opened where it is. */
export const READ_ONLY = "An example is read-only: copy it to change it";

/** The lock of a flow whose station waits to be started: its blocks have no catalog yet, which is not being missing. */
export const STATION_WAITS = "The station starts with your first run";

/** The lock of a flow whose program a board runs, or is being sent: what runs there is what was sent. */
export const ON_BOARD = "A run is on the board: a change here takes a new Run";
export const TO_BOARD = "The flow is going to the board: stop it to edit the flow";

/** Why the flow can't be edited, or "": a run is in progress, the window has no station, or it is an example's. */
export function editLock(at: {
  running: boolean;
  noStation: boolean;
  example: boolean;
  waits?: boolean;
  /** This window's flow is on a board, running there or on its way. */
  board?: "running" | "sending";
}): string {
  if (at.board) return at.board === "running" ? ON_BOARD : TO_BOARD;
  if (at.running) return LOCKED;
  if (at.waits) return STATION_WAITS;
  if (at.noStation) return "No station: open the flow on its station to edit and run it";
  if (at.example) return READ_ONLY;
  return "";
}

/** Inside a linked group the blocks are its file's: read-only here. Why, or "". */
export function linkedLock(level: string | null, nodes: FlowNode[]): string {
  const linkedTo = levelPath(level, nodes).find((g) => g.data.source)?.data.source;
  return linkedTo ? `Linked to ${linkedTo.path}: Unlink it to edit it here` : "";
}

/** Why the flow can't run without one: the search offers Choose a station… right under it. */
export const NO_CONNECTION = "Not connected to a station";

/** Why the flow can't run, or "": a run is in progress, its requested file is opening, no station, nothing on it, a
 *  block the station lacks, or a linked group whose file is missing. */
export function whyNoRun(at: { running: boolean; opening: boolean; connected: boolean; nodes: FlowNode[] }): string {
  const { nodes } = at;
  if (at.running) return "A run is in progress";
  if (at.opening) return "The requested flow is still opening";
  if (!at.connected) return NO_CONNECTION;
  if (!nodes.length) return "The flow is empty: add a block (/)";
  if (nodes.some((n) => isBlock(n) && n.data.missing))
    return "A block this station doesn't have is on the flow: replace or delete it";
  const lost = nodes.find((n): n is GroupNode => isFrame(n) && !!n.data.lost);
  if (lost) return `${lost.data.label}'s subsystem file is missing: Locate it on its card`;
  return "";
}
