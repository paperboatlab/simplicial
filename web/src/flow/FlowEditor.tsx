// The Flow canvas (React Flow): blocks as the kit's plates and cards, wires routed square, groups and their
// levels, the selection dialog, the canvas tools, the minimap (Navigator) and the empty canvas's hint. The canvas
// state is the app's (App.tsx: it runs it, counts it and undoes it); this fills `controls` with what the menus do.
import {
  arrangeOff,
  EmptyCanvas,
  useCanvasHotkeys,
  CanvasTools,
  CanvasWires,
  CANVAS_GESTURES,
  useCanvasWires,
  WireEdge,
} from "@paperboatlab/ui/canvas";
import { pageZoom } from "@paperboatlab/ui";
import {
  Background,
  BackgroundVariant,
  MiniMap,
  Panel,
  ReactFlow,
  SelectionMode,
  useNodesInitialized,
  useReactFlow,
  useStore,
  useStoreApi,
  type Connection,
  type FitViewOptions,
  type OnEdgesChange,
  type OnNodesChange,
} from "@xyflow/react";
import {
  useCallback,
  useContext,
  useEffect,
  useLayoutEffect,
  useMemo,
  useRef,
  useState,
  type Dispatch,
  type MutableRefObject,
  type ReactNode,
  type SetStateAction,
} from "react";
import type { BlockDef, Connectors, ParamValue, TargetDef, ToolkitStatus } from "../protocol.ts";
import { FlowPeers, type Room } from "./FlowPeers.tsx";
import { Block } from "./Block.tsx";
import { flipBlock, rotateBlock } from "./blockEdits.ts";
import { blockPages, pageNodes } from "./blockPages.ts";
import { BLOCK_SIZE, useCardDrop, type Hint } from "./cardDrop.ts";
import { ConnectorsContext, GroupActions, Lock, RunStates, Tune, Vars } from "./flowContexts.ts";
import { useFlowClipboard } from "./flowClipboard.ts";
import { withBlock } from "./flowGraph.ts";
import { useFlowGroups } from "./flowGroups.ts";
import { arranged, clearWireBends, drawingOf, type Measured } from "./flowLayout.ts";
import { useFlowLevels } from "./flowLevels.ts";
import type { SubsystemCard } from "./librarySearch.ts";
import {
  commentedOutIds,
  connect,
  hasStepPorts,
  inForm,
  isBlock,
  markUses,
  missingPorts,
  portType,
  type BlockNode,
  type FlowNode,
  type Wire,
} from "./flowModel.ts";
import { Boundary, GroupBox } from "./Groups.tsx";
import { display, isFrame, isLevel, type GroupData, type GroupNode } from "./groups.ts";
import { PORT_IN } from "./portBlocks.ts";
import type { BlockAct } from "../menus.ts";
import { SelectionDialog } from "./SelectionDialog.tsx";
import { isPid } from "./tune.ts";
import { usePortDirections } from "./usePortDirections.ts";
import { freePins } from "./pins.ts";
import { faded, isStandIn, modelWires, onlySimulated } from "./standIns.ts";
import { isGhost, newPortType, wireRules } from "./wireRules.ts";

const nodeTypes = { block: Block, frame: GroupBox, boundary: Boundary };
const edgeTypes = { wire: WireEdge };
const NONE: ReadonlySet<string> = new Set();
const NO_CONNECTORS: Connectors = {};

/** What the menus and quick add do on the canvas: the same actions as its keys and the selection dialog. */
export type FlowControls = {
  copy: () => void;
  cut: () => void;
  paste: () => void;
  canPaste: () => boolean;
  selectAll: () => void;
  /** Arrange what this level shows; false when locked or already arranged. */
  arrange: () => Promise<boolean>;
  /** A new block at a point on the screen (quick add's spot), on the open level. */
  place: (def: BlockDef, at: { x: number; y: number }, params?: Record<string, ParamValue>) => void;
  fit: () => void;
  /** What can be done to the picked blocks, and doing it (Ctrl K). */
  can: Record<BlockAct, boolean>;
  act: (what: BlockAct) => void;
  /** Deletes a block and its wires, unless the Flow is locked. */
  remove: (id: string) => void;
};

type Props = {
  room?: Room;
  live?: boolean;
  blocks: BlockDef[];
  /** The station's toolkits: which blocks have a page for F1. */
  toolkits: ToolkitStatus[];
  connectors?: Connectors;
  nodes: FlowNode[];
  edges: Wire[];
  setNodes: Dispatch<SetStateAction<FlowNode[]>>;
  setEdges: Dispatch<SetStateAction<Wire[]>>;
  onNodesChange: OnNodesChange<FlowNode>;
  onEdgesChange: OnEdgesChange<Wire>;
  /** The Flow is in view: its keys work. */
  active: boolean;
  /** Show the overview map: the Flow page alone in view (Navigator). */
  minimap: boolean;
  /** The subsystem or story open on the canvas (#68); null: the top level. */
  level: string | null;
  setLevel: (level: string | null) => void;
  /** Why the flow can't be edited now (a run); "" while it can. */
  lock: string;
  /** The board the flow runs on. Absent: this computer. */
  board?: TargetDef;
  /** The board whose pins the settings list (target.ts pinBoardOf). Absent: none to go by. */
  pinBoard?: TargetDef;
  controls: MutableRefObject<FlowControls | null>;
  /** Quick add: at a point on the screen (a double-click on empty canvas), else at the cursor (`/`). */
  onQuickAdd: (at?: { x: number; y: number }) => void;
  /** Show a group's parameters (its mask). */
  onMask?: (id: string) => void;
  /** Find a linked group's missing file. */
  onLocate?: (id: string) => void;
  /** A package's subsystem dropped at a point on the screen: placed there as a copy. */
  onSubsystem?: (card: SubsystemCard, at: { x: number; y: number }) => void;
  /** A wire was let go on a port that doesn't take it: why. */
  onRefused: (why: string) => void;
  /** Room left round the flow when it is fitted (clear of the canvas tools and the run notch at its foot). */
  fit: FitViewOptions;
  /** What lies over the canvas and stays on it: the sample times' legend. */
  children?: ReactNode;
};

export function FlowEditor({
  room,
  live = false,
  blocks,
  toolkits,
  connectors = NO_CONNECTORS,
  nodes,
  edges,
  setNodes,
  setEdges,
  onNodesChange,
  onEdgesChange,
  active,
  minimap,
  level: wanted,
  setLevel,
  lock,
  board,
  pinBoard,
  controls,
  onQuickAdd,
  onMask = () => {},
  onLocate = () => {},
  onSubsystem,
  onRefused,
  fit,
  children,
}: Props) {
  const states = useContext(RunStates);
  const hoverVar = useContext(Vars).hover;
  const tuning = useContext(Tune);
  const paged = useMemo(() => pageNodes(blockPages(toolkits)), [toolkits]);
  // ---- Levels (#68): a subsystem or story opens on the canvas; the way back is the breadcrumb ----
  const { level, go, path, up } = useFlowLevels(wanted, setLevel, nodes, setNodes, setEdges);
  // Which wires may join which ports, and the type a new one takes.
  const rules = wireRules(
    nodes,
    connectors,
    blocks.some((b) => b.type === PORT_IN),
  );
  const { defOf } = rules;
  const shown = display(nodes, edges, (node, port, side) => portType(defOf(node), port, side) ?? "signal", level);
  const shownIds = new Set(shown.nodes.filter((n) => !n.hidden).map((n) => n.id));
  const { actions, stateOf, canGroup, canFrame, canStory, group } = useFlowGroups(
    nodes,
    edges,
    blocks,
    shownIds,
    setNodes,
    setEdges,
    live,
  );
  const { screenToFlowPosition, deleteElements, fitView, getNodes, getNodesBounds } = useReactFlow();

  // ---- Fit once the cards have a size (an early fit measures one card and zooms to the cap), and again
  // when the canvas changes size (another view mode, a drawer opened) ----
  const initialized = useNodesInitialized();
  const fitted = useRef(false);
  useLayoutEffect(() => {
    fitted.current = false; // another level: fit its own contents
  }, [level]);
  useEffect(() => {
    if (!initialized || fitted.current) return;
    fitted.current = true;
    void fitView({ ...fit, duration: 200 });
  }, [initialized, fitView, fit, level]);
  const wrap = useRef<HTMLDivElement>(null);
  const fitRef = useRef(fit);
  fitRef.current = fit;
  useEffect(() => {
    const el = wrap.current;
    if (!el) return;
    let t = 0;
    let size = "";
    const ro = new ResizeObserver(([e]) => {
      const now = `${Math.round(e.contentRect.width)}x${Math.round(e.contentRect.height)}`;
      if (now === size || !e.contentRect.width) return;
      const first = !size;
      size = now;
      if (first) return;
      window.clearTimeout(t);
      t = window.setTimeout(() => void fitView({ ...fitRef.current, duration: 200 }), 160); // once the slide or the drawer has settled
    });
    ro.observe(el);
    return () => (ro.disconnect(), window.clearTimeout(t));
  }, [fitView]);

  const store = useStoreApi();
  /** Whether all that is drawn shows in the canvas. */
  const allInView = useCallback(() => {
    const { width, height, transform } = store.getState();
    const [left, top, zoom] = transform;
    const box = getNodesBounds(getNodes().filter((n) => !n.hidden));
    const [x, y] = [left + box.x * zoom, top + box.y * zoom];
    return x >= -1 && y >= -1 && x + box.width * zoom <= width + 1 && y + box.height * zoom <= height + 1;
  }, [store, getNodes, getNodesBounds]);
  // of an Arrange applied with all of the drawing in view: looked at again once its new places are on the canvas
  const arrangedInView = useRef(false);
  // biome-ignore lint/correctness/useExhaustiveDependencies: `nodes` is when there is something new to look at
  useEffect(() => {
    if (!arrangedInView.current) return;
    arrangedInView.current = false;
    // a moment later: a frame whose size changed is measured by then
    window.setTimeout(() => {
      if (!allInView()) void fitView({ ...fit, duration: 200, maxZoom: 1.2 });
    }, 30);
  }, [nodes, allInView, fitView, fit]);
  const latest = useRef({ nodes, edges, level, shown, lock });
  latest.current = { nodes, edges, level, shown, lock };
  const measured: Measured = (id) => {
    const n = store.getState().nodeLookup.get(id);
    const { width, height } = n?.measured ?? {};
    if (!width || !height) return;
    const ports = (["source", "target"] as const).flatMap((end) =>
      (n!.internals.handleBounds?.[end] ?? []).map((h) => ({
        id: h.id ?? "",
        dir: end === "source" ? ("out" as const) : ("in" as const),
        side: h.position,
        x: h.x + h.width / 2,
        y: h.y + h.height / 2,
      })),
    );
    return { width, height, ports };
  };
  const arranging = useRef(false);
  // One state update makes the whole arrangement one undo step (#103). The kit works it out off the page's thread, so
  // the answer goes on the drawing it was asked about or on none: another person of a shared hub may have changed it.
  const arrange = async (): Promise<boolean> => {
    if (lock || arranging.current) return false;
    const drawing = drawingOf(latest.current.shown, measured);
    arranging.current = true;
    try {
      const answer = await arrangeOff(drawing);
      const now = latest.current;
      if (!answer || now.lock || JSON.stringify(drawingOf(now.shown, measured)) !== JSON.stringify(drawing))
        return false;
      const next = arranged(now.nodes, answer);
      if (next === now.nodes) return false;
      // The blocks moved under the wires: the bends dragged for their old places no longer fit.
      const nextEdges = clearWireBends(now.edges, new Set(now.shown.edges.map((e) => e.id)));
      latest.current = { ...now, nodes: next, edges: nextEdges };
      // the view is the user's: fitted only where this pushes a drawing that was all in view out of it
      arrangedInView.current = allInView();
      setNodes(next);
      if (nextEdges !== now.edges) setEdges(nextEdges);
      return true;
    } finally {
      arranging.current = false;
    }
  };
  // ---- Copy, cut and paste: Ctrl C / X / V on the Flow page, except while typing ----
  const { copied, copySelected, pasteCopied, duplicateSelected } = useFlowClipboard(
    store,
    latest,
    setNodes,
    setEdges,
    !lock,
  );

  usePortDirections(wrap);

  // ---- Several at once: Ctrl-drag on empty canvas draws a box; the dialog acts on it (#54) ----
  const [busy, setBusy] = useState(false); // dragging blocks or the box: the dialog waits
  const pickedNodes = shown.nodes.filter((n) => n.selected && !n.hidden);
  const pickedBlocks = pickedNodes.filter(isBlock);
  const pickedWires = shown.edges.filter((w) => w.selected);
  const pickedFrames = pickedNodes.filter(isFrame);
  const kept = pickedNodes.filter((n) => isBlock(n) && n.data.def.linked).length; // linked blocks aren't deleted
  const many = pickedNodes.length > 0; // a block or group, with or without wires (wires alone have ×)
  const pid = pickedNodes.length === 1 && pickedBlocks.length === 1 ? pickedBlocks[0] : undefined;
  const allCommented = pickedBlocks.length > 0 && pickedBlocks.every((b) => b.data.commented);
  // A story is one step of a Step flow: offered where a step block or a story is on the sheet.
  const stepFlow = nodes.some(
    (n) => !n.parentId && (isBlock(n) ? hasStepPorts(inForm(n.data.def, n.data.params)) : n.data.kind === "story"),
  );

  const toggleComment = (mode: "out" | "through" = "out") => {
    if (pickedBlocks.length === 0 || lock) return;
    const shouldComment =
      !allCommented || (mode === "through" && pickedBlocks.some((b) => b.data.commentMode !== "through"));
    const ids = new Set(pickedBlocks.map((b) => b.id));
    setNodes((ns) =>
      ns.map((n) =>
        !ids.has(n.id) || !isBlock(n)
          ? n
          : {
              ...n,
              data: { ...n.data, commented: shouldComment || undefined, commentMode: shouldComment ? mode : undefined },
            },
      ),
    );
  };

  // The dialog floats above the selection, or below it when the selection is at the top of the canvas.
  const pickedIds = pickedNodes.map((n) => n.id).join(",");
  const roomAbove = useStore((st) => {
    const [, ty, zoom] = st.transform;
    let top = Infinity;
    for (const id of pickedIds ? pickedIds.split(",") : []) {
      const n = st.nodeLookup.get(id);
      if (n) top = Math.min(top, n.internals.positionAbsolute.y * zoom + ty);
    }
    return top > 64;
  });
  const deselect = () => {
    setNodes((ns) => (ns.some((n) => n.selected) ? ns.map((n) => (n.selected ? { ...n, selected: false } : n)) : ns));
    setEdges((ws) => (ws.some((w) => w.selected) ? ws.map((w) => (w.selected ? { ...w, selected: false } : w)) : ws));
  };
  const selectAll = () => {
    setNodes((ns) => ns.map((n) => (shownIds.has(n.id) && !n.selected ? { ...n, selected: true } : n)));
    setEdges((ws) =>
      ws.map((w) => (shownIds.has(w.source) && shownIds.has(w.target) && !w.selected ? { ...w, selected: true } : w)),
    );
  };
  const removePicked = () => {
    if (lock) return;
    void deleteElements({
      nodes: pickedNodes.map((n) => ({ id: n.id })),
      edges: pickedWires.map((w) => ({ id: w.id })),
    });
  };

  const turn = (edit: (n: BlockNode) => FlowNode) => {
    if (pickedBlocks.length === 0 || lock) return;
    const ids = new Set(pickedBlocks.map((b) => b.id));
    setNodes((ns) => ns.map((n) => (!ids.has(n.id) || !isBlock(n) ? n : edit(n))));
  };
  const [help, setHelp] = useState(false);
  // Esc is the canvas's while it has something for it: its help, a wire being drawn, a selection, or a level to leave.
  // Else it is the page's: a run's Stop (pageKeys.ts). A menu of the selection's own keys closes first, and takes this one.
  const escape = () => {
    if (document.querySelector(".sel-pop")) return false;
    const { connection, connectionClickStartHandle } = store.getState();
    if (help) setHelp(false);
    else if (connection.inProgress || connectionClickStartHandle) store.setState({ connectionClickStartHandle: null });
    // once this key is done with: else React Flow's own handler on a focused block selects it again
    else if (many || pickedWires.length > 0) setTimeout(deselect);
    else if (level) go(up);
    else return false;
    return true;
  };

  useCanvasHotkeys(
    {
      hasSelection: (many || pickedWires.length > 0) && !lock,
      onInsert: () => onQuickAdd(),
      onRotateCW: () => turn((n) => rotateBlock(n, true)),
      onRotateCCW: () => turn((n) => rotateBlock(n, false)),
      onFlipH: () => turn((n) => flipBlock(n, "x")),
      onFlipV: () => turn((n) => flipBlock(n, "y")),
      onDuplicate: () => void duplicateSelected(),
      onDelete: removePicked,
      onComment: () => toggleComment("out"),
      onBypass: () => toggleComment("through"),
      onSelectAll: selectAll,
      onEscape: escape,
      onHelp: () => setHelp((h) => !h),
    },
    active,
  );

  const place = (def: BlockDef, screen: { x: number; y: number }, params?: Record<string, ParamValue>) => {
    if (lock) return;
    const at = screenToFlowPosition(screen);
    const spot = { x: at.x - BLOCK_SIZE.w / 2, y: at.y - 16 };
    // a block for a pin comes on one nothing else has
    setNodes((ns) => withBlock(ns, def, spot, level, live, { ...freePins(def, ns, pinBoard), ...params })[0]);
  };
  controls.current = {
    copy: () => void copySelected(false),
    cut: () => void copySelected(true),
    paste: () => void pasteCopied(),
    canPaste: () => copied.current !== null,
    selectAll,
    arrange,
    place,
    fit: () => void fitView({ ...fit, duration: 200 }),
    can: {
      comment: pickedBlocks.length > 0,
      bypass: pickedBlocks.length > 0,
      subsystem: canGroup,
      frame: canFrame,
    },
    act: (what) => {
      if (what === "comment" || what === "bypass") toggleComment(what === "comment" ? "out" : "through");
      else if (!lock) group(what === "frame" ? "visual" : "subsystem");
    },
    remove: (id) => void (lock || deleteElements({ nodes: [{ id }] })),
  };
  useEffect(() => () => void (controls.current = null), [controls]);

  // A dragged card: plan what dropping it here would do, show that, and do it on drop.
  const { hint, setHint, onDragOver, onDrop } = useCardDrop(
    wrap,
    nodes,
    edges,
    level,
    defOf,
    setNodes,
    setEdges,
    screenToFlowPosition,
    live,
    onSubsystem,
  );
  // ---- The wires: the kit routes and draws them, pulls, branches and moves them; here, what that does to the flow ----
  const commentedOut = useMemo(() => commentedOutIds(nodes), [nodes]);
  const missing = useMemo(() => missingPorts(nodes, edges), [nodes, edges]);
  // on a board, what its program has none of is faded: blocks that only a simulation has, and their wires
  const simulated = useMemo(() => (board ? onlySimulated(nodes, edges) : NONE), [board, nodes, edges]);
  const ofModel = useMemo(() => (board ? modelWires(nodes, edges) : NONE), [board, nodes, edges]);
  const inserting = hint?.plan.kind === "insert" ? hint.plan.wire.id : null;
  const make = (shownC: Connection) => {
    const c = rules.real(shownC);
    if (isGhost(c)) return actions.addPort(c, newPortType(c, rules.wireType, defOf));
    setEdges((ws) => connect(ws, c, rules.wireType(c)));
  };
  const wires = useCanvasWires<Wire>({
    edges: shown.edges,
    followed: edges, // a closed group's blocks have the wires, not the group
    wire: (w) => ({
      kind: rules.drawnType(w),
      bends: w.data?.points,
      look: [
        w.id === inserting && "lit",
        ([w.source, w.target].some((n) => commentedOut.has(n) || simulated.has(n)) || ofModel.has(w.id)) &&
          "wire-commented",
        isStandIn(w, defOf) && "wire-stand-in",
        (missing.has(`${w.source}:${w.sourceHandle}`) || missing.has(`${w.target}:${w.targetHandle}`)) &&
          "wire-missing",
      ]
        .filter(Boolean)
        .join(" "),
    }),
    check: rules.check,
    refused: onRefused,
    locked: !!lock,
    make,
    move: (old, shownC) => {
      const c = rules.real(shownC);
      if (isGhost(c)) {
        setEdges((ws) => ws.filter((w) => w.id !== old.id));
        return actions.addPort(c, old.data?.type ?? "signal");
      }
      setEdges((ws) =>
        connect(
          ws.filter((w) => w.id !== old.id),
          c,
          rules.wireType(c),
        ),
      );
    },
    bend: (edge, bends) =>
      setEdges((ws) =>
        ws.map((w) => (w.id === edge.id ? { ...w, data: { type: "signal", ...w.data, points: bends } } : w)),
      ),
    remove: (edge) => void deleteElements({ edges: [{ id: edge.id }] }),
  });
  const box = wrap.current?.getBoundingClientRect();
  // a point of the window as a place in the canvas's box, which stands in the page's own px (kit theme/scale.ts)
  const rel = (x: number, y: number) => ({
    x: (x - (box?.left ?? 0)) / pageZoom(),
    y: (y - (box?.top ?? 0)) / pageZoom(),
  });
  const editable = !lock;
  // React Flow hands these to every block: one that is new at a render draws them all again, at each move of a drag. So
  // they stay the same from one render to the next, and new overview colours come only with what a run said
  const enter = useRef(go);
  enter.current = go;
  const onNodeDoubleClick = useCallback((_: unknown, n: FlowNode) => {
    if (isLevel(n as GroupNode)) enter.current(n.id);
  }, []);
  // Words, not colours, tell kinds apart in the overview: grey blocks, groups as outlines, the accent for running, red
  // for failed
  const overviewFill = useCallback(
    (n: FlowNode) =>
      n.type === "frame" && (n.data as GroupData).kind === "visual"
        ? "transparent"
        : states.failed.has(n.id)
          ? "var(--danger)"
          : states.active.has(n.id)
            ? "var(--accent)"
            : "var(--line-strong)",
    [states],
  );
  const overviewStroke = useCallback(
    (n: FlowNode) =>
      states.failed.has(n.id) ? "var(--danger)" : states.active.has(n.id) ? "var(--accent)" : "var(--line-strong)",
    [states],
  );

  return (
    <GroupActions.Provider value={{ ...actions, enter: go, stateOf, mask: onMask, locate: onLocate }}>
      <Lock.Provider value={lock}>
        <CanvasWires wires={wires}>
          <ConnectorsContext.Provider value={connectors}>
            <div
              className={`flow-canvas${lock ? " locked" : ""}`}
              {...wires.canvas}
              ref={wrap}
              onDoubleClick={(e) => {
                // Empty canvas only: not a block, a wire, a port or a control, nor under the sample times'
                // legend, which lets clicks through.
                const t = e.target as Element;
                const legend = wrap.current?.querySelector(".sample-legend")?.getBoundingClientRect();
                const underIt =
                  !!legend &&
                  e.clientX >= legend.left &&
                  e.clientX <= legend.right &&
                  e.clientY >= legend.top &&
                  e.clientY <= legend.bottom;
                if (
                  !lock &&
                  !underIt &&
                  !t.closest(
                    ".react-flow__node, .react-flow__edge, .react-flow__handle, .react-flow__panel, .react-flow__minimap, button, input, select, textarea",
                  )
                )
                  onQuickAdd({ x: e.clientX, y: e.clientY });
              }}
              onDragOver={(e) => !lock && onDragOver(e)}
              onDragLeave={(e) => !wrap.current?.contains(e.relatedTarget as globalThis.Node | null) && setHint(null)}
              onDrop={(e) => !lock && onDrop(e)}
            >
              <ReactFlow
                nodes={faded(paged(markUses(shown.nodes, nodes, hoverVar)), simulated, board?.short ?? "")}
                edges={shown.edges}
                nodeTypes={nodeTypes}
                edgeTypes={edgeTypes}
                onNodesChange={onNodesChange}
                onEdgesChange={onEdgesChange}
                {...wires.flow}
                nodesDraggable={editable}
                deleteKeyCode={null} // the canvas's own keys delete (useCanvasHotkeys), once, and not during a run
                multiSelectionKeyCode={["Control", "Meta"]}
                selectionKeyCode={["Control", "Meta"]} // Ctrl-drag on the canvas draws a box…
                selectionMode={SelectionMode.Partial} // …and picks every block it touches; a plain drag pans
                panActivationKeyCode={null} // Space belongs to the station (Key blocks)
                onNodeDoubleClick={onNodeDoubleClick}
                onNodeDragStart={() => setBusy(true)}
                onNodeDragStop={() => setBusy(false)}
                onSelectionDragStart={() => setBusy(true)}
                onSelectionDragStop={() => setBusy(false)}
                onSelectionStart={() => setBusy(true)}
                onSelectionEnd={() => setBusy(false)}
                zoomOnDoubleClick={false} // double-click is quick add
                minZoom={0.2}
                fitView
                fitViewOptions={fit}
                proOptions={{ hideAttribution: true }}
              >
                <Background variant={BackgroundVariant.Dots} gap={16} size={1.2} color="var(--dots)" />
                {level && (
                  <LevelCrumbs
                    level={level}
                    path={path}
                    go={go}
                    lock={lock}
                    rename={(id, label) => actions.update(id, { label })}
                  />
                )}
                {minimap && (
                  <MiniMap
                    pannable
                    zoomable
                    ariaLabel="Overview of the flow: click or drag to move the view"
                    nodeColor={overviewFill}
                    nodeStrokeColor={overviewStroke}
                    nodeStrokeWidth={2}
                    nodeBorderRadius={2}
                    maskColor="color-mix(in srgb, var(--surface-sunken) 55%, transparent)"
                    maskStrokeColor="var(--line-ink)"
                    maskStrokeWidth={1}
                  />
                )}
                {room && active && (
                  <FlowPeers
                    key={JSON.stringify([room.session, level])}
                    room={room}
                    level={level}
                    wrap={wrap}
                    selection={[
                      ...shown.nodes.filter((n) => n.selected && !n.hidden).map((n) => n.id),
                      ...pickedWires.map((w) => "wire:" + w.id),
                    ]}
                  />
                )}
                <CanvasTools gestures={GESTURES} fit={fit} open={help} onOpen={setHelp} />
                <SelectionDialog
                  pickedNodes={pickedNodes}
                  pickedBlocks={pickedBlocks}
                  pickedWires={pickedWires}
                  pickedFrames={pickedFrames}
                  isVisible={many && !busy}
                  roomAbove={roomAbove}
                  allCommented={allCommented}
                  kept={kept}
                  canGroup={canGroup}
                  canFrame={canFrame}
                  canStory={canStory && stepFlow}
                  lock={lock}
                  tune={
                    pid && !pid.data.missing && isPid(pid.data.def)
                      ? { on: tuning.id === pid.id, toggle: () => tuning.toggle(pid.id) }
                      : undefined
                  }
                  toggleComment={toggleComment}
                  removePicked={removePicked}
                  group={(kind) => !lock && group(kind)}
                  ungroup={(id) => !lock && actions.ungroup(id)}
                />
              </ReactFlow>
              {shown.nodes.length === 0 && <EmptyCanvas />}
              {hint && <DropHint hint={hint} rel={rel} />}
              {children}
            </div>
          </ConnectorsContext.Provider>
        </CanvasWires>
      </Lock.Provider>
    </GroupActions.Provider>
  );
}

/** Where you are when a subsystem or story is open (#68): click a level to go back up; this one's name is editable. */
function LevelCrumbs({
  level,
  path,
  go,
  rename,
  lock,
}: {
  level: string;
  path: GroupNode[];
  go: (to: string | null) => void;
  rename: (id: string, label: string) => void;
  lock: string;
}) {
  return (
    <Panel
      position="top-left"
      className="crumbs"
      aria-label="Where you are: click a level to go back up (Alt ↑ or Esc goes up one)"
    >
      <button type="button" className="crumb" onClick={() => go(null)}>
        Flow
      </button>
      {path.map((g) => (
        <span key={g.id} className="crumb-step">
          <span className="crumb-sep">›</span>
          {g.id === level ? (
            <input
              className="crumb-here nodrag"
              value={g.data.label}
              disabled={!!lock}
              size={Math.max(4, g.data.label.length)}
              aria-label={`Rename this ${g.data.kind}`}
              onChange={(e) => rename(g.id, e.target.value)}
            />
          ) : (
            <button type="button" className="crumb" onClick={() => go(g.id)}>
              {g.data.label}
            </button>
          )}
        </span>
      ))}
      <span className="crumb-kind">{path[path.length - 1]?.data.kind}</span>
    </Panel>
  );
}

/** What dropping the dragged card would do: an outline where it goes, or a line to the port it would join. */
function DropHint({ hint, rel }: { hint: Hint; rel: (x: number, y: number) => { x: number; y: number } }) {
  const at = rel(hint.x, hint.y);
  return (
    <div className="drop-hint" aria-live="polite">
      {hint.plan.kind === "place" && (
        <div
          className="drop-outline"
          style={{ left: at.x - BLOCK_SIZE.w / 2, top: at.y - 16, width: BLOCK_SIZE.w, height: BLOCK_SIZE.h }}
        />
      )}
      {hint.plan.kind === "port" &&
        (() => {
          const h = rel(hint.plan.hx, hint.plan.hy);
          return (
            <svg className="drop-wire">
              <line x1={h.x} y1={h.y} x2={at.x} y2={at.y} />
              <circle cx={h.x} cy={h.y} r={5} />
            </svg>
          );
        })()}
      {/* beside the pointer, or as near as the canvas has room for all of it */}
      <div className="drop-says" style={{ top: `min(${at.y + 18}px, 100% - 24px)` }}>
        <i style={{ flexBasis: at.x + 14 }} />
        <span className="drop-label">{hint.label}</span>
      </div>
    </div>
  );
}

/** What the canvas does with a pointer and keys (its ? key): every canvas's, then the Flow's own. */
export const GESTURES: [string, string][] = [
  ...CANVAS_GESTURES,
  ["Branch a wire", "`Ctrl`-drag or right-drag it to an input · or drag again from the output"],
  ["Act on a selection", "The dialog above it: comment, group, delete"],
  ["Inspect · edit a block", "Double-click its plate: the card floats over it · `Esc` or a click away closes it"],
  ["Unfold on the canvas", "unfold in the card's head (fold puts the plate back); what it covers moves aside"],
  ["Open a group", "Double-click it · `Alt ↑` or `Esc` comes back"],
  ["A subsystem's ports", "Add an In or Out block inside it · or drop a wire on its dashed + port"],
  ["Help", "`?` shows this list"],
];
