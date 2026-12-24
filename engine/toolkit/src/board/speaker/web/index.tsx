// The speaker block's instrument: the kit's Speaker, playing every step's PCM vector. The page bundles this file and
// calls register(host).
import { useEffect, useRef, useState } from "react";
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";
import { SpeakerInstrument } from "@paperboatlab/ui/plot";

function Speaker({ name, state, params }: InstrumentProps) {
  const running = state.run?.status === "running";
  const { traces } = state;
  const rate = typeof params?.rate === "number" && params.rate > 0 ? params.rate : undefined;
  const volume = typeof params?.volume === "number" ? params.volume : undefined;
  // What came since the page last drew: several steps' vectors, which the kit queues as one. It plays each new array it
  // is given while `live`, so the two change together, and the last vectors of a run are played though it has ended.
  const waiting = useRef<number[][]>([]);
  const [sound, setSound] = useState<{ samples?: number[]; live: boolean }>({ live: false });
  useEffect(
    () =>
      traces.listen(name, (v) => {
        if (!Array.isArray(v)) return;
        const list = waiting.current;
        list.push(v);
        // a page that couldn't draw for a while (a hidden tab) goes on with the last half second, not with old sound
        let length = list.reduce((sum, one) => sum + one.length, 0);
        while (list.length > 1 && length > (rate ?? 44100) / 2) length -= list.shift()?.length ?? 0;
      }),
    [traces, name, rate],
  );
  useEffect(() => {
    if (waiting.current.length) {
      setSound({ samples: waiting.current.flat(), live: true });
      waiting.current = [];
    } else if (running && !sound.live) setSound({ live: true });
    else if (!running && sound.live) setSound({ samples: sound.samples, live: false });
  });
  return <SpeakerInstrument name={name} samples={sound.samples} live={sound.live} rate={rate} volume={volume} />;
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("speaker", Speaker, { size: "normal", order: 0 });
}
