// The level block's instrument: the kit's Level, with the wired output's name and unit. The page bundles this file and
// calls register(host).
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";
import { LevelInstrument } from "@paperboatlab/ui/plot";
import { number, unworked } from "../../web/settings.ts";
import { Unworked } from "../../web/unworked.tsx";

function Level({ name, latest, idle, state, params, inputs, sources }: InstrumentProps) {
  const source = sources[inputs[0] ?? "in"];
  const read = (id: string) => number(params?.[id], state);
  if (["from", "to"].some((id) => unworked(params?.[id], state)))
    return <Unworked name={name} detail={source?.label ?? "level"} />;
  return (
    <LevelInstrument
      name={name}
      detail={source?.label}
      unit={source?.unit}
      latest={typeof latest === "number" ? latest : undefined}
      idle={idle}
      from={read("from") ?? 0}
      to={read("to") ?? 10}
    />
  );
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("level", Level, { size: "normal", order: 0 });
}
