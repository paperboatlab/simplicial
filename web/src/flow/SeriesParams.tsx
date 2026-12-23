// From series' card (simplicial#550): its file, the signal picked from it (which names the columns its ports come
// from) with a small picture of it, then its other params.
import { Key, Segmented } from "@paperboatlab/ui";
import { ResultsPlot, SignalPicker } from "@paperboatlab/ui/plot";
import type { ResultsSignal } from "@paperboatlab/ui/results";
import type { ReactNode } from "react";
import type { ParamDef, ParamValue } from "../protocol.ts";
import { columnsOf, type FlowPlace, useSeriesFile } from "./seriesFile.ts";

export function SeriesParams({
  defs,
  params,
  place,
  file,
  disabled,
  set,
  row,
}: {
  defs: ParamDef[];
  params: Record<string, ParamValue>;
  place: FlowPlace | null;
  /** The file's name as the run reads it (a bound one: its variable's value). */
  file: string | undefined;
  disabled: boolean;
  set: (patch: Record<string, ParamValue>) => void;
  /** A param's row, as every block's card draws it. */
  row: (def: ParamDef) => ReactNode;
}) {
  const read = useSeriesFile(place, file, true);
  const signal = String(params.signal ?? "");
  const picked = read.results?.signal(signal);
  const pick = (s: ResultsSignal) => set({ signal: s.id, columns: columnsOf(s), unit: s.unit ?? "" });
  const changed = picked && columnsOf(picked) !== String(params.columns ?? "");
  // the file's columns and unit: the pick's, typed by hand only when the file can't be shown
  const hidden = read.results ? ["form", "file", "signal", "columns", "unit"] : ["form", "file"];
  return (
    <>
      <div className="series-file nodrag">
        <Segmented
          label="Ports"
          size="sm"
          disabled={disabled}
          options={[
            { value: "port", label: "One port" },
            { value: "columns", label: "A port per column" },
          ]}
          value={params.form === "columns" ? "columns" : "port"}
          onChange={(form) => set({ form })}
        />
      </div>
      <div className="series-row">{defs.filter((d) => d.id === "file").map(row)}</div>
      {(read.loading || read.why || read.results) && (
        <div className="series-file nodrag nowheel">
          {read.loading && <p className="series-note">Reading the file…</p>}
          {read.why && <p className="series-note">{read.why}</p>}
          {read.results && !disabled && <SignalPicker results={read.results} value={signal} onPick={pick} />}
          {/* a locked card has no picker: the signal's name stays */}
          {disabled && picked && <p className="series-signal">{picked.name ?? picked.id}</p>}
          {read.results && signal && !picked && (
            <p className="series-note warn">No signal {signal} in this file: pick one.</p>
          )}
          {changed && (
            <p className="series-note warn">
              The file's columns changed.{" "}
              <Key size="sm" disabled={disabled} onClick={() => pick(picked)}>
                Pick again
              </Key>
            </p>
          )}
          {/* a plot takes its view once, as it mounts: one of its own for each signal */}
          {read.results && picked && (
            <ResultsPlot key={picked.id} results={[read.results]} view={{ signals: [picked.id] }} small />
          )}
        </div>
      )}
      {defs.filter((d) => !hidden.includes(d.id)).map(row)}
    </>
  );
}
