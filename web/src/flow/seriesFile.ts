// What a From series block shows of its file (simplicial#549): its signals, the columns a signal's elements are named by,
// and the sketch of its shape on the block's plate, as Paperboat's results service gives them of the folder that is open
// (/__paperboat/pbr/, simplicial#542). A run reads the file itself.
import type { IconDef, Pt } from "@paperboatlab/ui/canvas";
import { PbrServiceError } from "@paperboatlab/ui/pbr";
import { openResults, type RemoteResults, type ResultsSignal, type ResultsThin } from "@paperboatlab/ui/results";
import { useEffect, useState } from "react";
import { resultsService, type Root } from "../hubs.ts";

/** Where the flow that is open is saved: its hub or folder, its path there, and whether that hub or folder is the one the
 *  window has open, the only one whose results files the page reads. */
export type FlowPlace = { root: Root; path: string; open: boolean };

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

/** The shape of a signal's first three elements, as the service thins them for the plate's few pixels. */
export async function sketchOf(results: RemoteResults, signal: ResultsSignal): Promise<ResultsThin[]> {
  const table = results.tables.find((t) => t.signals.some((s) => s.id === signal.id));
  if (!table || signal.type === "text") return [];
  const columns = signal.columns.slice(0, 3);
  const thinned = await results.thin(table.id, { buckets: 8, columns });
  return columns.map((c) => thinned[c]);
}

const grid = (v: number) => Math.round(v / 5) * 5;

/** The plate's glyph: the series' shape over the time axis, a line per element (its first three), stairs when held. */
export function seriesIcon(lines: readonly ResultsThin[], hold: boolean): IconDef | undefined {
  const all = lines.flatMap((l) => [...l.v]).filter(Number.isFinite);
  if (!all.length) return undefined;
  const low = Math.min(...all),
    high = Math.max(...all);
  const times = lines.flatMap((l) => [...l.t]);
  const from = Math.min(...times),
    over = Math.max(...times) - from || 1;
  const y = (v: number) => grid(high > low ? 70 - (50 * (v - low)) / (high - low) : 45);
  return {
    w: 1,
    h: 1,
    g: [
      { t: "line", p: [[10, 80] as Pt, [90, 80] as Pt], stroke: "muted" },
      ...lines
        .filter((l) => l.v.length > 1)
        .map((line, i) => {
          const points: Pt[] = [];
          const add = (x: number, at: number) => {
            const last = points[points.length - 1];
            if (last?.[0] !== x || last[1] !== at) points.push([x, at]);
          };
          line.v.forEach((v, j) => {
            if (!Number.isFinite(v)) return;
            const x = grid(10 + (80 * (line.t[j] - from)) / over);
            if (hold && points.length) add(x, points[points.length - 1][1]);
            add(x, y(v));
          });
          return { t: "line" as const, p: points, stroke: i === 0 ? ("ink" as const) : ("muted" as const) };
        }),
    ],
  };
}

// The files read, by root and path: a plate and a card of one file read it once
const reads = new Map<string, Promise<RemoteResults>>();
export type ReadFile = { results?: RemoteResults; why?: string; loading: boolean };

/** Why a file isn't shown: the service's own words, or that there is no service to ask. */
const whyNot = (e: unknown) =>
  e instanceof PbrServiceError && e.status === 502
    ? "Paperboat's results service doesn't answer: start or update Paperboat to see the file here"
    : e instanceof Error
      ? e.message
      : String(e);

/** The file a From series names, read for the page: nothing while there is no saved flow or no file, `why` when it
 *  can't be shown. `again` reads it anew (a card, as it opens: the file may have been written since). */
export function useSeriesFile(place: FlowPlace | null, file: string | undefined, again = false): ReadFile {
  const path = place?.open && file ? inRoot(place.path, file) : null;
  const key = place && path !== null ? JSON.stringify([place.root, path]) : null;
  const [read, setRead] = useState<ReadFile & { key: string | null }>({ key: null, loading: false });
  useEffect(() => {
    if (!place || path === null || key === null) return;
    let gone = false;
    if (again) reads.delete(key);
    let one = reads.get(key);
    if (!one) {
      one = openResults(path, { client: resultsService });
      reads.set(key, one);
      one.catch(() => reads.delete(key));
    }
    setRead({ key, loading: true });
    one.then(
      (results) => gone || setRead({ key, results, loading: false }),
      (e: unknown) => gone || setRead({ key, why: whyNot(e), loading: false }),
    );
    return () => {
      gone = true;
    };
  }, [key, again]);
  if (!file) return { loading: false };
  if (!place) return { loading: false, why: "Save the flow to see its file here" };
  if (!place.open) return { loading: false, why: "Open this flow's folder to see its file here" };
  if (path === null) return { loading: false, why: "Outside this hub or folder: the run reads it, the page does not" };
  return read.key === key ? read : { loading: true };
}

/** The plate's glyph of a From series: its signal's shape, once its file is read; undefined before then. */
export function useSeriesGlyph(results: RemoteResults | undefined, signal: string): IconDef | undefined {
  const [drawn, setDrawn] = useState<{ results: RemoteResults; signal: string; icon: IconDef | undefined }>();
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
