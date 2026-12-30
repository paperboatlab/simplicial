// The page says which board it shows (target.watch), and hears how it stands from then on: again when the flow names
// another board or port, and after a new connection.
import { useEffect, useRef } from "react";
import type { ClientMsg } from "./protocol.ts";

export function useTargetWatch(
  send: (m: ClientMsg) => void,
  open: boolean,
  /** The station lists a board: one that lists none takes no target.watch. */
  lists: boolean,
  on: string | undefined,
  port: string | undefined,
  /** The flow runs on the board's emulator. */
  emulated: boolean | undefined,
) {
  const watched = useRef<{ on: string; port?: string; emulated: boolean } | null>(null);
  useEffect(() => {
    if (!open) {
      watched.current = null; // the next connection hears of it again
      return;
    }
    const now = lists && on ? on : "";
    const was = watched.current;
    if (!now && !was) return;
    watched.current = now ? { on: now, port, emulated: !!emulated } : null;
    // what the last run or upload met stands until the station is shown another board or port, and a board's emulator is
    // neither: it is shown no board in between
    if (was && was.on === now && was.port === port && was.emulated !== !!emulated)
      send({ type: "target.watch", on: "" });
    send({ type: "target.watch", on: now, ...(now && port ? { port } : {}) });
  }, [send, open, lists, on, port, emulated]);
}
