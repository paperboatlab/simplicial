// The project around the open file (#6, from legacy's projectSession.ts): whether it is saved, and the unsaved work kept
// as it happens and offered back after a reload. Opening, saving and the word before unsaved work is replaced (the kit's
// Unsaved) are the page's (App.tsx, hubs.ts); they tell this what happened.
import { ago } from "@paperboatlab/ui";
import { useEffect, useMemo, useRef, useState } from "react";
import { canonical, ordinaryDocument } from "./flow/liveGraph.ts";
import { useProjectHistory, type HistoryOptions } from "./flow/projectHistory.ts";
import { collapseLinks } from "./flow/pssLinks.ts";
import type { StationFlow } from "./protocol.ts";
import { clearAutosave, loadAutosave, saveAutosave, type Stored } from "./project.ts";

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
  /** The station's name (hello.engine): unsaved work is kept per station. */
  engine: string,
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
) {
  const view = useMemo(snapshot, parts);
  const [baseline, setBaseline] = useState<{ view: StationFlow; key: string } | null>(null);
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
  const checked = useRef("");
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
    checked.current = engine;
  }
  useEffect(() => {
    reset();
    setChanged(false);
    setOpening(false);
  }, [engine]);
  useEffect(() => {
    // A station's own starter is recorded only once all of it is here, however long it takes (#418).
    if (!engine || baseline !== null || !(opening || started)) return;
    // Wait for the loaded canvas, linked blocks and wires to settle. Another flow may be opened before this fires, and
    // before React cancels it: `view` is then the flow before, not to be recorded as the new one's saved state. Read the
    // owner here, not in the render: the effect above may have just reset it.
    const of = owner.current;
    const t = window.setTimeout(
      () => {
        if (owner.current !== of) return;
        setBaseline({ view, key });
        setOpening(false);
      },
      opening ? SETTLED_MS : 500,
    );
    return () => window.clearTimeout(t);
  }, [engine, started, key, baseline, opening, openings]);

  // Unsaved work is kept as it happens. Check for an older recovery copy
  // before clearing anything on first load, including the render that offers it.
  useEffect(() => {
    if (!savedView || live || checked.current !== engine || notice) return;
    if (!dirty) return void clearAutosave(engine);
    saveAutosave(engine, {
      name,
      savedAt: Date.now(),
      project: file,
      expanded: view.flow.groups?.some((g) => g.source) ? view.flow : undefined,
      copyOnly: copyOnly || !!projection.error || undefined,
      pendingWrite: pendingWrite || undefined,
    });
  }, [key, dirty, live, savedView, pendingWrite, copyOnly]);

  // After a reload: the work this station had unsaved, offered back once the starter has settled.
  useEffect(() => {
    if (baseline === null || checked.current === engine) return;
    checked.current = engine;
    const s = loadAutosave(engine);
    if (!s) return;
    const incomplete = !!s.copyOnly || (!s.expanded && !!s.project.flow.groups?.some((g) => g.source));
    if (!s.pendingWrite && !incomplete && canonical(s.project) === canonical(file)) return void clearAutosave(engine);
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
            restore(s);
          },
        },
        { label: "Discard", run: () => clearAutosave(engine) },
        { label: "Not now" },
      ],
    });
  }, [baseline, engine]); // eslint-disable-line react-hooks/exhaustive-deps -- once per station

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
      if (!live) clearAutosave(engine);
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
    saved() {
      setBaseline({ view, key });
      setCopyOnly(false);
      setUncertain(false);
      setOpening(false);
      setChanged(false);
      if (key !== latest.current) return false;
      clearAutosave(engine);
      return true;
    },
  };
}
