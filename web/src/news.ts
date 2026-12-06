// What the page tells in a toast (the kit's useToasts; ui-example.html §10): work in the background and its
// end. Losing the station (working while it reconnects, then done on the same toast), a run that ends in
// a fault, and a toolkit installed, updated or removed anywhere (paperboat#258): a station that uses it runs the
// blocks it loaded until it restarts, so the toast offers Restart station or Later. The Console keeps the lines; a
// failure's detail points there.
import { useEffect, useRef } from "react";
import type { Toast } from "@paperboatlab/ui";
import type { EngineState } from "./engine.ts";

type Seen = Pick<EngineState, "connection" | "engine" | "run" | "failed"> & Partial<Pick<EngineState, "toolkits" | "toolkitChange">>;
/** `restart`: the toast offers Restart station and Later. */
export type News = Omit<Toast, "id"> & { about: "station" | "run" | "toolkit"; restart?: boolean };

const FROM: Record<string, string> = { launcher: "the Launcher", terminal: "a terminal", simplicial: "Simplicial" };
// an app (paperboat app open sets PAPERBOAT_FROM to its name) by its name capitalised: julix → Julix
const fromWords = (f: string) => (f.startsWith("tui:") ? "a terminal" : FROM[f] ?? (f ? f[0].toUpperCase() + f.slice(1) : "a terminal"));

/** The news between two states of the engine, if any. */
export function news(was: Seen, now: Seen): News[] {
  const out: News[] = [];
  if (was.connection === "open" && now.connection === "closed") {
    out.push({ about: "station", title: "Lost the station", detail: `${now.engine || "The station"} · reconnecting…`, state: "working" });
  } else if (was.connection !== "open" && now.connection === "open" && was.engine) {
    out.push({ about: "station", title: `Back on ${was.engine}`, state: "done" });  // engine set: it had said hello before
  }
  if (was.run && now.run?.id === was.run.id && was.run.status === "running" && now.run.status === "failed") {
    const why = now.connection !== "open" ? "The station went away mid-run" : now.failed.length ? `${now.failed[0]} failed` : "The station stopped it";
    out.push({ about: "run", title: "The run failed", detail: `${why} · see the Console`, state: "failed" });
  }
  const c = now.toolkitChange;
  if (c && c !== was.toolkitChange) {
    const names = [...c.added, ...c.removed].map((t) => t.name);
    // a toolkit this station imports: what it runs is the old blocks (or none) until it restarts
    const uses = (now.toolkits ?? []).some((t) => t.required && names.includes(t.name));
    const one = c.added[0] ?? c.removed[0];
    const updated = c.added.length > 0 && Boolean(c.package?.was);
    const v = one.version ? ` ${one.version}` : "";
    const title = names.length > 1 ? `${names.length} toolkits changed: ${names.join(", ")}`
      : !c.added.length ? `Toolkit ${one.name} removed` : updated ? `Toolkit ${one.name} updated to${v || " a new version"}` : `Toolkit ${one.name}${v} installed`;
    const station = now.engine ? `the station "${now.engine}"` : "the station";
    const detail = uses ? `${station} runs the old blocks until it restarts` : c.added.length ? "a station that uses it loads it when it starts" : "a station that used it needs it again to start";
    out.push({ about: "toolkit", title, detail: `${detail} · from ${fromWords(c.from)}`, state: uses ? "warning" : "done", ...(uses ? { restart: true } : {}) });
  }
  return out;
}

/** Shows the engine's news as toasts; the station's loss and its return are one toast. */
export function useNews(state: EngineState, show: (t: Omit<Toast, "id"> & { id?: number }) => number, restart?: () => void) {
  const was = useRef<Seen>(state);
  const lost = useRef<number | undefined>(undefined);
  useEffect(() => {
    for (const { about, restart: offer, ...t } of news(was.current, state)) {
      if (about === "toolkit") {
        show({ ...t, ...(offer && restart ? { actions: [{ label: "Restart station", primary: true, run: restart }, { label: "Later", run: () => {} }] } : {}) });
        continue;
      }
      if (about === "run") { show(t); continue; }
      const id = show({ ...t, id: lost.current });
      lost.current = t.state === "working" ? id : undefined;
    }
    was.current = state;
  }, [state, show, restart]);
}
