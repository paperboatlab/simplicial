// What this window left running on a board. The station says when it was left, not which flow it was: the window notes
// that when its own upload is done, and keeps it, so that it can tell after a reload.
import { readStored, writeStored } from "@paperboatlab/ui";
import { useEffect, useRef, useState } from "react";
import type { TargetState } from "./target.ts";
import type { Left } from "./targetRun.ts";

const keyOf = (on: string) => `simplicial.left.${on}`;
const isLeft = (v: unknown): v is Left =>
  typeof (v as Left | null)?.at === "number" && typeof (v as Left | null)?.program === "string";

export function useLeft(state: TargetState | null) {
  const sending = useRef<{ on: string; program: string; before?: number } | null>(null);
  const [, drawn] = useState(0);
  useEffect(() => {
    const sent = sending.current;
    if (!sent || state?.on !== sent.on || state.state !== "ready") return;
    if (state.uploaded !== undefined && state.uploaded !== sent.before) {
      writeStored(keyOf(sent.on), { at: state.uploaded, program: sent.program } satisfies Left);
      drawn((n) => n + 1);
    } else if (!state.refused) return;
    sending.current = null;
  }, [state]);
  return {
    left: state ? (readStored(keyOf(state.on), isLeft) ?? null) : null,
    /** An upload of `program` to the board `on` starts now. */
    uploading: (on: string, program: string) => {
      sending.current = { on, program, before: state?.on === on ? state.uploaded : undefined };
    },
  };
}
