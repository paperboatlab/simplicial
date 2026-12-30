import { DocumentSession, type Ask, type LiveOptions } from "@paperboatlab/collab/session";
import { download } from "@paperboatlab/ui";
import { useLayoutEffect, useRef, useState } from "react";
import { askLive, GUEST, pssFiles, stem, type OpenedFile } from "../hubs.ts";
import { WINDOW_ID } from "../presence.ts";
import { readLayout } from "../board/boardLayout.ts";
import { applyOverrides, diff } from "../project.ts";
import type { Notice } from "../projectSession.ts";
import type { BlockDef, Connectors, Graph, StationFlow, StationRef, Variables } from "../protocol.ts";
import { fromGraph, toFlow } from "./flowGraph.ts";
import { asMatrices } from "./replaced.ts";
import { type FlowNode, type Wire, withoutLooseWires, wireEnd, withSizes } from "./flowModel.ts";
import {
  applyEdit,
  carry,
  expandGraph,
  canonical,
  type Edit,
  flowAdapter,
  FlowHistory,
  insidesOf,
  learnInsides,
  type LiveDocument,
  recoveryEdits,
  same,
  topology,
  unknownLinks,
} from "./liveGraph.ts";
import { collapseLinks, resolveLinks, under, withSources } from "./pssLinks.ts";
import { wireRules } from "./wireRules.ts";

type View = { board?: StationFlow["board"]; nodes: FlowNode[]; edges: Wire[]; variables: Variables };
type Options = View & {
  file: OpenedFile | null;
  original: StationFlow | null;
  root?: string;
  blocks: BlockDef[];
  connectors?: Connectors;
  locked: boolean;
  settings: unknown;
  setBoard: (layout: StationFlow["board"]) => void;
  scratchpad: boolean;
  starter: Variables;
  /** The file's text variables that are matrix variables as it is read (replaced.ts). */
  retyped: string[];
  setVariables: (variables: Variables) => void;
  setNodes: (nodes: FlowNode[]) => void;
  setEdges: (edges: Wire[]) => void;
  /** An edit of this window's own was sent: one that arrives from another's isn't. */
  edited?: () => void;
  /** The hub is shared and the flow is live at the share, beside the guests: the host's window. */
  shared: boolean;
  /** The flow was renamed or moved: it goes on as `file`. */
  moved: (file: OpenedFile) => void;
  /** A share of the hub started or ended while the flow was live (`shared`: what is now): the window takes it on. */
  elsewhere: (shared: boolean) => void;
};
type Calls = Pick<Options, "moved" | "elsewhere">;
type Draft = { base: LiveDocument | Graph; document: StationFlow };
const changedDraft = "The file changed since this draft. Download the draft to keep both.";
const asGraph = (view: Pick<View, "nodes" | "edges">) => toFlow(view.nodes, withoutLooseWires(view.nodes, view.edges));

function shared({ flow, variables, overrides, board }: StationFlow): LiveDocument {
  return { flow, variables, board, variableOverrides: overrides?.variables };
}

function header({ board: _board, flow: _flow, variables: _variables, overrides, ...rest }: StationFlow) {
  const { variables: _vars, ...other } = overrides ?? {};
  return Object.keys(other).length ? { ...rest, overrides: other } : rest;
}

function documentOf(original: StationFlow, { flow, variables, board, variableOverrides }: LiveDocument): StationFlow {
  const result = { ...original, flow, variables, board };
  if (!same(original.overrides?.variables, variableOverrides)) {
    result.overrides = { ...original.overrides, variables: variableOverrides };
    if (!variableOverrides && !Object.keys(result.overrides).some((k) => k !== "variables")) delete result.overrides;
  }
  return result;
}
const draftKey = (root: string | undefined, hub: string | undefined, path: string | undefined) =>
  canonical(["live-flow", root, hub, path]);
/** `items`, with those selected that were among `old`. */
export const selected = <T extends { id: string; selected?: boolean }>(items: T[], old: T[]) => {
  const keys = new Set(old.filter((n) => n.selected).map((n) => n.id));
  return items.map((n) => (keys.has(n.id) ? { ...n, selected: true } : n));
};

class GraphSession extends DocumentSession<LiveDocument, Edit> {
  readonly history: FlowHistory;
  recovery?: LiveDocument;
  private readonly reject: (error: unknown) => void;
  private readonly linked?: Graph;

  constructor(options: LiveOptions, check: (g: Graph) => void, reject: (error: unknown) => void, linked?: Graph) {
    super(options, flowAdapter(check, reject, linked));
    this.linked = linked;
    this.history = new FlowHistory(check, linked);
    this.reject = reject;
  }

  // DocumentSession validates the interval and acknowledges our own
  // prefix before receive. Keep every accepted peer transition, including
  // changes that cancel out before the next paint.
  protected override receive(steps: unknown[]) {
    // A changed base cannot silently transform a draft being recovered.
    // A lost write reply can also arrive as our prefix of this interval.
    if (this.recovery) {
      if (this.hasUnconfirmedEdits || !same(this.live.base, this.recovery)) {
        this.reject(changedDraft);
        return null;
      }
      this.recovery = undefined;
    }
    const received = super.receive(steps);
    if (!received) return null;
    let graph = this.state;
    for (const step of steps as Edit[]) {
      // The server's graphs omit local edits still waiting to be sent.
      graph = this.hasUnconfirmedEdits ? applyEdit(step, graph, true, this.linked) : step.after;
      this.history.peer(graph);
    }
    return received;
  }

  get confirmedDocument() {
    return this.live.base;
  }

  get hasUnconfirmedEdits() {
    return this.live.unconfirmed.length > 0;
  }

  /** Our own steps the server hasn't confirmed, as they stand over the others'. */
  get steps() {
    return this.live.unconfirmed.map((x) => x.change);
  }
}

// SessionStorage is a recovery copy for this tab only. Neither delivery
// nor discovery ever reads another window's storage.
function start(o: Options, original: StationFlow, render: () => void, calls: Calls) {
  const { hub } = o.file!;
  let file = o.file!,
    path = file.path,
    key = draftKey(o.root, hub, path);
  const atShare = !GUEST && o.shared;
  // the server this flow is live at isn't the one any more: nothing more is sent from here
  let moving = false;
  const initial = asGraph(o);
  // what the linked subsystems hold, from their files: a step has only the group, wherever it was placed
  const known = insidesOf(initial, original.flow);
  let baseline = original;
  const opened = shared(baseline);
  const windowId = WINDOW_ID;
  const settings = canonical(o.settings);
  let view: View = o;
  const starter = { station: null, variables: o.starter };
  const asView = (flow: Graph, variables: Variables, board: View["board"]): LiveDocument => {
    const { own, overrides } = diff(starter, { station: null, variables });
    return { board, flow: collapseLinks(flow), variables: own, variableOverrides: overrides.variables };
  };
  let previous = asView(initial, o.variables, o.board);
  let alive = true,
    joined = "",
    server: string | null = null, // the one that gave `joined`
    failure = "",
    why = "",
    windows = 0,
    closing = false,
    requests = 0;
  let pending = false;
  let stationOnSave: StationRef | undefined;
  const controller = new AbortController();
  // A drag is one local edit. A reply already in flight must not paint
  // over the gesture before its final position enters the pending queue.
  const afterDrag: (() => void)[] = [];
  const dragging = () => view.nodes.some((n) => n.dragging);
  const resume = () => {
    for (const done of afterDrag.splice(0)) done();
  };
  const expanded = (g: Graph) => fromGraph(expandGraph(baseline.flow, g, initial, known), o.blocks, true);
  /** Reads the subsystem files that `g` links to and this window hasn't had yet: another one placed them. */
  async function readLinks(g: Graph) {
    for (const link of unknownLinks(g, known)) {
      const { parent: _parent, ...group } = link;
      const own = under(link.id, "");
      const edges = g.edges.filter((e) => e.from[0].startsWith(own) || e.to[0].startsWith(own));
      const { graph } = await resolveLinks({ nodes: [], edges, groups: [group] }, path, pssFiles({ hub: hub! }));
      // known by the link in the flow, also when the file has changed or moved since
      const groups = graph.groups?.map((x) => (x.id === link.id ? { ...x, source: link.source } : x));
      learnInsides(known, { ...graph, groups });
    }
  }
  const check = (g: Graph) => {
    topology(g);
    const { nodes, edges } = expanded(g);
    const connectors = o.connectors ?? {};
    const rules = wireRules(nodes, connectors);
    const taken = new Set<string>();
    for (const w of edges) {
      const connection = {
        source: w.source,
        sourceHandle: w.sourceHandle ?? null,
        target: w.target,
        targetHandle: w.targetHandle ?? null,
      };
      const problem = rules.refusal(connection);
      if (problem) throw new Error(problem);
      if (wireEnd(rules.defOf(w.source), w.sourceHandle, "outputs", connectors)?.kind === "acausal") continue;
      const slot = JSON.stringify(
        rules.wireType(w) === "step" ? [w.source, w.sourceHandle, "out"] : [w.target, w.targetHandle, "in"],
      );
      if (taken.has(slot)) throw new Error("Another wire already uses this port.");
      taken.add(slot);
    }
  };

  function stop(isClosing = false) {
    closing = closing || isClosing;
    alive = false;
    controller.abort();
    resume();
    window.clearInterval(timer);
    void session.close(true);
  }
  function reject(e: unknown) {
    if (!alive || moving) return;
    failure = e instanceof Error ? e.message : String(e);
    stop();
    render();
  }

  /** The flow was renamed or moved: its session goes on under the new name, with its draft. */
  function follow(to: string) {
    const was = key;
    path = to;
    key = draftKey(o.root, hub, to);
    const draft = sessionStorage.getItem(was);
    if (draft !== null) {
      sessionStorage.setItem(key, draft);
      sessionStorage.removeItem(was);
    }
    session.moved(to);
    if (!alive) return;
    file = { ...file, path: to };
    calls.moved(file);
  }

  const ask: Ask = async (route, body, keepalive) => {
    if (route === "keep" || (!alive && route !== "leave")) {
      reject("The file changed while your edits were waiting.");
      return { status: 412, body: null };
    }
    if (moving && route !== "leave") return { status: 503, body: null };
    requests++;
    try {
      const post = () =>
        askLive(
          hub!,
          path,
          {
            ...body,
            route,
            ...(atShare ? { shared: true } : {}),
            ...(route === "save" && stationOnSave ? { station: stationOnSave } : {}),
            ...(route === "save" && o.scratchpad ? { scratchpad: true } : {}),
            ...(route === "leave" && closing ? { closing: true } : {}),
            ...(joined ? { session: joined } : { header: header(baseline), expected: session.recovery && opened }),
          },
          keepalive,
          route === "leave" ? undefined : controller.signal,
        );
      const [sent, from] = [joined, server];
      let answer = await post();
      if (answer.status === 409 && typeof answer.body?.moved === "string") {
        follow(answer.body.moved);
        answer = await post();
      }
      // A shared hub's share started again (after an update, say) is another server, with no session of this window's:
      // the window joins there as it did the first time, and what it hasn't sent goes on (#976). To the session, 409 is
      // "not in there any more".
      if (answer.status === 412 && sent && answer.server !== from) {
        if (joined === sent) joined = "";
        if (route !== "join") return { status: 409, body: null };
        answer = await post();
      }
      if (moving) return { status: 503, body: null };
      if (answer.status === 503 && typeof answer.body?.shared === "boolean") {
        // (a block being dragged is put down first: where it lands is one of the words that go along)
        if (alive && route !== "leave" && dragging()) await new Promise<void>((done) => afterDrag.push(done));
        if (alive && route !== "leave" && !moving) {
          moving = true;
          render();
          calls.elsewhere(answer.body.shared);
        }
        return answer;
      }
      if (alive && dragging() && (route === "join" || route === "steps"))
        await new Promise<void>((done) => afterDrag.push(done));
      const b = answer.body;
      if (alive && route === "join" && answer.status === 200)
        await readLinks((JSON.parse(b.text) as LiveDocument).flow);
      if (alive && answer.status === 409)
        for (const { step } of (b?.steps ?? []) as { step: Edit }[]) await readLinks(step.after.flow);
      if (!alive) return { status: 412, body: null };
      if (answer.status === 200) {
        if (route === "steps") why = "";
        if ((route === "here" || route === "join") && windows !== b.windows) {
          windows = b.windows;
          if (route === "here") render();
        }
        if (route === "join") {
          joined = b.session;
          server = answer.server;
          const state = JSON.parse(b.text) as LiveDocument;
          const graph = state.flow;
          try {
            check(graph);
          } catch (e) {
            reject(e);
            throw e;
          }
          b.text = canonical(state);
          render();
        }
        if (route === "steps" && typeof b.version === "number") {
          // The server returns success only after the rename and flush.
          session.event({ type: "live-saved", path, session: joined, epoch: 1, version: b.version });
        }
      } else if (answer.status === 409 && b?.steps) {
        why = "";
        session.event({ type: "live-saved", path, session: joined, epoch: 1, version: b.version });
      } else if (answer.status === 409 && b?.resync) {
        if (session.pending) reject("Other changes overtook this draft. Save a copy.");
        history.past = [];
        history.future = [];
      } else if ([400, 404, 412, 422].includes(answer.status)) {
        reject(
          session.recovery ? changedDraft : b?.why || "The file changed or is no longer available. Open it again.",
        );
      } else if (answer.status !== 409 && answer.status !== 410) {
        // (410: its file is in the trash. What isn't sent waits, and goes once the file is back)
        if (route === "steps" && session.hasUnconfirmedEdits) session.recovery ??= session.state;
        why = b?.why || "Couldn't write this flow.";
        render();
      }
      return answer;
    } catch (e) {
      if (e instanceof SyntaxError) reject(e);
      throw e;
    } finally {
      requests--;
    }
  };
  const session = new GraphSession(
    {
      path,
      text: canonical(opened),
      window: windowId,
      ask,
      connected: () => alive,
      later: (fn, ms) =>
        window.setTimeout(() => {
          if (alive) fn();
        }, ms),
    },
    check,
    reject,
    known,
  );
  const { history } = session;

  function paint(g: LiveDocument) {
    if (!alive) return;
    if (g.board !== undefined && !readLayout(g.board)) throw Error("Invalid Board layout. Reopen this flow.");
    const next = expanded(g.flow);
    const station = applyOverrides(starter, { variables: g.variableOverrides }, null, "");
    const variables = asMatrices([...station.variables, ...(g.variables ?? [])], o.retyped);
    previous = asView(asGraph(next), variables, g.board);
    if (!same(g.board, view.board)) o.setBoard(g.board);
    if (!same(variables, view.variables)) o.setVariables(variables);
    o.setNodes(withSizes(selected(next.nodes, view.nodes), view.nodes));
    o.setEdges(selected(next.edges, view.edges));
    render();
  }
  function keep(after: LiveDocument) {
    if (session.recovery) return;
    const draft: Draft = { base: session.confirmedDocument, document: documentOf(baseline, after) };
    sessionStorage.setItem(key, JSON.stringify(draft));
    pending = true;
  }
  function send(edit: Edit) {
    keep(edit.after);
    session.edit(edit);
    render();
  }
  session.watch(() => {
    if (!alive) return;
    try {
      if (session.recovery && !same(session.state, session.recovery)) return reject(changedDraft);
      // pending also counts stranded edits awaiting keep. In that case the
      // watched state is the replacement, not the draft from this window.
      if (session.hasUnconfirmedEdits) keep(session.state);
      paint(session.state);
    } catch (e) {
      reject(e);
    }
  });
  session.subscribe((s) => {
    if (!alive) return;
    if (s.off || s.gone) return reject("Couldn't join this flow. Open it again.");
    if (!session.pending && s.head === "saved" && pending) {
      if (session.recovery && !same(session.confirmedDocument, session.recovery)) return reject(changedDraft);
      sessionStorage.removeItem(key);
      session.recovery = undefined;
      pending = false;
    }
    render();
  });
  // Poll the cursor only. DocumentSession rejoins for changed versions,
  // reconciles missing batches and handles its own outstanding receipt.
  const timer = window.setInterval(async () => {
    if (!begun || requests || dragging() || moving) return;
    if (!joined || session.status().away) return session.again();
    try {
      const answer = await ask("here", { window: windowId });
      if (answer.status !== 200 || answer.body?.version !== session.version) session.again();
    } catch {
      session.away();
    }
  }, 650);

  let begun = false;
  async function begin() {
    check(baseline.flow);
    const stored = sessionStorage.getItem(key);
    if (stored) {
      const draft = JSON.parse(stored) as Draft;
      pending = true;
      const target = shared(draft.document);
      session.recovery = target;
      if (unknownLinks(target.flow, known).length) await readLinks(target.flow);
      paint(target);
      // Earlier tabs kept just the graph as the base, with fixed variables.
      const base = "nodes" in draft.base ? { ...target, flow: draft.base } : draft.base;
      if (!same(header(draft.document), header(baseline)) || (!same(target, opened) && !same(base, opened)))
        throw new Error(changedDraft);
      if (!same(target, opened)) {
        for (const edit of recoveryEdits(opened, target, known)) session.edit(edit);
      }
    }
    if (!alive) return;
    begun = true;
    session.start();
  }
  begin().catch(reject);

  return {
    get file() {
      return file;
    },
    /** Its session, for the others' marks on the canvas (a guest's page, and the host's in a share). */
    get room() {
      return (GUEST || atShare) && alive && !moving && joined && session.status().joined && !session.status().away
        ? joined
        : undefined;
    },
    shared: atShare,
    reject,
    /** What the window goes on from, and what it shows, when it leaves this live flow: the steps the server hadn't
     *  confirmed go on the file as it is on `disk`. A file that can't be read (it is in the trash, say), or can't take
     *  them, is taken as the window last had it confirmed: its words stay, and a Save finds out what the file is by then.
     *  With `settings` also the run settings and overrides of `view`. */
    async carried(
      disk: StationFlow | undefined,
      view: StationFlow,
      settings: boolean,
    ): Promise<{ base: StationFlow; doc: StationFlow }> {
      let base = disk,
        merged: LiveDocument | undefined;
      if (disk)
        try {
          const theirs = shared(disk);
          // (a subsystem file another window placed: its inside, which the check needs)
          await readLinks(theirs.flow);
          merged = same(theirs, session.state) ? theirs : carry(session.steps, theirs, known);
          check(merged.flow);
        } catch {
          merged = undefined;
        }
      if (!base || !merged) {
        base = documentOf(baseline, session.confirmedDocument);
        merged = session.state;
      }
      const doc = documentOf(base, merged);
      if (!settings) return { base, doc };
      const overrides = { ...view.overrides, variables: merged.variableOverrides };
      return { base, doc: { ...doc, run: view.run, overrides } };
    },
    settings,
    history,
    stop,
    copy(doc: StationFlow) {
      // Save as takes this window's settings and its current canvas, plus
      // any extensions that aren't part of the editable fields.
      const {
        station: _station,
        variables: _variables,
        overrides: _overrides,
        run: _run,
        board: _board,
        ...extra
      } = baseline;
      return { ...extra, ...doc, flow: failure ? collapseLinks(doc.flow) : withSources(session.state.flow, doc.flow) };
    },
    get dirty() {
      return pending || !!failure;
    },
    /** It goes on no more: its lock stays. */
    get failed() {
      return !!failure;
    },
    get lock() {
      return (
        failure ||
        (session.recovery
          ? "Recovering the live draft"
          : moving || !session.status().joined
            ? "Joining the live flow"
            : "")
      );
    },
    get label() {
      if (failure) return "Live conflict";
      if (moving) return "Joining…";
      if (why || session.status().away) return pending ? "Not saved · retrying" : "Reconnecting";
      if (!session.status().joined) return "Joining…";
      return pending ? "Live · saving" : "Live · saved";
    },
    get detail() {
      return (
        failure ||
        why ||
        `The Flow canvas, variables and Board save live. ${windows} connected window${windows === 1 ? "" : "s"}.`
      );
    },
    discard: () => {
      stop();
      sessionStorage.removeItem(key);
    },
    update(next: View) {
      view = next;
      if (!alive || session.recovery || dragging()) return;
      resume();
      const graph = asGraph(next);
      if (unknownLinks(graph, known).length) learnInsides(known, graph); // placed or replaced here
      const current = asView(graph, next.variables, next.board);
      if (same(previous, current)) return;
      try {
        const before = session.state;
        const after = applyEdit({ before: previous, after: current }, before, false, known);
        previous = current;
        if (same(before, after)) return;
        history.add({ before, after });
        send({ before, after });
        o.edited?.();
      } catch (e) {
        // A gesture can fail before there is an encodable step. Keep that canvas too.
        if (!same(previous, current)) {
          try {
            keep(current);
          } catch (storageError) {
            return reject(storageError);
          }
        }
        reject(e);
      }
    },
    step(redo: boolean) {
      if (!alive || session.recovery) return;
      try {
        const edit = history.step(session.state, redo);
        if (!edit) return render();
        send(edit);
        paint(edit.after);
        o.edited?.();
      } catch (e) {
        reject(e);
      }
    },
    /** True when all this window shows is in the file. False when what was there as Save was asked for is, and words
     *  typed since are still on their way. Rejects when the file didn't take it. */
    async save(station?: StationRef) {
      // A linked file this window found changed or moved is nobody's edit until a Save: sent then, and no step of Undo's.
      if (alive && !session.recovery) {
        const before = session.state;
        const flow = withSources(before.flow, asGraph(view));
        if (flow !== before.flow) send({ before, after: { ...before, flow } });
      }
      stationOnSave = station;
      try {
        const { saved, movedOn, why: saveWhy } = alive ? await session.save() : { saved: false, movedOn: false };
        if (!alive || !(saved || movedOn))
          throw new Error(failure || saveWhy || why || "The live flow hasn't been saved yet.");
        if (station) baseline = { ...baseline, station };
        return !session.pending && !pending;
      } finally {
        stationOnSave = undefined;
      }
    },
  };
}

function storedDraft(key: string): Draft | null {
  try {
    return JSON.parse(sessionStorage.getItem(key) ?? "null") as Draft | null;
  } catch {
    return null;
  }
}

export function useLiveFlow(o: Options) {
  const [, refresh] = useState(0);
  const current = useRef<ReturnType<typeof start> | null>(null);
  const live = current.current?.file === o.file ? current.current : null;
  const key = draftKey(o.root, o.file?.hub, o.file?.path);
  const otherChanges = live && live.settings !== canonical(o.settings);
  // what the live flow calls back, as the window has them now
  const latest = useRef(o);
  latest.current = o;
  useLayoutEffect(() => {
    const file = o.file;
    return () => {
      // (a flow that was renamed goes on: it has the new file already)
      if (current.current && current.current.file !== file) return;
      current.current?.stop();
      current.current = null;
    };
  }, [o.file]);
  useLayoutEffect(() => {
    live?.update(o);
  }, [live, o.nodes, o.edges, o.variables, o.board]);
  // The kit stops a window when a different server answers. Its Reload
  // must open the right hub and file before offering this tab's draft.
  useLayoutEffect(() => {
    if (!live || !o.file?.hub) return;
    const url = new URL(location.href);
    const open = `${o.file.hub}:${o.file.path}`;
    url.searchParams.set("open", open);
    window.history.replaceState(window.history.state, "", url);
    const leaving = (event: PageTransitionEvent) => {
      if (!event.persisted) live.stop(true);
    };
    window.addEventListener("pagehide", leaving);
    return () => {
      window.removeEventListener("pagehide", leaving);
      const now = new URL(location.href);
      if (now.searchParams.get("open") === open) {
        now.searchParams.delete("open");
        window.history.replaceState(window.history.state, "", now);
      }
    };
  }, [live, o.file]);
  function join() {
    if (o.original && o.file?.hub && !current.current) {
      current.current = start(o, o.original, () => refresh((n) => n + 1), {
        moved: (file) => latest.current.moved(file),
        elsewhere: (shared) => latest.current.elsewhere(shared),
      });
      refresh((n) => n + 1);
    }
  }
  const step = (redo: boolean) => {
    if (!o.locked) live?.step(redo);
  };
  /** Saves what isn't saved yet of this flow as a file of its own; nothing to call when all of it is. */
  const keepDraft = () => {
    const draft = storedDraft(key);
    if (!draft) return;
    return () => {
      const text = JSON.stringify(draft.document, null, 2);
      download(`${stem(o.file?.path ?? "flow")}-draft.psf`, new Blob([text], { type: "application/json" }));
    };
  };

  return {
    live,
    join,
    keepDraft,
    dirty: live?.dirty || !!otherChanges,
    /** This flow's live session, to leave it by: its file, and what goes along (`carried`). */
    carried: (disk: StationFlow | undefined, view: StationFlow) => live!.carried(disk, view, !!otherChanges),
    /** The window goes on without this live flow, and keeps no draft of it: it has its words. */
    leave() {
      live?.discard();
      current.current = null;
      refresh((n) => n + 1);
    },
    control(project: { canJoin: () => boolean; tell: (notice: Notice) => void }, automatic = false) {
      const close = { label: "Close" };
      if (live)
        return {
          label: live.label,
          title: live.detail,
          click: () => {
            const actions: Notice["actions"] = [];
            const run = keepDraft();
            if (run) actions.push({ label: "Download draft", run });
            project.tell({
              title: live.label,
              text: [live.detail, "Use Save as to keep other changes in a separate file."],
              actions: [...actions, close],
            });
          },
        };
      if (automatic)
        return {
          label: "Joining…",
          title: "Waiting for the shared flow to finish opening",
          click: () =>
            project.tell({
              title: "Joining the flow",
              text: ["The saved flow connects automatically. Save a copy first if you have local changes."],
              actions: [close],
            }),
        };
      return {
        label: storedDraft(key) ? "Recover live draft" : "Edit live",
        title: "Share the Flow canvas and variables with other windows. Changes save automatically.",
        click: () => {
          if (o.locked || !project.canJoin())
            return project.tell({
              title: "Edit live",
              text: ["Save this flow and stop any run before joining."],
              actions: [close],
            });
          join();
        },
      };
    },
    async save(station?: StationRef) {
      if (otherChanges) throw new Error("Use Save as to keep changes outside the Flow canvas and variables.");
      return live ? live.save(station) : true;
    },
    history: {
      canUndo: !!live?.history.past.length,
      canRedo: !!live?.history.future.length,
      undo: () => step(false),
      redo: () => step(true),
    },
  };
}
