// What a From series block shows of its file (simplicial#549): the file read over the route the page serves files by
// today (/__paperboat/hub/preview, which gives a shared hub's person what it may read), its signals, the columns a
// signal's elements are named by, and the sketch of its shape on the block's plate. A run reads the file itself.
// The page reads the file with the kit's Node library until its server passes requests on to Paperboat's results service
// (simplicial#542): readSeriesFile is the one place that does.
import type { IconDef, Pt } from "@paperboatlab/ui/canvas";
import { readResults } from "@paperboatlab/ui/pbr/node";
import type { Results, ResultsSignal } from "@paperboatlab/ui/results";
import { useEffect, useState } from "react";
import { readPreview, type Root } from "../hubs.ts";

/** Where the flow that is open is saved: its hub or folder, and its path there. */
export type FlowPlace = { root: Root; path: string };

/** The largest file the page reads to show: the preview route gives no more. */
export const SHOWN_BYTES = 20 * 1024 * 1024;

/** `file`, from the folder of the flow at `flowPath`, as a path in the hub or folder the flow is in; null when it is
 *  not in it (an absolute path, or out above its root). */
export function inRoot(flowPath: string, file: string): string | null {
  if (!file || /^([a-zA-Z]:|[/\\])/.test(file)) return null;
  const parts = flowPath.split("/").slice(0, -1);
  for (const part of file.split(/[/\\]/)) {
    if (part === "" || part === ".") continue;
    if (part !== "..") parts.push(part);
    else if (parts.pop() === undefined) return null;
  }
  return parts.join("/");
}

/** The file at `path` in `root`, read: its signals first; a table's samples only when one is asked for. */
export async function readSeriesFile(root: Root, path: string, signal: AbortSignal): Promise<Results> {
  const bytes = await (await readPreview(root, path, signal)).blob();
  if (bytes.size > SHOWN_BYTES) throw new Error("larger than 20 MiB, too large to show here");
  return readResults(bytes);
}

/** The names of a signal's elements as From series' `columns` writes them: "" for a number, "x v a" for a vector,
 *  "a b; c d" for a matrix by its rows. The signal's labels when they are names, else y1, y2… (y1_1 for a matrix's). */
export function columnsOf(s: Pick<ResultsSignal, "shape" | "entry">): string {
  const shape = s.shape ?? [];
  if (!shape.length) return "";
  const n = shape.reduce((a, b) => a * b, 1);
  const given = Array.isArray(s.entry.labels) ? s.entry.labels.filter((l) => typeof l === "string") : [];
  const names =
    given.length === n && new Set(given).size === n && given.every((l) => /^[A-Za-z_]\w*$/.test(l as string))
      ? (given as string[])
      : Array.from({ length: n }, (_, i) =>
          shape.length === 2 ? `y${Math.floor(i / shape[1]) + 1}_${(i % shape[1]) + 1}` : `y${i + 1}`,
        );
  if (shape.length !== 2) return names.join(" ");
  return Array.from({ length: shape[0] }, (_, r) => names.slice(r * shape[1], (r + 1) * shape[1]).join(" ")).join("; ");
}

/** A signal's samples, each element's as far as the sketch needs them: at most `count` points spread over its rows. */
export async function sketchOf(results: Results, signal: ResultsSignal, count = 17): Promise<number[][]> {
  const table = results.tables.find((t) => t.signals.some((s) => s.id === signal.id));
  if (!table) return [];
  const columns = await results.readTable(table.id);
  return signal.columns.slice(0, 3).map((id) => {
    const column = columns[id];
    if (!column || column.type === "text") return [];
    const rows: number[] = [];
    for (let r = 0; r < column.values.length; r++) if (!column.missing?.[r]) rows.push(Number(column.values[r]));
    const n = Math.min(count, rows.length);
    return Array.from({ length: n }, (_, i) => rows[Math.round((i * (rows.length - 1)) / Math.max(1, n - 1))]);
  });
}

const grid = (v: number) => Math.round(v / 5) * 5;

/** The plate's glyph: the series' shape over the time axis, a line per element (its first three), stairs when held. */
export function seriesIcon(lines: number[][], hold: boolean): IconDef | undefined {
  const all = lines.flat().filter(Number.isFinite);
  if (!all.length) return undefined;
  const low = Math.min(...all),
    high = Math.max(...all);
  const y = (v: number) => grid(high > low ? 70 - (50 * (v - low)) / (high - low) : 45);
  return {
    w: 1,
    h: 1,
    g: [
      { t: "line", p: [[10, 80] as Pt, [90, 80] as Pt], stroke: "muted" },
      ...lines
        .filter((l) => l.length > 1)
        .map((line, i) => {
          const points: Pt[] = [];
          line.forEach((v, j) => {
            if (!Number.isFinite(v)) return;
            const x = grid(10 + (80 * j) / (line.length - 1));
            if (hold && points.length) points.push([x, points[points.length - 1][1]]);
            points.push([x, y(v)]);
          });
          return { t: "line" as const, p: points, stroke: i === 0 ? ("ink" as const) : ("muted" as const) };
        }),
    ],
  };
}

// The files read, by root and path: a plate and a card of one file read it once
const reads = new Map<string, Promise<Results>>();
export type ReadFile = { results?: Results; why?: string; loading: boolean };

/** The file a From series names, read for the page: nothing while there is no saved flow or no file, `why` when it
 *  can't be shown. `again` reads it anew (a card, as it opens: the file may have been written since). */
export function useSeriesFile(place: FlowPlace | null, file: string | undefined, again = false): ReadFile {
  const path = place && file ? inRoot(place.path, file) : null;
  const key = place && path !== null ? JSON.stringify([place.root, path]) : null;
  const [read, setRead] = useState<ReadFile & { key: string | null }>({ key: null, loading: false });
  useEffect(() => {
    if (!place || path === null || key === null) return;
    let gone = false;
    if (again) reads.delete(key);
    let one = reads.get(key);
    if (!one) {
      one = readSeriesFile(place.root, path, new AbortController().signal);
      reads.set(key, one);
      one.catch(() => reads.delete(key));
    }
    setRead({ key, loading: true });
    one.then(
      (results) => gone || setRead({ key, results, loading: false }),
      (e: unknown) => gone || setRead({ key, why: e instanceof Error ? e.message : String(e), loading: false }),
    );
    return () => {
      gone = true;
    };
  }, [key, again]);
  if (!file) return { loading: false };
  if (!place) return { loading: false, why: "Save the flow to see its file here" };
  if (path === null) return { loading: false, why: "Outside this hub or folder: the run reads it, the page does not" };
  return read.key === key ? read : { loading: true };
}

/** The plate's glyph of a From series: its signal's shape, once its file is read; undefined before then. */
export function useSeriesGlyph(results: Results | undefined, signal: string): IconDef | undefined {
  const [drawn, setDrawn] = useState<{ results: Results; signal: string; icon: IconDef | undefined }>();
  useEffect(() => {
    const picked = results?.signal(signal);
    if (!results || !picked) return;
    let gone = false;
    sketchOf(results, picked).then(
      (lines) => {
        const hold = picked.interpolation === "hold" || picked.interpolation === "zoh";
        if (!gone) setDrawn({ results, signal, icon: seriesIcon(lines, hold) });
      },
      () => {}, // a table that can't be read: the block's own icon stays
    );
    return () => {
      gone = true;
    };
  }, [results, signal]);
  return drawn && drawn.results === results && drawn.signal === signal ? drawn.icon : undefined;
}
