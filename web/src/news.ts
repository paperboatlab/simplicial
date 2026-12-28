// What the page tells in a toast (the kit's useToasts; ui-example.html §10): work in the background and its
// end. Losing the station (working while it reconnects, then done on the same toast), a run that ends in
// a fault, and a toolkit installed, updated or removed anywhere (paperboat#258): a station that uses it runs the
// blocks it loaded until it restarts, so the toast offers Restart station or Later (in a shared hub only the host can, and
// the toast says who); one it needs that was removed is
// said missing, with no Restart (it couldn't start without it). A package's subsystems are no toolkit: no station
// loads them, they come to the block library. The Console keeps the lines; a
// failure's detail points there.
import { useEffect, useRef } from "react";
import type { Toast, ToastNews } from "@paperboatlab/ui";
import { engineSaid, toast } from "./docs.ts";
import { everyRun, goingRun, nameOf, someoneElses, type EngineState, type FlowRun } from "./engine.ts";
import { RESTART_LABEL } from "./menus.ts";
import type { ToolkitChange } from "./protocol.ts";
import { named } from "./stationLink.ts";

type Seen = Pick<EngineState, "connection" | "engine" | "run" | "failed"> &
  Partial<Pick<EngineState, "toolkits" | "toolkitChange" | "logs" | "others" | "person">>;
/** The words are the catalogue's (messages.ts). `restart`: the toast offers Restart station and Later. */
export type News = ToastNews & { about: "station" | "run" | "toolkit" | "engine"; restart?: boolean };

const FROM: Record<string, string> = { launcher: "the Launcher", terminal: "the terminal", simplicial: "Simplicial" };
// an app (paperboat app open sets PAPERBOAT_FROM to its name) by its name capitalised: julix → Julix
const fromWords = (f: string) =>
  f.startsWith("tui:") ? "the terminal" : (FROM[f] ?? (f ? f[0].toUpperCase() + f.slice(1) : "the terminal"));

/** What a run's end is news of, if anything. A run of another person's that the lost station took with it says
 *  nothing: it may go on, and is said again when the station is back. */
function ended(run: NonNullable<FlowRun["run"]>, of: { failed: string[] }, now: Seen): ToastNews | undefined {
  const theirs = someoneElses(run, now.person) ? nameOf(run.by!) : undefined;
  const lost = run.cut || now.connection !== "open";
  if (run.status === "failed") {
    const why = lost
      ? "The station went away mid-run"
      : of.failed.length
        ? `${of.failed[0]} failed`
        : "The station stopped it";
    // a value that is no finite number has words of its own, with what to do about it
    if (!theirs && !lost && run.unbounded) {
      const { msg, ...where } = run.unbounded;
      return toast(msg, where);
    }
    if (!theirs) return toast("simplicial.msg.run-failed", { why });
    return lost ? undefined : toast("simplicial.msg.others-run-failed", { who: theirs, why });
  }
  if (theirs) return run.abandoned ? toast("simplicial.msg.others-run-disconnected", { who: theirs }) : undefined;
  if (run.stoppedBy && run.stoppedBy.person !== now.person)
    return toast("simplicial.msg.your-run-stopped", { who: nameOf(run.stoppedBy) });
  return undefined;
}

type Change = NonNullable<EngineState["toolkitChange"]>;
const isToolkit = (t: ToolkitChange) => t.kind !== "subsystem-library";

/** A toolkit installed, updated or removed: what that means for this station, and whether it may restart now. */
function toolkitNews(c: Change, now: Seen, restarts: boolean): News {
  const names = [...c.added, ...c.removed].map((t) => t.name);
  // a toolkit this station imports: what it runs is the old blocks (or none) until it restarts
  const uses = (now.toolkits ?? []).some((t) => t.required && names.includes(t.name));
  const one = c.added[0] ?? c.removed[0];
  const updated = c.added.length > 0 && Boolean(c.package?.was);
  const v = one.version ? ` ${one.version}` : "";
  const station = now.engine ? `the station "${now.engine}"` : "the station";
  // a toolkit the station needs that went (and didn't come back at another version): a restart would fail on it
  const missing = (now.toolkits ?? [])
    .filter((t) => t.required && c.removed.some((r) => r.name === t.name) && !c.added.some((a) => a.name === t.name))
    .map((t) => t.name);
  // the station takes it and starts again by itself (the engine's restart_for): what a person waits for is the blocks
  const itself = c.restart ? `its blocks come ${c.restart === "after-runs" ? "when the run ends" : "in a moment"}` : "";
  const detail = itself
    ? itself
    : missing.length
      ? `${station} needs ${missing.join(", ")} to start again; it keeps the blocks it loaded until then`
      : uses
        ? `${station} runs the old blocks until ${restarts ? "it restarts" : "the host restarts it"}`
        : c.added.length
          ? "a station that uses it loads it when it starts"
          : "a station that used it needs it again to start";
  const offer = !itself && restarts && uses && !missing.length;
  const said = { what: detail, from: fromWords(c.from) };
  const t =
    names.length > 1
      ? toast("simplicial.msg.toolkits-changed", { count: names.length, names: names.join(", "), ...said })
      : !c.added.length
        ? toast("simplicial.msg.toolkit-removed", { name: one.name, ...said })
        : updated
          ? toast("simplicial.msg.toolkit-updated", { name: one.name, version: v || " a new version", ...said })
          : toast("simplicial.msg.toolkit-installed", { name: one.name, version: v, ...said });
  return { about: "toolkit", ...t, state: uses && !itself ? "warning" : "done", ...(offer ? { restart: true } : {}) };
}

/** The subsystems of a package installed, updated or removed, but for those whose package brought a toolkit too
 *  (`toolkits`). No station loads them: the block library has them, and a flow has its own copy. */
function subsystemNews(c: Change, toolkits: string[]): News | undefined {
  const theirs = (t: ToolkitChange) => !isToolkit(t) && !toolkits.includes(t.name);
  const added = c.added.filter(theirs),
    removed = c.removed.filter((t) => theirs(t) && !added.some((a) => a.name === t.name));
  const all = [...added, ...removed];
  if (!all.length) return undefined;
  const done = removed.length ? (added.length ? "changed" : "removed") : c.package?.was ? "updated" : "installed";
  const to = done === "updated" && all.length === 1 && all[0].version ? ` to ${all[0].version}` : "";
  return {
    about: "toolkit",
    ...toast("simplicial.msg.subsystems-changed", {
      packages: all.map((t) => (done === "installed" ? named(t) : t.name)).join(", "),
      change: done + to,
      what: added.length ? "in the block library, under Subsystems" : "a flow that has one keeps its copy",
      from: fromWords(c.from),
    }),
    state: "done",
  };
}

/** The news between two states of the engine, if any. `restarts`: this page may restart the station (not in a shared
 *  hub). */
export function news(was: Seen, now: Seen, restarts = true): News[] {
  const out: News[] = [];
  if (was.connection === "open" && now.connection === "closed") {
    out.push({
      about: "station",
      ...toast("simplicial.msg.station-lost", { station: now.engine || "The station" }),
      state: "working",
    });
  } else if (was.connection !== "open" && now.connection === "open" && was.engine) {
    out.push({ about: "station", ...toast("simplicial.msg.station-back", { station: was.engine }) }); // engine set: it had said hello before
  }
  // each run that ended since `was`, whether its flow is on the canvas or kept aside (another flow opened meanwhile):
  // one drawn running there, or one whose start and end both came in before the page drew it (a busy window). One
  // that was over when this page came to its flow (`past`) is no news, nor is a saved run opened: no station said it
  // ended.
  const drawn = everyRun(was);
  for (const later of everyRun(now)) {
    const run = later.run;
    if (!run || run.status === "running" || run.past) continue;
    const before = drawn.find((r) => r.run?.id === run.id)?.run;
    if (before ? before.status !== "running" : !run.finished) continue;
    const said = ended(run, later, now);
    if (said) out.push({ about: "run", ...said });
  }
  const changed = now.toolkitChange;
  if (changed && changed !== was.toolkitChange) {
    const c = { ...changed, added: changed.added.filter(isToolkit), removed: changed.removed.filter(isToolkit) };
    const names = [...c.added, ...c.removed].map((t) => t.name);
    // a package that brings both is told by its toolkit
    const subsystems = subsystemNews(changed, names);
    if (subsystems) out.push(subsystems);
    if (names.length) out.push(toolkitNews(c, now, restarts));
  }
  // an error the engine sent with its message's id (session.cpp): a toast with Learn more; while a run runs, the
  // run's own toast says it failed, and the Console has the line
  const logs = now.logs ?? [],
    before = was.logs ?? [];
  if (logs !== before && !goingRun(now) && !goingRun(was)) {
    // of the lines since, not only the last one: a restart's "connection lost" may have come right after it
    // (a value that is no finite number is the run's news, told above)
    const told = ["simplicial.msg.not-finite", "simplicial.msg.not-a-number"];
    const last = logs.findLast((l) => l.level === "error" && l.msg && !told.includes(l.msg) && !before.includes(l));
    if (last?.msg) out.push({ about: "engine", ...engineSaid(last.msg, last.text) });
  }
  return out;
}

/** Notices as they stand while the station can't be restarted (`why`, "" when it can). A key on a toast can't be greyed,
 *  so Restart station leaves theirs and their words say why, until it can be. */
export const restartWaits = <T extends Pick<Toast, "actions" | "detail">>(notices: T[], why: string): T[] =>
  why
    ? notices.map((n) =>
        n.actions?.some((a) => a.label === RESTART_LABEL)
          ? {
              ...n,
              detail: [n.detail, why].filter(Boolean).join(" · "),
              actions: n.actions.filter((a) => a.label !== RESTART_LABEL),
            }
          : n,
      )
    : notices;

/** Shows the engine's news as toasts; the station's loss and its return are one toast. */
export function useNews(
  state: EngineState,
  show: (t: Omit<Toast, "id"> & { id?: number }) => number,
  restart?: () => void,
) {
  const was = useRef<Seen>(state);
  const lost = useRef<number | undefined>(undefined);
  useEffect(() => {
    for (const { about, restart: offer, ...t } of news(was.current, state, Boolean(restart))) {
      if (about === "toolkit") {
        show({
          ...t,
          ...(offer && restart
            ? {
                actions: [
                  { label: RESTART_LABEL, primary: true, run: restart },
                  { label: "Later", run: () => {} },
                ],
              }
            : {}),
        });
        continue;
      }
      if (about === "run" || about === "engine") {
        show(t);
        continue;
      }
      const id = show({ ...t, id: lost.current });
      lost.current = t.state === "working" ? id : undefined;
    }
    was.current = state;
  }, [state, show, restart]);
}
