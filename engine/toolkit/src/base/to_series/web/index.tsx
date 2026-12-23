// The To series block's tile: the kit's Display with the series' name, its last value and how many samples are kept
// (series.state). A compact tile's caption is one short line, so it says only the name and the count. The page bundles
// this file and calls register(host).
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";
import { DisplayInstrument } from "@paperboatlab/ui/plot";

function ToSeries({ name, latest, params, state, size, inputs, sources }: InstrumentProps) {
  const series = state.series[name];
  const unit = typeof params?.unit === "string" && params.unit ? params.unit : sources[inputs[0] ?? "u"]?.unit;
  const called = series?.name ?? (typeof params?.name === "string" && params.name ? params.name : name);
  // Replaying, the value at the playhead; live, the last one the block took
  const value = state.replay?.active ? latest : (series?.v ?? latest);
  return (
    <DisplayInstrument
      name={called}
      detail={series ? `${series.kept.toLocaleString("en").replaceAll(",", " ")} samples` : "to series"}
      unit={unit}
      latest={value}
      idle={value === undefined}
      size={size}
    />
  );
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("series", ToSeries, { size: "compact", order: 0 });
}
