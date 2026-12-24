// Paperboat's list on the page (hubs.ts paperboatList): what a search can find of every manifest. Read when the page opens,
// when Paperboat says that it changed (`list.changed`, through the station) and each time the search opens, for a change
// nobody told: paperboatd wasn't running, or the station was away. The rows stay while it is read again, and when there is
// no answer.
import { useCallback, useEffect, useRef, useState } from "react";
import { type ListRow, paperboatList } from "./hubs.ts";
import type { ServerMsg } from "./protocol.ts";

export function usePaperboatList(
  subscribe: (listen: (m: ServerMsg) => void) => () => void,
  searching: boolean,
): ListRow[] {
  const [rows, setRows] = useState<ListRow[]>([]);
  const asked = useRef(0);
  const read = useCallback(() => {
    const n = ++asked.current;
    void paperboatList().then((list) => {
      if (list && n === asked.current) setRows(list); // the last one asked: an answer can overtake another
    });
  }, []);
  useEffect(
    () =>
      subscribe((m) => {
        if (m.type === "engine.event" && m.event.event === "list.changed") read();
      }),
    [subscribe, read],
  );
  useEffect(() => {
    if (searching || !asked.current) read();
  }, [searching, read]);
  return rows;
}
