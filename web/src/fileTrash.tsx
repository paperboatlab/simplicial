// Files' Delete and the Trash (simplicial#604), as in the other apps: Move to trash with Delete or a row's menu, its Undo
// in the note afterwards, with Ctrl Z in Files or in the card's ⋯ (the kit's undo of Files' steps), and Trash (n)… with
// Restore, Delete forever and Empty trash. The page's server does each (hubs.ts trashIn). The open flow is saved before it
// goes, and closes; a run of it goes on. Undo opens it again.
import { HelpScope, type MenuEntry, type useToasts } from "@paperboatlab/ui";
import {
  editUndoLabels,
  fileStepMenu,
  TrashDialog,
  trashMenuItem,
  undoFocus,
  useFileHistory,
} from "@paperboatlab/ui/files";
import { baseName, tilde, type Workspace } from "@paperboatlab/ui/workspace";
import { useEffect, useReducer, useRef, useState } from "react";
import { flushSync } from "react-dom";
import { HELP } from "./docs.ts";
import { rootOf, trashIn, type TrashList } from "./hubs.ts";
import type { MessageId, Values } from "./messages.ts";
import { usePage } from "./state/page.tsx";

/** The window's flow, as Delete and Restore need it. */
export type FlowInFiles = {
  /** Where it is in the open folder or hub; none for one that isn't in it. */
  path: string | undefined;
  /** No flow is open: one that comes back from the trash can open here again. */
  free: boolean;
  dirty: () => boolean;
  /** Save it where it is; it throws when it couldn't be. */
  save: () => Promise<unknown>;
  close: () => void;
  open: (path: string) => void;
};

const inPath = (path: string, at: string) => path === at || path.startsWith(`${at}/`);

/** `readOnly`: why nothing can go to the trash (an example); `shown`: the files are on screen; `gone`: a file went to
 *  the trash; `changed`: the files aren't as they were (after every step). */
export function useFileTrash({
  ws,
  home,
  readOnly,
  shown,
  flow,
  gone,
  changed,
  notes,
  failed,
}: {
  ws: Workspace | null | undefined;
  home: string | undefined;
  readOnly: string;
  shown: boolean;
  flow: FlowInFiles;
  gone: (within: (path: string) => boolean) => void;
  changed: () => void;
  notes: ReturnType<typeof useToasts>;
  failed: (id: MessageId, err: unknown, params?: Values) => void;
}) {
  const { state, dispatch } = usePage();
  const asked = state.dialogs.trash;
  const root = readOnly ? undefined : rootOf(ws);
  const bin = root && trashIn(root);
  const [list, setList] = useState<TrashList | null>(null);
  const [version, stepped] = useReducer((n: number) => n + 1, 0);
  const again = () => {
    stepped();
    changed();
  };
  // another window, person or app puts files in the same trash: it is read as the files or the Trash show, and after a step
  useEffect(() => {
    let live = true;
    if (!bin) setList(null);
    else
      bin.list().then(
        (r) => live && setList(r),
        () => live && setList(null),
      );
    return () => {
      live = false;
    };
  }, [ws?.hub, ws?.root, readOnly, version, shown, asked]); // eslint-disable-line react-hooks/exhaustive-deps -- bin is ws's

  const now = useRef(flow);
  now.current = flow;
  const closed = useRef<string>(undefined); // the flow that closed as its file went: it opens again when that comes back
  const settled = async (path: string) => {
    const { path: open, dirty, save } = now.current;
    if (open && inPath(open, path) && dirty()) await save();
  };
  const trashed = (path: string) => {
    gone((p) => inPath(p, path));
    const { path: open } = now.current;
    if (!open || !inPath(open, path)) return;
    // Typed while the trash was on its way and not entered yet: entered now, as its field is left, and so a change too.
    const at = document.activeElement as HTMLInputElement | null;
    if (typeof at?.selectionStart === "number") flushSync(() => at.blur());
    const { dirty, close } = now.current;
    if (dirty()) return; // what was changed since that save stays open
    closed.current = open;
    close();
  };
  const restored = (path: string) => {
    const was = closed.current;
    if (!was || !inPath(was, path)) return;
    closed.current = undefined;
    if (now.current.free) now.current.open(was);
  };
  const steps = useFileHistory(
    {
      move: () => Promise.reject(new Error("Simplicial moves no files")),
      trash: async (path, expect) => {
        await settled(path);
        return bin!.put(path, expect);
      },
      restore: (id, to) => bin!.restore(id, to),
    },
    { show: notes.show, follow: { trashed, restored, done: again } },
  );
  useEffect(() => {
    steps.clear();
    closed.current = undefined;
  }, [ws?.hub, ws?.root, steps]);
  // Edit › Undo is Files' while its card shows and had the focus last
  const [, focused] = useState(undoFocus());
  useEffect(() => {
    const look = () => queueMicrotask(() => focused(undoFocus()));
    addEventListener("focusin", look);
    return () => removeEventListener("focusin", look);
  }, []);
  const words = editUndoLabels(steps);

  const remove = async (path: string) => {
    if (!bin) return;
    try {
      await settled(path);
    } catch (e) {
      return failed("simplicial.msg.not-saved", e, { name: baseName(now.current.path ?? path) });
    }
    try {
      const { id } = await bin.put(path);
      trashed(path);
      notes.show(steps.toast(steps.record({ kind: "trash", items: [{ path, id }] })));
    } catch (e) {
      failed("simplicial.msg.trash-step-failed", e, { what: `move ${baseName(path)} to the trash` });
    }
    again();
  };
  /** One of the Trash's own steps: said when it fails, and the list read again either way. */
  const step = async (what: string, work: Promise<unknown> | undefined) => {
    try {
      await work;
    } catch (e) {
      failed("simplicial.msg.trash-step-failed", e, { what });
    }
    again();
  };
  const restore = (id: string, path: string) =>
    void step(
      `restore ${baseName(path)}`,
      bin?.restore(id).then((r) => restored(r.path)),
    );

  return {
    /** Another number: the files are to be listed again. */
    version,
    /** What Files' tree does. */
    actions: bin && {
      onDelete: (e: { path: string }) => void remove(e.path),
      onUndo: () => void steps.undo(),
      onRedo: () => void steps.redo(),
    },
    /** Move to trash, last in a row's menu. */
    item: (path: string): MenuEntry => ({
      id: "trash",
      label: "Move to trash",
      icon: "trash",
      shortcut: "Del",
      disabled: !bin,
      why: readOnly || undefined,
      run: () => void remove(path),
    }),
    /** What goes in the card's ⋯: the steps, and the Trash. */
    more: bin && [
      ...fileStepMenu(steps),
      "-" as const,
      trashMenuItem(list?.list.length ?? 0, () => dispatch({ type: "dialogs/open", dialog: "trash" })),
    ],
    /** Edit › Undo and Redo while they are Files': their words ("" for nothing to do) and the steps; else undefined. */
    undo:
      shown && bin && words.files
        ? { undo: steps.canUndo ? words.undo : "", redo: steps.canRedo ? words.redo : "", steps }
        : undefined,
    restore,
    /** The Trash, while it is asked for. */
    dialog: asked && bin && ws && (
      <HelpScope id={HELP.trash}>
        <TrashDialog
          where={tilde(ws.root, home)}
          keep={list?.keep}
          list={list?.list ?? null}
          onClose={() => dispatch({ type: "dialogs/close", dialog: "trash" })}
          onRestore={(t) => restore(t.id, t.path)}
          onDelete={(t) => void step(`delete ${baseName(t.path)} forever`, bin.purge(t.id))}
          onEmpty={() => void step("empty the trash", bin.empty())}
        />
      </HelpScope>
    ),
  };
}
