// The choice block's instrument: the kit's Choice. A pick sends the `input` a Key block sees, tagged with the
// option's index, and the block latches it. Before a run it marks the block's `initial` option, which a run starts
// with. The page bundles this file and calls register(host).
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";
import { ChoiceInstrument } from "@paperboatlab/ui/plot";
import { useMemo } from "react";

function Choice({ name, latest, state, send, params }: InstrumentProps) {
  const options = useMemo(
    () =>
      (typeof params?.options === "string" ? params.options : "")
        .split(/[,;\n]/)
        .map((o) => o.trim())
        .filter(Boolean),
    [params?.options],
  );
  const initial = Math.min(Math.max(Math.trunc(Number(params?.initial) || 0), 0), Math.max(options.length - 1, 0));
  const choose = (i: number) => {
    send?.({ type: "input", key: `${name}:${i}`, down: true });
    send?.({ type: "input", key: `${name}:${i}`, down: false });
  };
  return (
    <ChoiceInstrument
      name={name}
      options={options}
      index={typeof latest === "number" ? latest : initial}
      live={!!send && state.run?.status === "running"}
      onChoose={choose}
    />
  );
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("choice", Choice, { size: "normal" });
}
