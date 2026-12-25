// The run notch's words and its key visual (RunNotch.tsx; the kit's Notch and NotchKey, simplicial#204), from the run's
// state: no React, so tested on its own.
import { formatNumber, type NotchOwner, type NotchPeek } from "@paperboatlab/ui";
import { nameOf, type RunState } from "./engine.ts";
import type { ReplayState } from "./replay.ts";
import { ENGINE, SOLVERS, solverOf } from "./runSettings.ts";
import type { Graph, Person, RunSettings, Variables } from "./protocol.ts";

const f1 = (v: number) => v.toFixed(1);
const part = (v: number) => Math.min(1, Math.max(0, v));

/** A person's disc on a run's line or key. `person`: who this connection is (hello.person). Another window of your own
 *  says so, as you. */
function disc(who: Person, person: string | undefined, run: string, lost = false): NotchOwner {
  const mine = who.person === person;
  const name = who.name ?? (mine ? "You" : nameOf(who));
  return {
    name,
    ...(who.color ? { color: who.color } : {}),
    ...(lost ? { state: "lost" as const } : {}),
    label: mine ? run : `${name}'s run`,
  };
}

/** Whose run it is, when this window didn't start it: their disc rides its line. */
export function ownerOf(run: RunState | null, person: string | undefined): NotchOwner | undefined {
  if (!run?.by) return undefined;
  const lost = run.stopsAt !== undefined || !!run.abandoned;
  return disc(run.by, person, "Your run in another window", lost);
}

/** Whose run a waiting one comes after. */
export function aheadOf(run: RunState | null, person: string | undefined): NotchOwner | undefined {
  return run?.status === "running" && run.waiting && run.after ? disc(run.after, person, "Your run") : undefined;
}

/** How long a run goes on whose starter is gone, in whole seconds; undefined while they are there. */
export function stopsIn(run: RunState | null, now: number): number | undefined {
  if (run?.status !== "running" || run.stopsAt === undefined) return undefined;
  return Math.max(0, Math.ceil((run.stopsAt - now) / 1000));
}

/** What a run takes from a flow and its variables, to tell when an edit is only for the next run: places and wire
 *  bends don't count, nor a tunable variable's value, which reaches the run that goes. */
export function runTakes(graph: Graph, variables: Variables): string {
  return JSON.stringify([
    graph.flow,
    graph.nodes.map(({ pos: _pos, ports: _ports, rotation: _rotation, mirror: _mirror, ...node }) => node),
    graph.edges.map(({ points: _points, ...edge }) => edge),
    variables.map((v) => (v.tunable ? { ...v, value: undefined } : v)),
  ]);
}

/** Whether the open notch shows a failed run's error in place of its time and line: not while a new run runs, nor while
 *  the failed run replays (up to where it stopped, #289), when the playhead and the line take its place. */
export function failureShown(run: RunState | null, running: boolean, replay: ReplayState | null): boolean {
  return !running && run?.status === "failed" && !replay?.active;
}

/**
 * The run as the notch shows it at rest: none yet, ▶ Run; running, a ring and the grabber fill with its progress
 * (a run until cancelled has no end: the ring is full, no grabber), with its time; a replay, ▶ and the playhead;
 * done, ✓ and its length; failed, ⚠ in red; cancelled, ■ where it stopped. `duration`: the run's length, 0 until cancelled;
 * `end`: where its results end, when it has any (a Stop block can end it before its length).
 * A run of somebody else's leads with their disc; one that waits says after whose; one whose starter is gone, in how
 * long it stops.
 */
export function peekOf(
  run: RunState | null,
  duration: number,
  replay: ReplayState | null,
  person?: string,
  now = Date.now(),
  end?: number,
): NotchPeek {
  const ahead = aheadOf(run, person);
  // the disc follows the word (app.css orders it)
  if (ahead) return { ring: 0, tone: "accent", text: "after", owner: ahead };
  const owner = ownerOf(run, person);
  const shown = stateOf(run, duration, replay, end);
  const left = stopsIn(run, now);
  return {
    ...shown,
    ...(left === undefined ? {} : { text: `in ${left}`, unit: "s" }),
    ...(owner ? { owner } : {}),
  };
}

function stateOf(run: RunState | null, duration: number, replay: ReplayState | null, end?: number): NotchPeek {
  if (!run) return { icon: "play", progress: 0, tone: "accent", text: "Run" };
  const at = end ?? run.simTime ?? run.progress * duration;
  if (run.status === "running")
    return duration > 0
      ? {
          ring: part(run.progress),
          progress: part(run.progress),
          tone: "accent",
          text: f1(run.progress * duration),
          unit: "s",
        }
      : { ring: 1, progress: null, tone: "accent", text: f1(at), unit: "s" };
  if (replay)
    return {
      icon: replay.playing ? "debug-pause" : "play",
      progress: replay.to > replay.from ? part((replay.time - replay.from) / (replay.to - replay.from)) : 1,
      tone: "accent",
      text: f1(replay.time),
      unit: "s",
    };
  if (run.status === "failed") return { icon: "error", progress: part(run.progress), tone: "danger", text: "failed" };
  if (run.status === "cancelled")
    return { icon: "debug-stop", progress: part(run.progress), tone: "accent", text: f1(at), unit: "s" };
  return { icon: "check", progress: 1, tone: "accent", text: f1(end ?? (duration > 0 ? duration : at)), unit: "s" };
}

/** The run's fidelity in a few words, beside the player (Run settings opens from it): "RK45 · dt 0.01 s". The step is
 *  rounded as the app's other numbers are (the kit's formatNumber): a 60 Hz station's 1/60 s reads "dt 0.01667 s". */
export function fidelity(value: RunSettings, defaults: RunSettings): string {
  const solver = SOLVERS.find(([s]) => s === solverOf(value, defaults))?.[1] ?? "";
  return [solver, `dt ${formatNumber(value.dt ?? defaults.dt ?? ENGINE.dt)} s`].filter(Boolean).join(" · ");
}
