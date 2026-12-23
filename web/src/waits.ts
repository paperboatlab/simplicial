// A station that waits for a person's first run (the engine's by_itself.cpp): what the window says of it, in the words
// Julix uses of Julia, and what it keeps across the reload that shows the flow and the one that starts the station.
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
