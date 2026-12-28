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
) {
  const watched = useRef("");
  useEffect(() => {
    if (!open) {
      watched.current = ""; // the next connection hears of it again
      return;
    }
    const now = lists && on ? on : "";
    if (!now && !watched.current) return;
    watched.current = now;
    send({ type: "target.watch", on: now, ...(now && port ? { port } : {}) });
  }, [send, open, lists, on, port]);
}
