// Who else is on this flow: the window tells the hub where its pointer is and what it has selected, and shows what the
// others tell with the kit's marks. Graph coordinates only, never viewport pixels or locally rendered labels.
import { CanvasPeers, useCanvasPointer, type CanvasPeer } from "@paperboatlab/ui/canvas";
import { useEffect, useRef, useState, type RefObject } from "react";
import { askLive } from "../hubs.ts";
import { WINDOW_ID } from "../presence.ts";

export type Room = { hub: string; path: string; session: string };
export function FlowPeers({
  room: { hub, path, session },
  level,
  selection,
  wrap,
}: {
  room: Room;
  level: string | null;
  selection: string[];
  wrap: RefObject<HTMLDivElement | null>;
}) {
  const selected = useRef(selection);
  selected.current = selection;
  const [peers, setPeers] = useState<CanvasPeer[]>([]);
  const pointer = useCanvasPointer(wrap);
  useEffect(() => {
    const abort = new AbortController();
    let timer: number;
    let previous = "";
    async function poll() {
      if (abort.signal.aborted) return;
      const canvas = { level: level ?? "", point: pointer(), selection: selected.current.slice(0, 256) };
      let delay = 110;
      try {
        const response = await askLive(
          hub,
          path,
          { route: "canvas", window: WINDOW_ID, session, canvas },
          false,
          abort.signal,
        );
        if (abort.signal.aborted) return;
        const next: CanvasPeer[] =
          response.status === 200 && Array.isArray(response.body?.peers) ? response.body.peers : [];
        const key = JSON.stringify(next);
        if (key !== previous) {
          previous = key;
          setPeers(next);
        }
        if (!next.length) delay = 350;
      } catch {
        previous = "";
        setPeers([]);
        delay = 1000;
      }
      if (!abort.signal.aborted) timer = window.setTimeout(poll, delay);
    }
    void poll();
    return () => {
      abort.abort();
      window.clearTimeout(timer);
    };
  }, [pointer, hub, path, session, level]);
  return <CanvasPeers peers={peers} wrap={wrap} />;
}
