// A station that waits for a person's first run (the engine's by_itself.cpp): what the window says of it, in the words
// Julix uses of Julia, and what it keeps across the reload that shows the flow and the one that starts the station.
import type { Opening } from "./stationLink.ts";

type Store = Pick<Storage, "getItem" | "setItem" | "removeItem">;
type Open = NonNullable<Opening["open"]>;

const CHANGED = "simplicial.waits.changed"; // what differs from the last start a person asked for
const RUN = "simplicial.waits.run"; // Run was pressed: run the flow once its station is up
const flowOf = (open: Open) => `${open.hub ?? ""}:${open.path}`;

export function keepChanged(store: Store, open: Open, changed: string[]) {
  store.setItem(CHANGED, JSON.stringify({ flow: flowOf(open), changed }));
}

export function changedFor(store: Store, open: Open): string[] {
  try {
    const kept = JSON.parse(store.getItem(CHANGED) ?? "null") as { flow?: string; changed?: string[] } | null;
    return kept?.flow === flowOf(open) && Array.isArray(kept.changed) ? kept.changed : [];
  } catch {
    return [];
  }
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
export const waitsShort = (changed: string[]) =>
  changed.length ? `Station changed: ${changedFiles(changed)}` : "starts with your first run";
