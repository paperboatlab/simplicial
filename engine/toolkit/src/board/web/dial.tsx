// What the Slider's and the Knob's instruments share: the block's settings for the kit's control, and the `input` each
// move sends. The control is given what the run latched (after it and in a replay too), before a run the number it
// starts at; during a run it shows what was just set until the run says it. Nothing to draw while its range, or the start
// it would show, isn't known.
import type { InstrumentProps } from "@paperboat/host";
import type { SliderInstrumentProps } from "@paperboatlab/ui/plot";
import { number, start, unworked, works } from "./settings.ts";

export function dial({ name, latest, state, send, params }: InstrumentProps): SliderInstrumentProps | undefined {
  const needed = typeof latest === "number" ? ["from", "to"] : ["from", "to", "initial"];
  if (needed.some((id) => unworked(params?.[id], state))) return;
  const live = works(state, send);
  const read = (id: string) => number(params?.[id], state);
  const from = read("from") ?? 0,
    to = read("to") ?? 10,
    step = read("step");
  const initial = start(read("initial") ?? 0, from, to, step);
  const unit = typeof params?.unit === "string" && params.unit ? params.unit : undefined;
  return {
    name,
    value: typeof latest === "number" ? latest : initial,
    from,
    to,
    step,
    initial,
    unit,
    live,
    onChange: (value) => send?.({ type: "input", key: name, value }),
  };
}
