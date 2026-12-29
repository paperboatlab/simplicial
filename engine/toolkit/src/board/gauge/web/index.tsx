// The gauge block's instrument: the kit's Gauge, with the wired output's name and unit. The page bundles this file and
// calls register(host).
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";
import { GaugeInstrument } from "@paperboatlab/ui/plot";
import { number, unworked } from "../../web/settings.ts";
import { Unworked } from "../../web/unworked.tsx";

function Gauge({ name, latest, idle, state, params, inputs, sources }: InstrumentProps) {
  const source = sources[inputs[0] ?? "in"];
  const read = (id: string) => number(params?.[id], state);
  if (["from", "to", "full_turn"].some((id) => unworked(params?.[id], state)))
    return <Unworked name={name} detail={source?.label ?? "gauge"} />;
  return (
    <GaugeInstrument
      name={name}
      detail={source?.label}
      unit={source?.unit}
      latest={typeof latest === "number" ? latest : undefined}
      idle={idle}
      from={read("from") ?? 0}
      to={read("to") ?? 10}
      redFrom={read("red_from")}
      fullTurn={!!read("full_turn")}
    />
  );
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("gauge", Gauge, { size: "large", order: 0 });
}
