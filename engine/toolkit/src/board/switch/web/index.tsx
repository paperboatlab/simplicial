// The switch block's instrument: the kit's Switch, sending the same `input` a Key block sees. It shows only what
// the engine latched (after a run and in a replay too), before a run its `initial` state (a momentary one is off until
// it is held). The page bundles this file and calls register(host).
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";
import { SwitchInstrument } from "@paperboatlab/ui/plot";
import { unworked, works } from "../../web/settings.ts";
import { Unworked } from "../../web/unworked.tsx";

function Switch({ name, latest, state, send, params }: InstrumentProps) {
  const live = works(state, send);
  const momentary = params?.mode === "momentary";
  const initialOn = !momentary && (params?.initial === undefined ? true : !!params.initial);
  const on = typeof latest === "number" ? latest > 0.5 : initialOn;
  if (typeof latest !== "number" && !momentary && unworked(params?.initial, state))
    return <Unworked name={name} detail="switch" />;
  // The engine latches a press until its next pass, so the kit sends a flip as a press and a release.
  return (
    <SwitchInstrument
      name={name}
      on={on}
      live={live}
      momentary={momentary}
      onInput={(down) => send?.({ type: "input", key: name, down })}
    />
  );
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("switch", Switch, { size: "compact" });
}
