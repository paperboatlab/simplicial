// Save results… (simplicial#466, the results format's stage 11): what the dialog offers and what it asks for. Paperboat's
// results service writes the file (paperboat's docs/pbr/api.md 2.4) from the run's results as they were kept, every
// sample, nothing thinned (results_sink.cpp); the page only says which monitors, which time and whether the flow's
// variables and the station's props go with them.
import { PbrServiceError, type PbrClient } from "@paperboatlab/ui/pbr";
import type { RunState } from "./engine.ts";
import { type MessageId, say, type Values } from "./messages.ts";

/** What the dialog chose. `monitors`: null for every monitor; `range`: null for the whole run. */
export type ResultsChoice = {
  path: string;
  monitors: readonly string[] | null;
  range: readonly [number, number] | null;
  parameters: boolean;
};

/** A run's results among those Simplicial keeps (run.finished.results). */
export type KeptRun = Pick<NonNullable<RunState["results"]>, "spool" | "run">;

/** A refusal with its message's id, as hubs.ts has the engine's. */
const refused = (id: MessageId, values?: Values): Error & { msg: string } =>
  Object.assign(new Error(say(id, values).title), { msg: id });

type Kept = ReturnType<PbrClient["open"]>;
type KeptSignal = Awaited<ReturnType<Kept["signals"]>>["signals"][number];

/** Whether one of `signals` has a sample in the range: a value beside the time in a row. A row alone is none: a table
 *  that another monitor, left out, is on has that one's rows, these cells in them empty. */
async function anySample(run: Kept, signals: readonly KeptSignal[], [from, to]: readonly [number, number]) {
  for (const table of new Set(signals.map((s) => s.table))) {
    const columns = (text: boolean) =>
      signals.filter((s) => s.table === table && (s.type === "text") === text).flatMap((s) => s.columns);
    const numbers = columns(false),
      words = columns(true);
    if (numbers.length)
      for await (const { rows, columns: read } of run.rows({ table, columns: numbers, from, to }))
        if (rows && read.some((c) => c.id !== "t" && (!c.missing || c.missing.includes(0)))) return true;
    if (words.length) {
      const csv = await run.csv({ table, columns: words, from, to }); // a header, then t,"a word",…: a missing cell is empty
      if (/\n[^,\n]*,+[^,\n]/.test(csv)) return true;
    }
  }
  return false;
}

/** Writes the run's results at `path` in the folder or hub that is open; a file already there only with `replace`. What
 *  can't be done is thrown in the page's words, with its message's id where it is one of the catalogue's. */
export async function writeResults(service: PbrClient, run: KeptRun, c: ResultsChoice, replace = false) {
  const kept = service.spool(run.spool).open(run.run);
  const range = c.range && roundRange(c.range);
  try {
    let signals: KeptSignal[] | undefined;
    if (c.monitors || range) {
      signals = (await kept.signals()).signals;
      if (c.monitors) signals = signals.filter((s) => c.monitors!.some((m) => s.id === m || s.id.startsWith(`${m}.`)));
      if (range && !(await anySample(kept, signals, range)))
        throw refused("simplicial.msg.results-no-samples", { from: `${range[0]}`, to: `${range[1]}` });
    }
    const body = {
      app: "simplicial",
      ...(typeof __VERSION__ === "string" ? { app_version: __VERSION__ } : {}),
      source: { spool: run.spool, run: run.run },
      to: { path: c.path, over: replace },
      ...(c.monitors ? { signals: signals!.map((s) => s.id) } : {}),
      ...(range ? { range } : {}),
      ...(c.parameters ? {} : { drop_parameters: ["variable", "prop"] }),
    };
    await service.subset(body);
  } catch (e) {
    if (!(e instanceof PbrServiceError)) throw e;
    if (e.reason === "missing") throw refused("simplicial.msg.results-gone");
    if ((e.reason as string) === "exists") throw refused("simplicial.msg.results-exists", { name: c.path });
    if (e.status === 502)
      throw new Error("Paperboat's results service doesn't answer: start or update Paperboat, then save again");
    // what the disk said is of the file: "runs/motor.pbr: this folder is read-only"
    throw new Error(e.message.startsWith(`${c.path}: `) ? `Couldn't save ${e.message}` : e.message);
  }
}

/** The digits a range is said and saved to: two past its length's first (0.8 s long: three). */
const rangeDigits = ([a, b]: readonly [number, number]) =>
  Math.max(0, Math.min(6, Math.ceil(-Math.log10(Math.max(b - a, 1e-9))) + 2));

/** A time range as the dialog says it and the file keeps it, never narrower than what is shown: the start rounded down,
 *  the stop up, to `rangeDigits`, a tiny excess ignored. The plot's own ends carry the scale's noise (0.4 as
 *  0.3999999999999999), which a file's start and stop must not. */
export function roundRange(range: readonly [number, number]): readonly [number, number] {
  const k = 10 ** rangeDigits(range);
  if ((range[1] - range[0]) * k < 10) return range; // too short for its digits (capped at six): it stays as it is
  const noise = 1e-6; // of a unit in the last digit
  return [Math.floor(range[0] * k + noise) / k, Math.ceil(range[1] * k - noise) / k];
}

/** Why nothing can be saved before the first run: the search offers Run right under it. */
export const RUN_FIRST = "Run the flow first";

/** Why Save results… can't run now, in the page's words; "" when it can. */
export function whyNoResults(
  run: RunState | null,
  opts: { running: boolean; root: boolean; readOnly: string },
): string {
  if (opts.running) return "A run is in progress: save its results when it ends";
  if (!run) return RUN_FIRST;
  if (!run.results) return "This run's results weren't kept";
  if (!run.results.run) return "Update Paperboat to save the results of this station's runs"; // its host is an earlier one
  if (opts.readOnly) return opts.readOnly;
  if (!opts.root) return "Open a folder or hub to save into";
  return "";
}

/** The name it offers: runs/<the flow's name>.pbr, or runs/results.pbr for a flow not saved yet. */
export function resultsName(flowPath: string | null | undefined): string {
  const name = (flowPath ?? "").slice((flowPath ?? "").lastIndexOf("/") + 1).replace(/\.psf$/i, "");
  return `runs/${name || "results"}.pbr`;
}

/** The longest a file or folder name is on the disks the engine writes to, in bytes. */
const MAX_NAME = 255;

/** A name it takes: a path in the hub or folder (no `..`, not absolute), ending in .pbr. "" when it is fine. */
export function nameProblem(path: string): string {
  const p = path.trim();
  if (!p) return "Give it a name";
  // the engine takes `.pbr` only as it is written (a `.PBR` passed here and was refused there, #574)
  if (!/\.pbr$/.test(p)) return "A results file's name ends in .pbr";
  if (p.includes("\\")) return "Folders are named with /";
  if (p.startsWith("/") || /^[a-z]:/i.test(p) || p.split("/").some((part) => part === ".." || part === ""))
    return "A path in this folder or hub";
  if (p.split("/").some((part) => part.startsWith("."))) return "Not a hidden name";
  // a folder the engine keeps out of a hub or folder's files, whatever case a disk folds to
  if (p.split("/").some((part) => part.toLowerCase() === "node_modules")) return "Not in a node_modules folder";
  // a name of a disk is at most 255 bytes (what a letter takes in UTF-8 counts)
  if (p.split("/").some((part) => new TextEncoder().encode(part).length > MAX_NAME))
    return "Names have at most 255 bytes";
  return "";
}

const many = (n: number, one: string, more = `${one}s`) => `${n} ${n === 1 ? one : more}`;

/** "3 · 6 signals · 2 rates": the monitors, and what the engine kept of them. */
export function everyText(monitors: number, results: RunState["results"]): string {
  return [String(monitors), ...(results ? [many(results.signals, "signal"), many(results.tables, "rate")] : [])].join(
    " · ",
  );
}

/** "0.8 – 1.6 s": a time range as the dialog says it. */
export function rangeText(range: readonly [number, number]): string {
  const [a, b] = roundRange(range);
  return `${a} – ${b} s`;
}

/** What the file carries beside the samples, in a line: "the flow as it ran, RK45 · dt 0.01 s settings, Simplicial
 *  0.6.0, the run's time", and the board a run on one was computed by. The flow goes in as the run was given it (a flow
 *  in the page has no file to hash), so no hash is claimed. */
export function carriesText(fidelity: string, version: string, board?: string): string {
  return [
    "the flow as it ran",
    fidelity && `${fidelity} settings`,
    board && `run on the ${board}`,
    `Simplicial ${version}`,
    "the run's time",
  ]
    .filter(Boolean)
    .join(", ");
}

/** What the toast says it holds: "every monitor, the whole run", "2 monitors, 0.8 – 1.6 s". */
export function savedText(c: ResultsChoice): string {
  return [
    c.monitors ? many(c.monitors.length, "monitor") : "every monitor",
    c.range ? rangeText(c.range) : "the whole run",
  ].join(", ");
}
