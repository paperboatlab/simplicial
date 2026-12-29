// The knob block's instrument: the kit's Knob. The page bundles this file and calls register(host).
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";
import { KnobInstrument } from "@paperboatlab/ui/plot";
import { dial } from "../../web/dial.tsx";
import { Unworked } from "../../web/unworked.tsx";

function Knob(props: InstrumentProps) {
  const drawn = dial(props);
  return drawn ? <KnobInstrument {...drawn} /> : <Unworked name={props.name} detail="knob" />;
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("knob", Knob, { size: "compact" });
}
