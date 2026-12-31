// Before the open flow is replaced or closed: Save, Don't save, Cancel (the kit's Unsaved), when it has changes. The
// question is the workflow's (state/workflow.ts, `unsaved`): what is closing, and what follows an answer.
import { HelpScope } from "@paperboatlab/ui";
import { Unsaved, useUnsavedFiles } from "@paperboatlab/ui/workspace";
import { useEffect, useRef, useState, useSyncExternalStore, type MutableRefObject } from "react";
import { HELP } from "./docs.ts";
import type { MessageId, Values } from "./messages.ts";
import { lastWindow } from "./serverWindow.ts";
import { useWorkflow } from "./state/page.tsx";
import { settleUnsaved } from "./state/workflow.ts";

// window.js runs separately from main.js, so its window-count updates arrive through this event.
const onWindows = (fn: () => void) => {
  addEventListener("paperboatwindows", fn);
  return () => removeEventListener("paperboatwindows", fn);
};

/** `guard(then, closing, asked)`: `then` at once when the work is saved (`dirty` false), else after the question's
 *  Save or Don't save; `closing`: what goes with it (the folder, the hub). Don't save changes nothing by itself: the flow
 *  keeps its edits until something replaces it, so an opening that fails loses nothing. `then` gets what was asked about
 *  (`work`, the edits as they stood; undefined when nothing was asked): a later step of the same opening passes it back
 *  and isn't asked again unless there are edits since (`stands`). `settled()`: the question as a promise, for the window
 *  leaving for another app (Cancel stays: it resolves false). `dirty` through a ref: a step after Save or Don't save runs
 *  in the closure of the render that asked. */
export function useGuard(dirty: boolean, work: string) {
  const { setUnsaved } = useWorkflow();
  const ref = useRef(false);
  ref.current = dirty;
  const now = useRef(work);
  now.current = work;
  const stands = (asked: string | undefined) => asked !== undefined && asked === now.current;
  const guard = (proceed: (asked: string | undefined) => void, closing?: string, asked?: string) => {
    if (!ref.current) return proceed(undefined);
    if (stands(asked)) return proceed(asked);
    setUnsaved({ closing, proceed: () => proceed(now.current) });
  };
  return { guard, stands, settled: () => settleUnsaved(ref.current, setUnsaved), dirty: ref, work: now };
}

/** The question as the window closes (the kit's useUnsavedFiles): the Launcher's, naming the flow's file `name` with
 *  Save, Don't save and Cancel, and a browser tab's own "Leave site?", plus whether closing the last window would stop
 *  what is running. `unsaved`: the flow has changes; `work`: useGuard's; `save`: Save, as the question's (a new flow's
 *  asks where, and the window waits); `running`: a run or board task is in progress.
 *  `gone()`: the flow is being replaced or left, as answered: it isn't unsaved any more, and the page's own reload that
 *  follows isn't asked about. `going()`: the window may leave for another app: only the browser isn't to ask, as the
 *  flow is still unsaved where the window stays. */
export function useCloseAsk(
  unsaved: boolean,
  name: string,
  work: MutableRefObject<string>,
  save: () => Promise<unknown>,
  running = false,
) {
  useSyncExternalStore(onWindows, lastWindow, lastWindow);
  const [left, setLeft] = useState<string>();
  const leaving = useRef<string>(undefined);
  useEffect(() => {
    if (leaving.current !== work.current) leaving.current = undefined;
    if (left !== undefined && left !== work.current) setLeft(undefined);
  });
  // the reload comes before the page has drawn that nothing is unsaved: heard first (capture), the kit's never is
  useEffect(() => {
    const first = (e: BeforeUnloadEvent) => {
      if (leaving.current === work.current) e.stopImmediatePropagation();
    };
    addEventListener("beforeunload", first, true);
    return () => removeEventListener("beforeunload", first, true);
  }, [work]);
  useUnsavedFiles(unsaved && left !== work.current ? [name] : [], save, running);
  const going = () => {
    leaving.current = work.current;
  };
  return {
    going,
    gone: () => {
      going();
      setLeft(work.current);
    },
  };
}

/** The question, while the workflow asks it. `name`: the flow's file; `dirty`: useGuard's; `write`: save it where it
 *  is, null when it has no place yet (then `saveAs` asks where, and what was closing waits for another go); `failed`:
 *  say an error. */
export function UnsavedAsk({
  name,
  dirty,
  write,
  saveAs,
  failed,
}: {
  name: string;
  dirty: MutableRefObject<boolean>;
  write: () => Promise<unknown> | null;
  saveAs: () => void;
  failed: (id: MessageId, err: unknown, params?: Values) => void;
}) {
  const { unsaved, setUnsaved } = useWorkflow();
  if (!unsaved) return null;
  return (
    <HelpScope id={HELP.unsaved}>
      <Unsaved
        name={name}
        closing={unsaved.closing}
        onClose={() => {
          const u = unsaved;
          setUnsaved(null);
          u.cancel?.();
        }}
        onSave={() => {
          const u = unsaved;
          setUnsaved(null);
          let writing: Promise<unknown> | null;
          try {
            writing = write();
          } catch (e) {
            u.cancel?.();
            failed("simplicial.msg.not-saved", e, { name });
            return;
          }
          if (!writing) {
            u.cancel?.();
            return void saveAs(); // a new flow: Save as… asks where; closing waits for another go
          }
          writing.then(
            (saved) => {
              if (saved === false) return void u.cancel?.(); // the flow or its file changed during Save
              dirty.current = false;
              u.proceed();
            },
            (e) => {
              u.cancel?.();
              failed("simplicial.msg.not-saved", e, { name });
            },
          );
        }}
        onDiscard={() => {
          const u = unsaved;
          setUnsaved(null);
          dirty.current = false;
          u.proceed();
        }}
      />
    </HelpScope>
  );
}
