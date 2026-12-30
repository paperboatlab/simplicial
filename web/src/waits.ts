// A station that waits for a person's first run (the engine's by_itself.cpp): what the window says of it, in the words
// Julix uses of Julia, and what it keeps across the reload that shows the flow and the one that starts the station.
import type { Which } from "./hubs.ts";
import type { Opening } from "./stationLink.ts";

type Store = Pick<Storage, "getItem" | "setItem" | "removeItem">;
type Open = NonNullable<Opening["open"]>;

const WHY = "simplicial.waits.why"; // what differs from the last start a person asked for, or leads out
const RUN = "simplicial.waits.run"; // Run was pressed: run the flow once its station is up
const flowOf = (open: Open) => `${open.hub ?? ""}:${open.path}`;

/** Why a station waits, when it is more than that it was never started here (stationRouting.ts's Waiting). */
export type Why = { changed: string[]; out?: string };

export function keepWhy(store: Store, open: Open, { changed, out }: Why) {
  store.setItem(WHY, JSON.stringify({ flow: flowOf(open), changed, out }));
}

export function whyFor(store: Store, open: Open): Why {
  try {
    const kept = JSON.parse(store.getItem(WHY) ?? "null") as ({ flow?: string } & Partial<Why>) | null;
    if (kept?.flow === flowOf(open) && Array.isArray(kept.changed))
      return { changed: kept.changed, ...(typeof kept.out === "string" ? { out: kept.out } : {}) };
  } catch {
    /* nothing kept */
  }
  return { changed: [] };
}

/** Run was pressed on a waiting station: `takeRun` answers true once, on the page that opens this flow next. */
export function askRun(store: Store, open: Open) {
  store.setItem(RUN, flowOf(open));
}

export const forgetRun = (store: Store) => store.removeItem(RUN);

const ASKED = "pb.asked-start";
const askedFor = (port: number, { hub, folder, path, name, version }: Which) =>
  JSON.stringify([port, hub, folder, path, name, version]);
/** A start a person asked for, on `port`. Made again for a port another program took, it is theirs too (`wasAsked`): a
 *  station that is never started by itself would wait for them again. Kept by the window, so no address can say it. */
export const keepAsked = (store: Store, port: number, start: Which) => store.setItem(ASKED, askedFor(port, start));
export const wasAsked = (store: Store, port: number, start: Which) => store.getItem(ASKED) === askedFor(port, start);

const TAKEN = "pb.port-taken";
const TAKEN_MOST = 3;
const TAKEN_WITHIN = 60_000;
/** Whether a start whose port another program took goes again by itself, on another port: three times in a minute, then
 *  the wait screen says why, with its Retry. Counted in `store`, which the window keeps as it loads again. */
export function againForPort(store: Store, now = Date.now()): boolean {
  const kept = (store.getItem(TAKEN) ?? "")
    .split(" ")
    .map(Number)
    .filter((at) => at && now - at < TAKEN_WITHIN);
  if (kept.length >= TAKEN_MOST) return false;
  store.setItem(TAKEN, [...kept, now].join(" "));
  return true;
}

export function takeRun(store: Store, open: Open | undefined): boolean {
  const kept = store.getItem(RUN);
  store.removeItem(RUN);
  return !!open && kept === flowOf(open);
}

const MOST = 3;
export function changedFiles(changed: string[]): string {
  const more = changed.length - MOST;
  return changed.slice(0, MOST).join(", ") + (more > 0 ? ` and ${more} more` : "");
}

/** In the run notch. */
export const waitsShort = ({ changed, out }: Why) =>
  out
    ? `${out} leads out of the station's folder`
    : changed.length
      ? `Station changed: ${changedFiles(changed)}`
      : "starts with your first run";
