// What the last run marks on the Flow canvas (flowContexts.ts's RunStates, OnBlocks and Latest): each block's state in
// it, the blocks whose latest value is on, and each block's latest value. `litKey` is pure; web/test/runMarks.test.ts
// runs it.
import { useCallback, useMemo } from "react";
import { latestOf, type EngineState } from "../engine.ts";

/** The blocks whose latest value is on (a number above 0.5), one per line: a key that changes only when they do. */
export const litKey = (latest: EngineState["latest"]): string =>
  Object.entries(latest)
    .filter(([, v]) => (typeof v === "number" ? v > 0.5 : false))
    .map(([k]) => k)
    .join("\n");

/** The run's marks for the canvas: its blocks' states (`runStates`), the blocks drawn lit (`on`, a lit Lamp), and what
 *  a block's latest value is (`latest`). */
export function useRunMarks(state: EngineState) {
  const { active, failed, queued, cached } = state;
  const runStates = useMemo(
    () => ({
      active: new Set(active),
      failed: new Set(failed),
      queued: new Set(queued),
      cached: new Set(cached),
    }),
    [active, failed, queued, cached],
  );
  const key = litKey(state.latest);
  const on = useMemo(() => new Set(key ? key.split("\n") : []), [key]);
  const { traces, replay } = state;
  const values = state.latest;
  const latest = useCallback(
    (block: string) => latestOf({ latest: values, traces, replay }, block),
    [values, traces, replay],
  );
  return { runStates, on, latest };
}
