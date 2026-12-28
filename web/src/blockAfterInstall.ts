// Ctrl K's "install and add" (the kit's listItems): the block of a toolkit that has just been installed. A station loads
// its toolkits when it starts, so it starts again, and the block is placed once the station has it. A station that is
// away may be doing that by itself already: it is waited for.
import { type ListRow, type Use } from "@paperboatlab/ui";
import { useEffect, useRef } from "react";
import type { BlockDef } from "./protocol.ts";

/** A block's type, from its row's id (`block:<package>/<type>`). */
export const typeOf = (row: Pick<ListRow, "id">) => row.id.slice(row.id.indexOf("/") + 1);

const WAIT_MS = 60_000; // for the station to be back

export function useBlockAfterInstall(o: {
  blocks: BlockDef[];
  /** The page is on its station, and the flow can be edited. */
  ready: boolean;
  /** Why the station can't start again now, or "". */
  restartWhy: string;
  /** The page lost its station and is looking for it again. */
  away: boolean;
  restart: () => void;
  place: (b: BlockDef) => void;
}): Use {
  const now = useRef(o);
  now.current = o;
  const due = useRef<{ type: string; done: () => void }>(undefined);
  useEffect(() => {
    const b = due.current && o.ready && o.blocks.find((x) => x.type === due.current!.type);
    if (!b) return;
    now.current.place(b);
    due.current!.done();
  }, [o.blocks, o.ready]);
  useEffect(() => () => due.current?.done(), []);
  return {
    is: "a block",
    verb: "add",
    doing: "Adding…",
    does: "adds the block",
    also: "The station starts again before that.",
    icon: "a-flow",
    run: (row) => {
      const type = typeOf(row);
      const here = now.current.blocks.find((x) => x.type === type);
      if (here && now.current.ready) return now.current.place(here); // it came with the restart of another try
      const { away } = now.current;
      if (now.current.restartWhy && !away) throw new Error(now.current.restartWhy);
      return new Promise<void>((resolve, reject) => {
        const over = (end: () => void) => () => {
          clearTimeout(late);
          due.current = undefined;
          end();
        };
        const late = window.setTimeout(
          over(() => reject(new Error("the station started again without it (the Console says more)"))),
          WAIT_MS,
        );
        due.current = { type, done: over(resolve) };
        if (!away) now.current.restart();
      });
    },
  };
}
