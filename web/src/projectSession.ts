// The project around the open file (#6, from legacy's projectSession.ts): whether it is saved, and the unsaved work kept
// as it happens and offered back after a reload. Opening, saving and the word before unsaved work is replaced (the kit's
// Unsaved) are the page's (App.tsx, hubs.ts); they tell this what happened.
import { ago } from "@paperboatlab/ui";
import { useEffect, useMemo, useRef, useState } from "react";
import { canonical, ordinaryDocument } from "./flow/liveGraph.ts";
import { useProjectHistory, type HistoryOptions } from "./flow/projectHistory.ts";
import { collapseLinks } from "./flow/pssLinks.ts";
import type { StationFlow } from "./protocol.ts";
import type { Root } from "./hubs.ts";
import { autosaveKey, clearAutosave, keptWork, loadAutosave, saveAutosave, type Stored } from "./project.ts";

/** A question before something is replaced, and its answers; the last is the safe one (Esc). `looked`: where it looked (E1). */
export type Notice = {
  title: string;
  text: string[];
  looked?: [string, string][];
  /** A command line shown under the text, with Copy. */
  command?: string;
  actions: { label: string; primary?: boolean; run?: () => void }[];
};

/** How long an opened project's parts stay unchanged before it counts as settled: its own renders take a few ms, an
 *  edit by hand comes later. */
const SETTLED_MS = 60;

const collapsed = (doc: StationFlow) => ({ ...doc, flow: collapseLinks(doc.flow) });

export function useProject(
  /** The station's name (hello.engine), and the hub or folder the flow is in, else the window's (null: neither;
   *  undefined: not known yet). Unsaved work is kept, offered and cleared for the two together. */
  engine: string,
  at: Root | null | undefined,
  /** All of the station's starter is here: graph.load, its last message. */
  started: boolean,
  /** The project as the page holds it now, and what it is made of (it is taken again when one changes). */
  snapshot: () => StationFlow,
  parts: unknown[],
  /** The open file's name, for the restore offer. */
  name: string,
  /** Put back unsaved work from before a reload. */
  restore: (s: Stored) => void,
  original: StationFlow | null,
  canvas: HistoryOptions,
  copyBoard: boolean,
  /** An example's window: nothing in it can be saved. */
  example: boolean,
) {
  const view = useMemo(snapshot, parts);
  // `kept`: where this flow's unsaved work is kept. It is the flow's from when it was taken: a window that goes to
  // another folder still shows the flow before for a while, and that one's work is not the new folder's.
  const [baseline, setBaseline] = useState<{ view: StationFlow; key: string; kept: string } | null>(null);
  const place = at === undefined ? undefined : autosaveKey(engine, at);
  const savedView = baseline?.view;
  const live = !!canvas.live;
  const history = useProjectHistory(canvas, view.flow, original?.flow, !!baseline);
  // One projection for Save, recovery and receipts. Identical canvas views
  // can represent different records after deleting and recreating a wire.
  const projection = useMemo(() => {
    const next = collapsed(view);
    if (!original || live) return { file: next };
    if (!savedView) return { file: original };
    try {
      const file = ordinaryDocument(
        original,
        collapsed(savedView),
        { ...next, station: original.station },
        history.source,
      );
      if (copyBoard) file.board = view.board;
      return { file };
    } catch (error) {
      // Preserve the view for recovery but never silently submit it in place
      // of the file that could not be reconstructed.
      return { file: next, error };
    }
  }, [original, live, savedView, view, history.source, copyBoard]);
  const { file } = projection;
  // Save as may change the station path. It isn't an editor change.
  const key = useMemo(() => canonical([view, { ...file, station: view.station }]), [view, file]);
  const latest = useRef(key);
  latest.current = key;
  const [copyOnly, setCopyOnly] = useState(false);
  const [opening, setOpening] = useState(false);
  const [changed, setChanged] = useState(false);
  const [notice, setNotice] = useState<Notice | null>(null);
  const checked = useRef(""); // the place whose kept work has been looked at
  const chosen = useRef(false); // a flow was opened on purpose (the address's): the window starts with no offer over it
  // The place whose kept work is this window's to write over or clear: it offered it, or wrote it itself. What it finds
  // there otherwise it was opened over without a word (`chosen`), so it stays: untouched while this window has no unsaved
  // work, then beside this window's (`older`).
  const mine = useRef("");
  const older = useRef<Stored>(undefined);
  function keep(kept: string, work?: Stored) {
    if (mine.current !== kept) {
      if (!work) return;
      older.current = loadAutosave(kept);
      mine.current = kept;
    }
    if (work) return saveAutosave(kept, { ...work, placed: true, older: older.current });
    if (older.current) saveAutosave(kept, older.current);
    else clearAutosave(kept);
    mine.current = "";
  }
  // Until a receipt arrives either the previous or the submitted view
  // could be on disk. Undo can return to the former while the POST waits.
  const [submitted, setSubmitted] = useState<string | null>(null);
  const [uncertain, setUncertain] = useState(false);
  const pendingWrite = submitted !== null || uncertain;
  const dirty =
    changed ||
    uncertain ||
    !!projection.error ||
    (baseline !== null && key !== baseline.key) ||
    (submitted !== null && key !== submitted);
  // A file can be closed and reopened at the same path while a POST waits.
  // Never reuse its save ticket, even if its contents also happen to match.
  const owner = useRef({ writing: false });
  const session = owner.current;
  // Raised with each new owner: an opening may change nothing else the page holds (the same file again).
  const [openings, setOpenings] = useState(0);
  function reset() {
    owner.current = { writing: false };
    setOpenings((n) => n + 1);
    setSubmitted(null);
    setUncertain(false);
    setBaseline(null);
    setCopyOnly(false);
  }
  function opened(changed = false) {
    reset();
    setChanged(changed);
    setOpening(true);
    chosen.current = true;
  }
  useEffect(() => {
    reset();
    setChanged(false);
    setOpening(false);
  }, [engine]);
  useEffect(() => {
    // A station's own starter is recorded only once all of it is here, however long it takes (#418).
    if (!engine || place === undefined || baseline !== null || !(opening || started)) return;
    // Wait for the loaded canvas, linked blocks and wires to settle. Another flow may be opened before this fires, and
    // before React cancels it: `view` is then the flow before, not to be recorded as the new one's saved state. Read the
    // owner here, not in the render: the effect above may have just reset it.
    const of = owner.current;
    const t = window.setTimeout(
      () => {
        if (owner.current !== of) return;
        setBaseline({ view, key, kept: place });
        setOpening(false);
      },
      opening ? SETTLED_MS : 500,
    );
    return () => window.clearTimeout(t);
  }, [engine, place, started, key, baseline, opening, openings]);

  // Unsaved work is kept as it happens. Coming to a place (after a reload, or in another folder), what it has from
  // before is offered back first, and nothing is cleared until that is answered, nor in the render that offers it.
  useEffect(() => {
    if (!engine || !baseline) return;
    const { kept } = baseline;
    if (checked.current !== kept) {
      const over = !checked.current && chosen.current;
      checked.current = kept;
      if (!over && offer(kept)) return;
    }
    if (live || notice) return;
    if (!dirty) return keep(kept);
    keep(kept, {
      name,
      savedAt: Date.now(),
      project: file,
      expanded: view.flow.groups?.some((g) => g.source) ? view.flow : undefined,
      copyOnly: copyOnly || !!projection.error,
      pendingWrite: pendingWrite || undefined,
    });
  }, [engine, baseline, key, dirty, live, pendingWrite, copyOnly]);

  /** Offers what was kept in the place `kept`, and says whether there was any that isn't what is open. */
  function offer(kept: string): boolean {
    const found = keptWork(engine, kept);
    if (!found) return false;
    const { work: s, from } = found;
    const incomplete = s.copyOnly !== false;
    mine.current = from;
    older.current = s.older;
    if (!s.pendingWrite && !incomplete && canonical(s.project) === canonical(file)) {
      keep(from);
      return false;
    }
    setNotice({
      title: "Restore your last session?",
      text: [`“${s.name}” had changes that weren't saved (${ago(s.savedAt, Date.now())}).`],
      actions: [
        {
          label: "Restore",
          primary: true,
          run: () => {
            opened(true);
            setCopyOnly(incomplete);
            if (s.placed) return restore(s);
            // An older version's, from a folder it doesn't name: a new flow with no file, so that Save asks where to,
            // kept in this place from now on. An example's window can't save it: there it stays for the next one too.
            const copy = { ...s, name: "Untitled" };
            if (!example) saveAutosave(kept, { ...copy, placed: true });
            if (!example && from !== kept && loadAutosave(kept)) clearAutosave(from);
            mine.current = example && from !== kept ? "" : kept;
            restore(copy);
          },
        },
        { label: "Discard", run: () => keep(from) },
        { label: "Not now" },
      ],
    });
    return true;
  }

  return {
    dirty,
    view,
    /** The flow as it stands: it differs after an edit. */
    work: key,
    baseline: savedView,
    history,
    copyOnly,
    document() {
      if (original && !savedView) throw new Error("Wait for the flow to finish opening.");
      if (projection.error) throw projection.error;
      return file;
    },
    changed,
    canJoin: () => !session.writing && owner.current === session && !dirty && baseline?.key === latest.current,
    notice,
    close: () => setNotice(null),
    /** Ask something of the page's own (E1, E5). */
    tell: setNotice,
    opened,
    /** The flow is being replaced or left without its edits (Don't save): their recovery copy goes. */
    discard() {
      const kept = baseline?.kept ?? place;
      if (!live && kept) keep(kept);
    },
    beginSave() {
      if (owner.current !== session) throw new Error("Another flow is open.");
      if (session.writing) throw new Error("A save is already in progress.");
      session.writing = true;
      setSubmitted(key);
      return {
        current: () => owner.current === session,
        finish: (unconfirmed: boolean) => {
          session.writing = false;
          if (owner.current !== session) return;
          setSubmitted(null);
          if (unconfirmed) setUncertain(true);
        },
      };
    },
    // The closure belongs to the render submitted to the writer. Newer
    // edits stay dirty and keep their recovery copy until their own Save.
    // `to`: the hub or folder it was written in, whose flow it is from now on.
    saved(to?: Root) {
      const kept = baseline?.kept ?? place ?? autosaveKey(engine, null);
      const now = to ? autosaveKey(engine, to) : kept;
      setBaseline({ view, key, kept: now });
      setCopyOnly(false);
      setUncertain(false);
      setOpening(false);
      setChanged(false);
      const clean = key === latest.current;
      if (clean || now !== kept) keep(kept); // written elsewhere: newer edits are kept there
      return clean;
    },
  };
}
