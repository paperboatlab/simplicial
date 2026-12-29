// The choice block's instrument: the kit's Choice. A pick sends the `input` a Key block sees, tagged with the
// option's index, and the block latches it. Before a run it marks the block's `initial` option, which a run starts
// with. The page bundles this file and calls register(host).
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";
import { ChoiceInstrument } from "@paperboatlab/ui/plot";
import { useMemo } from "react";
import { choiceOptions, number, unworked, works } from "../../web/settings.ts";
import { Unworked } from "../../web/unworked.tsx";

function Choice({ name, latest, state, send, params }: InstrumentProps) {
  const options = useMemo(() => choiceOptions(params?.options), [params?.options]);
  const at = Math.trunc(number(params?.initial, state) ?? 0);
  const initial = Math.min(Math.max(at, 0), Math.max(options.length - 1, 0));
  const choose = (i: number) => {
    send?.({ type: "input", key: `${name}:${i}`, down: true });
    send?.({ type: "input", key: `${name}:${i}`, down: false });
  };
  if (typeof latest !== "number" && unworked(params?.initial, state)) return <Unworked name={name} detail="choice" />;
  return (
    <ChoiceInstrument
      name={name}
      options={options}
      index={typeof latest === "number" ? latest : initial}
      live={works(state, send)}
      onChoose={choose}
    />
  );
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("choice", Choice, { size: "normal" });
}
