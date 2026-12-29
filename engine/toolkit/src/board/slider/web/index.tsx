// The slider block's instrument: the kit's Slider. The page bundles this file and calls register(host).
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";
import { SliderInstrument } from "@paperboatlab/ui/plot";
import { dial } from "../../web/dial.tsx";

function Slider(props: InstrumentProps) {
  return <SliderInstrument {...dial(props)} />;
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("slider", Slider, { size: "normal" });
}
