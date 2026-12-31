// Simplicial's page (agent-docs/rebrand/apps/simplicial): the bar (lockup, menus, the workspace well, the view
// mode, the Console and Panels keys: Bar.tsx), the page rail in Navigator, the three pages laid out by the view
// mode, the Variables card, the run notch, the Console window, the floating search and Settings (SettingsWindow.tsx: the theme is there). The parts are the kit's
// (@paperboatlab/ui); the station speaks paperboat/0 (engine.ts). Until a station says hello: the splash, and
// once the first try finds none, Choose a station over it (StationPicker.tsx).
// The Flow canvas (flow/FlowEditor.tsx) edits the nodes and wires held here: a run sends them, undo steps them; its Add block
// opens the block library (flow/BlockLibrary.tsx), `/` quick add at the cursor. The
// Board (board/Board.tsx, the kit's) shows an instrument for each monitor block among them, laid out by the flow's
// layout (kept in its .psf) or the station's.
// Background news (the station lost and back, a run's fault) comes as toasts (news.ts), kept by the bar's
// Notifications key.
// The one file workflow (plans/2026-11-26_11-05_one_file_workflow.md): Simplicial works in a folder or a hub (the page's
// server keeps which, hubs.ts); the bar's well after the menu bar names it, the File menu is the kit's, and with no flow
// open the station page (StationPage.tsx: the Start area) fills the bay. In a hub, Open and Save as are our picker over it; outside one, the system's dialogs in a
// Paperboat window (`shell()`), else a typed path and a download. Recent and the theme are the store every app shares.
import {
  describe,
  download,
  AskDialog,
  type Ask,
  Banner,
  CommandLine,
  ConsoleWindow,
  DocsScope,
  HelpScope,
  ExampleBanner,
  Key,
  PageRail,
  Search,
  Split,
  Toasts,
  exampleCommands,
  exampleFromUrl,
  exampleFooter,
  firstSteps,
  settingItems,
  usePaperboatRows,
  examplePackage,
  typeLine,
  useEngineNotices,
  useFocusMode,
  usePanelFit,
  usePanelWidth,
  useScale,
  useShortcuts,
  useTheme,
  useToasts,
  pageZoom,
  maxSize,
  readStored,
  writeStored,
  valueText,
  hubsWindow,
  type NotchHandle,
  type SearchItem,
  type Theme,
  type Toast,
} from "@paperboatlab/ui";
import { checkSaveBindings, renameDefinitions, renameBindings } from "./flow/variableBindings.ts";
import { canonical } from "./flow/liveGraph.ts";
import { useLiveFlow } from "./flow/liveFlow.ts";
import { keepPlace, lockTakes } from "./keptPlace.ts";
import { engineListen, forGuest, listListen, makeMachine } from "./engineNotices.ts";
import { useScreenshot } from "@paperboatlab/ui/annotate";
import {
  Morph,
  ServerGone,
  useSettings,
  WorkspaceWell,
  baseName,
  fileMenu,
  hubCommands,
  recentFor,
  reloadAt,
  recentMenu,
  shell,
  tilde,
  type Opening,
  type RecentEntry,
  type LoadedSettings,
  type Workspace,
} from "@paperboatlab/ui/workspace";
import { useEdgesState, useNodesState, useReactFlow, type FitViewOptions } from "@xyflow/react";
import {
  startTransition,
  useCallback,
  useEffect,
  useMemo,
  useReducer,
  useRef,
  useState,
  type CSSProperties,
} from "react";
import { BoardPanel } from "./board/BoardPanel.tsx";
import { dropBrowserLayout, openingLayout, useBoardLayout } from "./board/boardLayout.ts";
import { boardPicture } from "./board/boardPicture.ts";
import { asRun, leftOut, type Stood, stoodAt } from "./board/asRun.ts";
import { monitorIdsOf, useBoardWiring } from "./board/boardWiring.ts";
import { consoleLines, goingRun, nameOf, someoneElses, useEngine } from "./engine.ts";
import { flowKeys } from "./flowRuns.ts";
import { runSpan, thinNote } from "./replay.ts";
import { restartWaits, useNews } from "./news.ts";
import { APP, GUIDE_ITEMS, HELP, docsAt, docsWindow, failed as failure, news, openDocs, toast } from "./docs.ts";
import { say, type MessageId, type Values } from "./messages.ts";
import { guestExampleCommands } from "./guestExamples.ts";
import { BlockDrawing, BlockMark, ChosenPage } from "./flow/BlockDrawing.tsx";
import { blockPages } from "./flow/blockPages.ts";
import { addableBlocks, blockItems, FIRST, pickedOn, type Placing, searchItems, waitingBlocks } from "./searchItems.ts";
import { useBlockAfterInstall } from "./blockAfterInstall.ts";
import { StationPicker, useStations } from "./StationPicker.tsx";
import { StationPage } from "./StationPage.tsx";
import {
  flowsOnPackage,
  flowsOnScratchpad,
  openFirst,
  providesOf,
  SCRATCHPAD_LINE,
  SCRATCHPAD_NAME,
  type FlowItem,
} from "./stationPage.ts";
import { importedWhere, readPicked, stationInHub, stationWords, type Picked } from "./importFlow.ts";
import {
  bindable,
  keptByObjects,
  liveOf,
  renameBetween,
  renamedIn,
  renamedKept,
  renamedObjects,
  restoredObjects,
  usedAnew,
  variableLock,
  withObjects,
} from "./variableEdits.ts";
import { Variables } from "./Variables.tsx";
import { StationPanel, useStationView } from "./station/StationPanel.tsx";
import {
  openStation,
  ownStation,
  remember,
  sameRunningStation,
  connectedSharedScratchpad,
  stationPortOf,
  stationUrl,
  type Found,
} from "./stations.ts";
import { useCanvasSync } from "./flow/canvasSync.ts";
import { asMatrices, goneNote, matrixNames, readReplaced, withMatrices } from "./flow/replaced.ts";
import { useRunMarks } from "./flow/runMarks.ts";
import type { FlowControls } from "./flow/FlowEditor.tsx";
import { SavedAt } from "./flow/flowContexts.ts";
import { FlowPanel } from "./flow/FlowPanel.tsx";
import { selectOnly, shownLevel } from "./flow/pickBlock.ts";
import { BlockLibrary } from "./flow/BlockLibrary.tsx";
import { hubCards, packageNames, subsystemCards, type SubsystemCard } from "./flow/librarySearch.ts";
import { filledIn, toFlow, toGraph } from "./flow/flowGraph.ts";
import { MaskDialog } from "./flow/MaskDialog.tsx";
import { resolveMasks } from "./flow/pss.ts";
import { isPid, type Took, unseenIn } from "./flow/tune.ts";
import { TuneWindow } from "./flow/TuneWindow.tsx";
import { MAKE_LABEL, MAKE_WHY } from "./make.ts";
import { collapseLinks, resolveLinks } from "./flow/pssLinks.ts";
import { canArrangeFlow } from "./flow/flowLayout.ts";
import { isBlock, type FlowNode, type Wire } from "./flow/flowModel.ts";
import { fileItems, NO_STATION, PAGES, PANES, registry, RUNNING, type Page, type Pane } from "./menus.ts";
import {
  besidePath,
  buildProject,
  diff,
  keptParts,
  opened as onStarter,
  relPath,
  stationOf,
  type Misfit,
} from "./project.ts";
import { useProject } from "./projectSession.ts";
import { SETTING_PAGES, SettingsWindow } from "./SettingsWindow.tsx";
import { RunNotch } from "./RunNotch.tsx";
import { RunSettingsDialog } from "./RunSettingsDialog.tsx";
import { type Control, controlsOf } from "./uploadControls.ts";
import { UploadDialog } from "./UploadDialog.tsx";
import { ENGINE } from "./runSettings.ts";
import { lastWindow, toAnotherApp } from "./serverWindow.ts";
import { emulatedState, pinBoardOf, targetOf } from "./target.ts";
import { useTargetWatch } from "./useTargetWatch.ts";
import { useMissingBoard } from "./useMissingBoard.ts";
import { missingWell, overFlow, programKey, runsAlone, wellOf, withoutCommand } from "./targetRun.ts";
import type { TargetControls } from "./TargetWell.tsx";
import { useLeft } from "./useLeft.ts";
import { changed, solverOf } from "./runSettings.ts";
import { onPins } from "./behindPins.ts";
import type { PinChoice } from "./BehindPins.tsx";
import { SaveResultsDialog, type SaveResultsAsk } from "./SaveResultsDialog.tsx";
import { savedText, whyNoResults, type ResultsChoice } from "./saveResults.ts";
import { fidelity, runTakes } from "./runNotch.ts";
import { Toolkits } from "./Toolkits.tsx";
import {
  FLOW_EXISTS,
  clearRecent,
  writeFlowText,
  listSubsystems,
  hubSubsystems,
  findStation,
  getWorkspace,
  listedAt,
  listHub,
  listHubs,
  installPackage,
  manageRuntimes,
  openApps,
  packagePlan,
  paperboatList,
  postPresence,
  pssFiles,
  readFlow,
  rootOf,
  sameRoot,
  runningStations,
  saveResults,
  settingsIO,
  setWorkspace,
  PAGE_SERVER,
  stationLog,
  stem,
  TYPES,
  writeFlow,
  UnconfirmedWrite,
  writeShot,
  stationIn,
  type Finding,
  type OpenedFile,
  type Place,
  type Running,
  type Root,
  type HubEntry,
  type Served,
} from "./hubs.ts";
import {
  apartNote,
  exportedAgain,
  fromSearch,
  lookedList,
  movedNote,
  openedChanged,
  refOf,
  sameStationReference,
  sharedStation,
  sharedPackage,
  stationWhere,
  packCommand,
  unpackagedStation,
  named,
  otherWay,
  told,
  toldApart,
  toSearch,
  versionNote,
  type Note,
} from "./stationLink.ts";
import type { Graph, Measure, RunSettings, StationFlow, StationFlow0, StationRef } from "./protocol.ts";
import type { Dialog as PageDialog } from "./state/dialogs.ts";
import { drawersOf } from "./state/layout.ts";
import { LOOK_W, PAGES_MIN, rowOf, VARS_W } from "./windowLayout.ts";
import { editLock, linkedLock, NOT_STARTED_HERE, READ_ONLY, whyNoRun } from "./locks.ts";
import { Review } from "./Review.tsx";
import { QuickAdd } from "./QuickAdd.tsx";
import { ProjectNotice } from "./ProjectNotice.tsx";
import { StationSplash } from "./StationSplash.tsx";
import { WorkflowDialogs } from "./WorkflowDialogs.tsx";
import { UnsavedAsk, useCloseAsk, useGuard } from "./unsaved.tsx";
import { AboutWindow } from "./AboutWindow.tsx";
import { Bar } from "./Bar.tsx";
import { useStationStart } from "./stationStart.ts";
import { useExampleOffer } from "./exampleOffer.ts";
import { useExampleCopy } from "./exampleCopy.ts";
import { usePageKeys } from "./pageKeys.ts";
import { useRunKeys } from "./runKeys.ts";
import { useServedFlow } from "./servedFlow.ts";
import { useOpenOnStart } from "./openOnStart.ts";
import {
  cantFindNotice,
  hostStationNotice,
  notThisNotice,
  openStationNotice,
  otherStationNotice,
  startedOtherNotice,
} from "./flowNotices.ts";
import { useWorkspace } from "./workspace.ts";
import { GUEST, APP_BASE, hubData, hubPage, onOut, type Out } from "./hubs.ts";
import { TakenOut } from "./TakenOut.tsx";
import { GoneBanner } from "@paperboatlab/ui/files";
import { folderOf } from "@paperboatlab/ui/hub";
import { useSharedHub, HubPeople } from "@paperboatlab/ui/workspace";
import { DocsWindow } from "@paperboatlab/ui/reader";
import { People } from "./People.tsx";
import { useHubPresence, filePeopleMap, WINDOW_ID } from "./presence.ts";
import { useHubFiles } from "./hubFiles.tsx";
import { apartFrom, downloadable, saveName, writtenRef } from "./saving.ts";
import type { Waiting } from "./stationRouting.ts";
import { stationSwitch } from "./stationSwitch.ts";
import { againForPort, askRun, changedFiles, forgetRun, takeRun, waitsShort, wasAsked, whyFor } from "./waits.ts";
import { useFileNeeds } from "./fileNeeds.tsx";
import { useSubsystemFiles } from "./flow/subsystemFiles.tsx";
import { useLayout, usePage, useWorkflow } from "./state/page.tsx";

/** What the address asks for (stationLink.ts): the station, a flow to open on it (`?open=`), or the flow without one. */
const address = fromSearch(location.search);
/** A folder inside the hub, which the window opens as a window on that folder does: a copy of an example there. The
 *  page server names it as it names a file, with a slash at its end (`?open=:<folder>/`). */
const INSIDE = address.open && !address.open.hub && address.open.path.endsWith("/") ? address.open.path : "";
const requested = INSIDE ? { ...address, open: undefined } : address;
/** The port of this window's own scratchpad: its page server's, or its hub's (data-station, page_server.cpp). */
const stationPort = document.documentElement.dataset.station;
const OPENING = GUEST
  ? {
      ...requested,
      start: undefined,
      station: stationPort ? `${APP_BASE}/ws/station/${stationPort}` : undefined,
      nostation: !stationPort || requested.nostation,
    }
  : requested;
/** The example this window opened where it is, as its address says (`paperboat example open`, paperboat#75). */
const EXAMPLE = exampleFromUrl(location.search);
const WITHOUT = !!OPENING.nostation;
/** The flow is open without its station because that one waits for the person's first run: Run starts it. */
const WAITS = WITHOUT && !!OPENING.start && !!OPENING.open;
/** What of its files changed since the last start a person asked for, or leads out of its folder, when something did. */
const WHY = WAITS ? whyFor(sessionStorage, OPENING.open!) : { changed: [] };
/** Run was pressed on the waiting station, and this is the page it started for: the flow runs once it is up. */
const RUN_AFTER = !WITHOUT && takeRun(sessionStorage, OPENING.open);
/** The window's address names no station, flow or start: `paperboat app open` and `example open`'s. */
const BARE = !OPENING.station && !OPENING.open && !OPENING.start && !WITHOUT;
/** The station: ?station=ws://host:port, else the window's own scratchpad, else the page's own host (a station that
 *  serves the page itself). */
const URL_ = WITHOUT
  ? ""
  : (OPENING.station ??
    (stationPort ? stationUrl(Number(stationPort)) : location.host ? `ws://${location.host}` : "ws://localhost:51301"));
const PORT = stationPortOf(URL_);
/** This window's station was started for it: no other on its port is taken. */
const OURS = OPENING.start ? () => ownStation(URL_) : undefined;
const ISSUES = "https://github.com/paperboatlab/simplicial/issues/new";
const placeFromRunning = (station: Running): Place => {
  const scratchpad = station.engine === "scratchpad" && station.path === undefined;
  return {
    where: station.path ? "path" : "running",
    path: station.path ?? "",
    name: station.engine,
    ...(!scratchpad && station.version !== undefined ? { version: station.version } : {}),
    ...(!scratchpad && station.sha256 !== undefined ? { sha256: station.sha256 } : {}),
    port: station.port,
  };
};

/** A Save that wrote nothing, as the flow was changed or replaced meanwhile. */
const CHANGED_IN_SAVE = "It changed while it was being saved.";
/** The Flow fitted with room round it, clear of the canvas tools and the run notch at its foot. */
const FIT: FitViewOptions = { padding: { top: "32px", left: "32px", right: "32px", bottom: "56px" }, maxZoom: 1.2 }; // clear of the canvas tools
const BOARD_HEIGHT = 330,
  BOARD_HEIGHT_MIN = 200,
  BOARD_PAGES_MIN = 240,
  BOARD_HEIGHT_KEY = "paperboat.height:simplicial.commander.board";

export function App({ settings: loaded }: { settings: LoadedSettings }) {
  const { state, send, subscribe, log, open: openFlow, replay, rename: renameFlow } = useEngine(URL_, OURS);
  const notes = useToasts();
  // Podman starting, failing or lacking its machine, and a lease that runs natively (paperboat#663): said once, as toasts
  const engineEvents = useMemo(() => engineListen(subscribe), [subscribe]);
  useEngineNotices(engineEvents, {
    show: GUEST ? (notice) => notes.show(forGuest(notice)) : notes.show,
    dismiss: notes.dismiss,
    app: "simplicial",
    makeMachine: GUEST ? undefined : () => makeMachine(subscribe, send), // in a shared hub it is the host's
  });
  // a toolkit changed anywhere (paperboat#258): Restart station loads its new blocks
  const restartStation = useCallback(() => send({ type: "station.restart" }), [send]);
  useNews(state, notes.show, GUEST ? undefined : restartStation);
  // this guest is out of the hub, taken out or their sign-in over: nothing more of theirs goes anywhere
  const [putOut, setPutOut] = useState<Out>();
  const [saidSo, setSaidSo] = useState(false); // the message about it was closed
  useEffect(
    () =>
      onOut((why) => {
        // what is being typed is taken first, to be in what they can keep
        (document.activeElement as HTMLElement | null)?.blur();
        setPutOut(why);
      }),
    [],
  );
  // what the window was still trying ("Lost the station · reconnecting…") is over then
  useEffect(() => {
    if (!putOut) return;
    for (const t of notes.toasts) if (t.state === "working") notes.dismiss(t.id);
  }, [putOut, notes.toasts, notes.dismiss]);
  // every app's settings ($PAPERBOAT_HOME/settings.json through the kit's schema), live: a change anywhere shows here
  const [shared, set] = useSettings(settingsIO, loaded);
  const theme = shared.theme;
  useTheme(theme);
  useScale(shared.scale);
  /** The theme picked here (View › Theme): every app's, at once. */
  const pickTheme = (t: Theme) => set("theme", t);
  const minimap = shared["simplicial.minimap"] === true;
  const [sampleOverlay, setSampleOverlay] = useState(false); // View › Sample times
  // the window's dialogs (src/state/dialogs.ts): which is open, and what Settings, the search and Toolkits are open on
  const { state: pageState, dispatch } = usePage();
  const { about, runSettings: runDialog, picker, library, review, console: consoleOpen } = pageState.dialogs;
  const { settings, search, toolkits } = pageState.dialogs;
  // the workflow's dialogs (src/state/workflow.ts): the pickers, Open's asks, Unsaved, a typed folder, Make a package, Switch
  // app; most are drawn by WorkflowDialogs.tsx
  const workflow = useWorkflow();
  const { openTypes } = workflow;
  const { setFilePick, setAsk, setOpenTypes } = workflow;
  const open = (dialog: PageDialog) => dispatch({ type: "dialogs/open", dialog });
  const close = (dialog: PageDialog | "settings" | "search" | "toolkits") =>
    dispatch({ type: "dialogs/close", dialog });
  // the window's layout (src/state/layout.ts): the view mode, Navigator's page, the panels each mode hides; kept
  const { mode, page, hidden, setMode, setPage } = useLayout();
  const [maskOf, setMaskOf] = useState<string | null>(null); // the group whose parameters (mask) are shown
  const [confirming, setConfirming] = useState<Control[] | null>(null); // the Board's controls, before an Upload
  const [tuneOf, setTuneOf] = useState<string | null>(null); // the PID whose Tune window is open
  const stationView = useStationView(state); // 3D or Graph, and the floor grid
  const station = state.stationView.visible !== false;
  const shownPage: Page = !station && page === "station" ? "flow" : page;
  const [runSettings, setRunSettings] = useState<RunSettings>({});
  useTargetWatch(
    send,
    state.connection === "open",
    state.targets.length > 0,
    runSettings.on,
    runSettings.port,
    runSettings.emulated,
  );
  const [booted, setBooted] = useState(WITHOUT); // the splash has handed over (at once without a station)
  const [retrying, setRetrying] = useState(false); // the first try found no station
  useEffect(() => {
    if (state.connection === "closed") setRetrying(true);
  }, [state.connection]);
  useEffect(() => {
    if (!GUEST && state.engine) remember(URL_);
  }, [state.engine]);
  // the run notch: Run › Run controls opens or closes it as its own Ctrl . does (hover, focus and its key open it too)
  const player = useRef<NotchHandle>(null);
  const [still, setStill] = useState(true); // nothing moves at start-up: the saved layout is simply there
  const conKey = useRef<HTMLButtonElement>(null);
  const flowBody = useRef<HTMLDivElement>(null);
  const pcol = useRef<HTMLDivElement>(null);
  const [splitHeight, setSplitHeight] = useState(0);
  const [splitHandleHeight, setSplitHandleHeight] = useState(0);
  const [boardHeadHeight, setBoardHeadHeight] = useState(36);
  const [boardHeight, setBoardHeight] = useState(
    () =>
      readStored(BOARD_HEIGHT_KEY, (v): v is number => typeof v === "number" && v >= BOARD_HEIGHT_MIN && v <= 4000) ??
      BOARD_HEIGHT,
  );
  const mouse = useRef<{ x: number; y: number } | null>(null);

  // the run the station has going for this window, whichever flow is on the canvas; what it makes is that flow's
  const going = goingRun(state);
  const running = !!going;
  // the board the flow is for, if its station lists it; a program on its way there is under way as a run is
  const board = targetOf(state.targets, runSettings.on);
  const target = GUEST ? withoutCommand(state.target) : state.target;
  const emulated = !!board && !!runSettings.emulated;
  const heard = board && target?.on === board.id ? target : null;
  const boardState = useMemo(() => (emulated ? emulatedState(heard) : heard), [emulated, heard]);
  // the board the flow names and the station's catalog hasn't, once the catalog is in: nothing runs in its place
  const lostOn = !board && state.blocks.length ? runSettings.on : undefined;
  const lost = useMissingBoard(lostOn, state.toolkits);
  const well = board ? wellOf(board, boardState, GUEST, emulated) : lost ? missingWell(lost.text) : undefined;
  const underway = running || !!well?.busy;
  // Closing the last window ends the server, and what is under way with it: the browser, or the Paperboat window, asks
  // first ("is still working", Keep open or Close anyway). Switching to another app ends nothing: it asks nothing.
  useEffect(() => {
    if (!underway) return;
    const ask = (e: BeforeUnloadEvent) => {
      if (lastWindow() && !toAnotherApp()) e.preventDefault();
    };
    addEventListener("beforeunload", ask);
    return () => removeEventListener("beforeunload", ask);
  }, [underway]);
  // why the station can't be restarted now, in the Run menu, Ctrl K, Toolkits… and on a changed toolkit's notice: a
  // restart ends the run, yours or another person's
  const restartWhy = GUEST
    ? toast("simplicial.msg.host-only", { what: "restart the station" }).title
    : state.connection !== "open"
      ? "No station to restart"
      : running
        ? RUNNING
        : "";
  const notices = {
    ...notes,
    toasts: useMemo(() => restartWaits(notes.toasts, restartWhy), [notes.toasts, restartWhy]),
    log: useMemo(() => restartWaits(notes.log, restartWhy), [notes.log, restartWhy]),
  };
  // what a subsystem needed is installed: the restart that loads it waits for the run's end
  const [restartDue, setRestartDue] = useState(false);
  const runsNow = useRef(running);
  runsNow.current = running;
  useEffect(() => {
    if (!restartDue || running) return;
    setRestartDue(false);
    restartStation();
  }, [restartDue, running, restartStation]);
  // the flow stays editable while another person's run is watched: that is for the next run
  const starting = running && !someoneElses(going, state.person);
  const [askStop, setAskStop] = useState<{ run: string; ask: Ask } | null>(null);
  const editedHere = useRef(0); // when this window last sent an edit of a live flow
  const took = useRef<Took>(undefined); // what this window's last run was given
  useEffect(() => setAskStop((asked) => (asked && asked.run === going?.id ? asked : null)), [going?.id]);
  // the workspace (a folder or a hub, the page's server's: hubs.ts), below; an example's (its URL, or its folder as the
  // server knows it: `example`) can't be edited or saved, only run (paperboat#75). Its banner offers Copy: the URL's
  // example, else the server's (PAPERBOAT_EXAMPLE, paperboat#85), so a window opened without ?example= has it too.
  const workspace = useWorkspace(); // workspace.ts
  const { ws, setWs, home: userHome, setHome: setUserHome, recent, setRecent, hubs, setHubs, opener } = workspace;
  const { loadRecent, hubOf, wsHub, closing: closingWs, known: wsKnown } = workspace;
  // The scratchpad's toolkits' WebAssembly plugins read the folder open here, read-only, and nothing else
  // (simplicial#412): it hears it once it says hello, and again whenever it changes.
  useEffect(() => {
    if (state.workspace && state.connection === "open") send({ type: "workspace", folder: ws?.root ?? null });
  }, [state.workspace, state.connection, ws?.root, send]);
  const example = !!EXAMPLE || !!ws?.example;
  const opened = EXAMPLE ?? (ws?.example?.id ? { id: ws.example.id, name: ws.example.name, to: undefined } : null);
  // this window's flow is on a board, running there or on its way: what runs is what was sent
  const onBoard =
    !GUEST && well?.busy ? (boardState?.state === "running" ? ("running" as const) : ("sending" as const)) : undefined;
  const editReason = editLock({ running: starting, noStation: WITHOUT, example, waits: WAITS, board: onBoard });
  // while it runs there, the numbers its program can take go to it as they are set
  const boardLive = useMemo(() => {
    const live = !GUEST && !example && boardState?.state === "running" ? boardState.live : undefined;
    return (node: string, setting: string) =>
      live?.some((l) => l.node === node && l.setting === setting)
        ? (value: number) => send({ type: "target.set", node, setting, value })
        : undefined;
  }, [boardState, example, send]);
  // The Flow canvas: its blocks and wires (what a run sends), the level open on it, undo, and what its menus do.
  const [nodes, setNodes, onNodesChange] = useNodesState<FlowNode>([]);
  const [edges, setEdges, onEdgesChange] = useEdgesState<Wire>([]);
  const [level, setLevel] = useState<string | null>(null);
  const flow = useRef<FlowControls | null>(null);
  const { fitView, screenToFlowPosition } = useReactFlow();
  const fitFlow = useCallback(() => void fitView(FIT), [fitView]);

  // The Board: its instruments are the monitor blocks; its layout the flow's (in the project: arranging is a change,
  // Save writes it in the .psf), else the station's.
  // The Board's blocks against the run whose values their cards show (board/asRun.ts). What each was set to when the run
  // took it is kept, for the one run each flow holds: what this window sent for a run it asked for; for another's, or
  // another window's (run.by), what the canvas holds as the run is seen going. One that had ended before this window came
  // has nothing to go by.
  const sent = useRef<Stood>(undefined); // as this window last asked for a run
  const stoodRuns = useRef(new Map<string, { run: string; stood: Stood }>()); // by flow
  const runKey = state.run && `${state.run.id} ${state.run.startedAt}`;
  const filled = useMemo(() => filledIn(nodes), [nodes]);
  if (runKey && stoodRuns.current.get(state.flow)?.run !== runKey) {
    const stood = !state.run!.by ? sent.current : state.run!.status === "running" ? stoodAt(filled, state) : undefined;
    if (stood) {
      stoodRuns.current.set(state.flow, { run: runKey, stood });
      // a flow that holds no run has no card to go back to
      for (const flow of stoodRuns.current.keys())
        if (flow !== state.flow && !state.others[flow]?.run) stoodRuns.current.delete(flow);
    }
  }
  const noted = stoodRuns.current.get(state.flow);
  const stood = noted && noted.run === runKey && !state.run!.past ? noted.stood : undefined;
  const ran = useMemo(
    () => asRun(filled, state.formulas, stood, { variables: state.variables, varValues: state.varValues }, underway),
    [filled, state.formulas, stood, state.variables, state.varValues, underway],
  );
  const cards = useMemo(() => {
    const latest = leftOut(state.latest, ran.changed);
    return latest === state.latest ? state : { ...state, latest };
  }, [state, ran]);
  const { monitors, taps, tap } = useBoardWiring(ran.nodes, edges, setNodes, setEdges, log);
  const { layout, custom, set: setBoard } = useBoardLayout(state.board);
  // a layout from an older file may still name a tile the protocol no longer has: the file keeps what it had
  const saved = custom as StationFlow["board"];
  const [arranging, setArranging] = useState(false);

  // The workspace's file open in it, and the store every app shares.
  // A flow is a child of its station (format 1, project.ts): it opens on it, found by its path, else by name (E1–E9 below).
  const [original, setOriginal] = useState<StationFlow | null>(null);
  /** The open file's text variables that are matrix variables as it is read (flow/replaced.ts). */
  const [retyped, setRetyped] = useState<string[]>([]);
  /** The open file as it was read, for a flow that has no `original`: one of format 0, or in a window without a station. */
  const read = useRef<StationFlow | StationFlow0>(undefined);
  /** The open flow was taken onto this window's station, which isn't the one its file names: Save writes this one. */
  const taken = useRef(false);
  const [file, setFile] = useState<OpenedFile | null>(null);
  const launchFlow = useRef(false);
  // New flow: the canvas, with no file yet. A window opened on a running station by its address (?station=) starts on its
  // starter, as does an example's (?example=, which runs its starter); one the page started a station for (?start=: a package
  // switched to) or one with no address (the scratchpad's) shows the station page, as does any window once its flow is closed.
  const [untitled, setUntitled] = useState(
    !!OPENING.station && !OPENING.open && (!requested.start || !!EXAMPLE) && !WITHOUT,
  );
  // The station page shown over the flow that is open (the package opened again, Open .pst…): it ends when a flow is
  // picked, a page of the window is, or the flow changes
  const [stationPageOver, setStationPageOver] = useState(false);
  const [pending, setPending] = useState(!!OPENING.open || BARE); // ?open= (or, until the workspace says, an example's station) is on its way: no station page meanwhile
  // Manual Files reads and an accepted station switch are opening intervals outside page boot.
  const [openingFlow, setOpeningFlow] = useState(false);
  const openingFlowLeases = useRef(0);
  const beginOpeningFlow = () => {
    openingFlowLeases.current++;
    setOpeningFlow(true);
    let ended = false;
    return () => {
      if (ended) return;
      ended = true;
      openingFlowLeases.current = Math.max(0, openingFlowLeases.current - 1);
      if (!openingFlowLeases.current) setOpeningFlow(false);
    };
  };
  const duringOpeningFlow = async <T,>(work: () => Promise<T>): Promise<T> => {
    const finish = beginOpeningFlow();
    try {
      return await work();
    } finally {
      finish();
    }
  };
  const finding = useRef<{ doc: StationFlow | StationFlow0; at: OpenedFile; asked?: string } | null>(null); // what Find the station… is for
  const picks = useRef(0); // the files picked to open (openIn): one picked before the last, still on its way, is dropped
  useEffect(() => {
    getWorkspace().then(
      (r) => {
        setWs(r.workspace);
        setUserHome(r.home);
        if (BARE) void openBare(r.workspace).then((goes) => goes || setPending(false));
      },
      () => {
        setWs((w) => w ?? null); // no answer: as with none open
        setPending(!!OPENING.open);
      },
    );
    loadRecent();
    void listHubs().then(setHubs);
    loadExamples();
  }, []);
  // where Place a subsystem file… picks: the flow's hub, or its folder in the same picker
  const flowRoot = file ? rootOf(file) : undefined;
  const pickRoot =
    flowRoot &&
    (flowRoot.hub
      ? { root: flowRoot, hub: hubOf(flowRoot.hub) }
      : {
          root: flowRoot,
          hub: { id: "", name: baseName(flowRoot.folder!), place: "local" as const, path: flowRoot.folder! },
        });
  // the library's Subsystems shelf, read each time it opens: the .pss files of the flow's hub or folder, else of the open
  // one (#243), then those packages installed; the library doesn't wait for either
  const libraryRoot = flowRoot ?? rootOf(ws);
  const libraryKey = libraryRoot ? (libraryRoot.hub ?? `folder:${libraryRoot.folder}`) : "";
  const [hubShelf, setHubShelf] = useState<SubsystemCard[]>([]);
  const [packageShelf, setPackageShelf] = useState<SubsystemCard[]>([]);
  useEffect(() => {
    if (!library) return;
    let left = false;
    void listSubsystems().then((s) => setPackageShelf(subsystemCards(s)));
    if (libraryRoot)
      void hubSubsystems(libraryRoot).then((files) => {
        const cards = hubCards(files, libraryRoot.hub ? "This hub" : "This folder");
        if (!left) startTransition(() => setHubShelf(cards)); // thousands of cards don't hold up typing
      });
    return () => {
      left = true;
      setHubShelf([]); // another hub's files are never shown for this one
    };
  }, [library, libraryKey]); // eslint-disable-line react-hooks/exhaustive-deps -- the root by what it names
  const shelf = useMemo(() => [...hubShelf, ...packageShelf], [hubShelf, packageShelf]);
  const fileName = file ? baseName(file.path) : "";
  // where the flow is saved: a From series block reads its file from there
  const place = useMemo(() => {
    const root = file && rootOf(file);
    return root ? { root, path: file.path, open: sameRoot(root, rootOf(ws)) } : null;
  }, [file, ws]);
  // a flow as the station knows it (graph.run's flow_file): a shared hub's people name it by its path in the hub, and
  // the station knows where that is; "" for one with no place
  const stationPath = (at: OpenedFile | null): string => {
    if (!at) return "";
    if (GUEST) return at.path;
    const root = rootOf(at);
    const dir = root?.hub ? hubOf(root.hub)?.path : root?.folder;
    return dir ? `${dir}/${at.path}` : "";
  };
  const flowPath = stationPath(file);
  useEffect(() => renameFlow(flowPath), [flowPath, renameFlow]);
  // The window's station as found (its place, version, sha256; `at`: the hub or folder it is in) and the header the file gets.
  const [home, setHome] = useState<(Place & { at?: Root }) | null>(null);
  const [ref, setRef] = useState<StationRef>({ name: "" });
  const currentSharedStation = async (): Promise<Running | undefined> => {
    if (!GUEST || !state.engine || !PORT) return undefined;
    const listed = await runningStations();
    return listed
      ? listed.find((station) => station.port === PORT && station.engine === state.engine)
      : connectedSharedScratchpad(state.connection === "open", state.engine, URL_, APP_BASE);
  };
  // The open flow's changes that don't fit its station (E4, E9): kept in the file, shown nowhere, until removed.
  const [kept, setKept] = useState<Misfit[]>([]);
  const changes = useMemo(
    () => diff(state.starter, { station: state.station, variables: state.variables }),
    [state.starter, state.station, state.variables],
  );
  const changedVars = useMemo(() => new Set(Object.keys(changes.overrides.variables ?? {})), [changes]);
  const flowFile = (station = ref): StationFlow =>
    buildProject({
      station: { ...station, name: station.name || state.engine },
      flow: toFlow(nodes, edges, state.loaded?.flow),
      ...keptParts(kept, changes.overrides),
      variables: changes.own,
      board: saved,
      run: runSettings,
    });
  // The station whose browser copy of the Board layout the open flow took: it is removed when that flow is saved, not
  // before (another flow opened first leaves it be).
  const copyTaken = useRef("");
  const keys = useRef(flowKeys()); // which flow is which: a run's samples and results stay with its own (flowRuns.ts)
  /** Put a flow file in place on this station: its overrides applied to the starter (what doesn't fit kept apart), the
   *  canvas, the Board and the run settings. Without a station (?nostation), only what the file itself holds. A flow
   *  with no Board layout takes the one the browser kept for this station before layouts moved into the flow file, when
   *  it names one of the flow's monitors and the flow can be saved (`browserBoard`: the browser's, so the flow has a
   *  change to save; the copy goes when it is saved); `browser` false: not this one (Close file). A `board` the Board
   *  can't read opens the flow with the automatic layout, and says so. */
  const load = (
    doc: StationFlow | StationFlow0,
    at: OpenedFile | null,
    label = state.engine,
    browser = true,
  ): { misfits: Misfit[]; browserBoard: boolean; older: boolean } => {
    let misfits: Misfit[] = [];
    let matrices: string[] = [];
    const key = keys.current.opened(at);
    if (WITHOUT) {
      openFlow({
        key,
        flow: doc.flow,
        station: doc.paperboat === 0 ? (doc.station_objects ?? null) : null,
        variables: doc.variables ?? [],
        named: stationPath(at),
      });
    } else {
      const o = onStarter(doc, state.starter, state.objects.length ? state.objects : null, label);
      matrices = matrixNames(o.variables, o.flow, o.station, state.blocks, state.objects);
      const variables = asMatrices(o.variables, matrices);
      openFlow({ key, flow: o.flow, station: o.station, variables, named: stationPath(at) });
      misfits = o.misfits;
    }
    setRetyped(matrices);
    setKept(misfits);
    setRunSettings(doc.run ?? {});
    const board = openingLayout(
      doc.board,
      browser && !WITHOUT ? state.engine : "",
      monitorIdsOf(doc.flow, state.blocks),
      example,
    );
    copyTaken.current = board.fromBrowser ? state.engine : "";
    setBoard(board.layout);
    launchFlow.current = false;
    setFile(at);
    setOriginal(null);
    read.current = undefined;
    taken.current = false;
    if (board.unreadable)
      notes.show(toast("simplicial.msg.board-unreadable", { name: at ? baseName(at.path) : "the flow" }));
    const changed = goneNote(doc.flow, state.blocks);
    if (changed) notes.show(news(changed));
    return { misfits, browserBoard: board.fromBrowser, older: doc.paperboat === 0 || matrices.length > 0 };
  };
  // Whether the project is saved, and unsaved work kept for a reload.
  // (its station by name only: where the station is found is not an edit; a move is marked changed on open, E2)
  // `away`: the open flow isn't in its place any more (it went to the trash in another window, or another app).
  // `atShare`: it is live at a running share of the hub (the host's window).
  const hub = ws?.hub;
  const {
    people,
    away,
    shared: atShare,
    setShared: setAtShare,
    files: hubNames,
  } = useHubPresence({
    hub,
    flow: hub && file?.hub === hub ? file.path : null,
  });
  const peopleNow = useRef(people);
  peopleNow.current = people;
  // a guest's window always works in the live flow, and the host's while the hub is shared
  const autoJoin = !!((GUEST || atShare) && original && file?.hub && file.hub === ws?.hub && !example && !WITHOUT);
  // A share of the hub started or ended while the flow was live (the host's window): it goes on from the file, which has
  // every step that was confirmed, and what the window has on top of it is its unsaved changes. `base`: what it goes on
  // from, as a file has it; `doc`: what it shows over that, when the two aren't the same.
  const [carry, setCarry] = useState<{ at: OpenedFile; base: StationFlow; doc?: StationFlow }>();
  const fileNow = useRef(file);
  fileNow.current = file;
  // the person's place, kept while the window changes servers (keptPlace.ts); `opened`: the last load it was put on
  const theirPlace = useRef<{ kept: ReturnType<typeof keepPlace>; opened: number }>(undefined);
  const viewNow = useRef<StationFlow>(undefined);
  /** The open flow was renamed or moved: it goes on as `to`, as it stands. */
  const goBy = (to: OpenedFile) => {
    keys.current.saved(state.flow, to);
    setFile(to);
  };
  const sharing = useLiveFlow({
    file,
    original,
    root: ws?.root,
    nodes,
    edges,
    setNodes,
    setEdges,
    blocks: state.blocks,
    connectors: state.connectors,
    locked: !!editReason,
    variables: state.variables,
    starter: state.starter.variables,
    setVariables: (variables) => send({ type: "variables.set", variables }),
    board: saved,
    setBoard,
    scratchpad: GUEST && home?.name === "scratchpad" && !home.path,
    settings: { overrides: { ...changes.overrides, variables: undefined }, runSettings },
    retyped,
    edited: () => (editedHere.current = Date.now()),
    shared: atShare,
    moved: goBy,
    elsewhere: (now) => void carryOn(now),
  });
  const { live: liveFlow } = sharing;
  const carryOn = async (now: boolean) => {
    const mine = liveFlow,
      root = rootOf(file);
    if (!mine || !root) return;
    // what is being typed is taken as its field is left, before the field is locked
    theirPlace.current = { kept: keepPlace(nodes, edges), opened: state.opened };
    const read = (path: string) =>
      readFlow(root, path).then(
        (f) => (f.paperboat === 1 ? f : undefined),
        () => undefined,
      );
    let from: OpenedFile, at: OpenedFile, disk: StationFlow | undefined;
    do {
      from = at = mine.file;
      disk = await read(at.path);
      // renamed or moved before this window heard of it
      const to =
        !disk && at.hub
          ? (await postPresence(at.hub, { window: WINDOW_ID, flow: at.path }).catch(() => null))?.away?.moved
          : undefined;
      if (to && (disk = await read(to))) at = { ...at, path: to };
    } while (mine.file !== from); // (renamed while it was read)
    if (fileNow.current !== from) return; // another flow has been opened meanwhile
    try {
      const { base, doc } = await sharing.carried(disk, viewNow.current!);
      // a flow file has the links of its subsystems; the canvas has their blocks, as when a flow is opened
      const placed = async (f: StationFlow) => ({
        ...f,
        flow: (await resolveLinks(f.flow, at.path, pssFiles(root)).catch(() => ({ graph: f.flow }))).graph,
      });
      const shown = await placed(base);
      const over = canonical(doc) === canonical(base) ? undefined : await placed(doc);
      if (fileNow.current !== from) return;
      sharing.leave();
      setAtShare(now);
      if (at !== from) keys.current.saved(state.flow, at);
      load(shown, at);
      read.current = base;
      setOriginal(base);
      project.opened();
      setCarry({ at, base, doc: over });
    } catch (e) {
      // the canvas stays as it is, for the window to work on
      sharing.leave();
      setAtShare(now);
      failed("simplicial.msg.not-opened", e, { name: baseName(at.path) });
    }
  };
  const out = !putOut ? "" : putOut.by === undefined ? "Access ended" : "Taken out of this hub";
  const lock =
    out || editReason || liveFlow?.lock || (carry || (GUEST && autoJoin && !liveFlow) ? "Joining the live flow" : "");
  // the Variables card waits for your run (a tunable one's value still changes), and takes nothing in an example
  const varsLocked = starting || !!onBoard || WITHOUT || example;
  const varsReadOnly = example ? READ_ONLY : out || liveFlow?.lock || undefined;
  const caughtUp = useCanvasSync(state, nodes, edges, setNodes, setEdges, fitFlow, !!liveFlow);
  // an edit of yours while another person's run goes is for the next one: said once for each run
  const theirs = running && someoneElses(going, state.person) ? going! : undefined;
  const takes = useMemo(
    () => (theirs ? runTakes(resolveMasks(toGraph(nodes, edges, state.loaded?.flow)), state.variables) : ""),
    [theirs?.id, nodes, edges, state.loaded, state.variables],
  );
  const watched = useRef<{ run: string; takes: string; told?: boolean }>(undefined);
  useEffect(() => {
    if (!theirs) return void (watched.current = undefined);
    const was = watched.current;
    if (was?.run !== theirs.id) return void (watched.current = { run: theirs.id, takes });
    if (was.takes === takes) return;
    was.takes = takes;
    // in a live flow, another's edit changes it too: only your own is news
    if (was.told || (liveFlow && Date.now() - editedHere.current > 1000)) return;
    was.told = true;
    notes.show(toast("simplicial.msg.next-run", { who: nameOf(theirs.by!) }));
  }, [theirs?.id, takes]);
  // the open file with its old blocks as this station's catalogue has them: what the canvas holds, and a save writes
  const asRead = useMemo(
    () => original && withMatrices({ ...original, flow: readReplaced(original.flow, state.blocks) }, retyped),
    [original, state.blocks, retyped],
  );
  /** New variables for the station, with its objects when a rename changed them or they use a name that is new. */
  const sendVariables = (variables: typeof state.variables, objects = state.station) => {
    if (!objects || (objects === state.station && !usedAnew(objects, state.variables, variables)))
      return send({ type: "variables.set", variables });
    for (const m of withObjects(state.variables, variables, objects)) send(m);
  };
  const flowSeen = useRef(true); // for Undo's keys; set where the panels are laid out, below
  const localProject = useProject(
    state.engine,
    rootOf(file) ?? (wsKnown ? (rootOf(ws) ?? null) : undefined),
    !!state.starter.graph,
    caughtUp,
    () => flowFile({ name: state.engine }),
    [nodes, edges, state.loaded, state.engine, changes, kept, saved, runSettings],
    file?.path ?? "Untitled",
    (s) => {
      load(
        s.expanded ? { ...s.project, flow: s.expanded } : s.project,
        s.name === "Untitled" ? null : { path: s.name },
      );
      // A shared page cannot look up host stations. Restore the draft's identity with its graph.
      setRef(s.project.paperboat === 1 ? s.project.station : { name: s.project.station });
      if (s.project.paperboat === 1)
        setOriginal(s.expanded ? s.project : { ...s.project, flow: collapseLinks(s.project.flow) });
      setUntitled(s.name === "Untitled");
    },
    asRead,
    {
      view: { nodes, edges, variables: state.variables, station: state.station },
      restore: (next) => {
        setNodes(next.nodes);
        setEdges(next.edges);
        if (next.variables !== state.variables) {
          sendVariables(next.variables, restoredObjects(state.station, next.station, state.variables, next.variables));
          const renamed = renameBetween(state.variables, next.variables);
          if (renamed) setKept((was) => renamedKept(was, ...renamed));
        }
      },
      locked: !!lock,
      behind: () => !flowSeen.current,
      live: liveFlow ? sharing.history : null,
    },
    !!copyTaken.current,
    example,
  );
  const project = liveFlow ? { ...localProject, dirty: sharing.dirty } : localProject;
  viewNow.current = project.view;
  // Wait for this file’s initial projection before attaching the connector.
  // Never publish the previous canvas or an unresolved local recovery as a new edit.
  useEffect(() => {
    const held = theirPlace.current;
    // (after the canvas took the loaded flow, above)
    if (held && held.opened !== state.opened) {
      held.opened = state.opened;
      held.kept.pick(setNodes, setEdges);
    }
    if (carry) {
      if (carry.at === file && !localProject.canJoin()) return; // first the file as it is, taken as saved
      setCarry(undefined);
      if (carry.at !== file || !carry.doc) return;
      load(carry.doc, file);
      // (a Save goes over that file and no other)
      read.current = carry.base;
      setOriginal(carry.base);
    } else if (autoJoin && !away && !liveFlow && !editReason && localProject.canJoin()) {
      // The join locks the canvas until it has the flow. In the host's window a value being typed keeps its place, as
      // when the window changes servers (carryOn): its keys wait, and go into the field once the flow is joined.
      if (!GUEST && !held && lockTakes(document.activeElement))
        theirPlace.current = { kept: keepPlace(nodes, edges), opened: state.opened };
      sharing.join();
    } else if (held && (!liveFlow?.lock || liveFlow.failed)) {
      theirPlace.current = undefined;
      held.kept.back();
    }
  });
  const { history } = project;
  /** The flow is saved: the browser's old Board layout it took, if any, has found its home. */
  const savedProject = (to?: Root) => {
    const clean = project.saved(to);
    if (copyTaken.current) dropBrowserLayout(copyTaken.current);
    copyTaken.current = "";
    return clean;
  };
  /** A failure as a toast: the catalogue's message (its `{error}`: what failed said), Learn more on its page. */
  const appLeave = useRef<() => void>(() => {}); // what goes when the window leaves for another app (settledForApp)
  const failed = (id: MessageId, err: unknown, params: Values = {}) => {
    window.removeEventListener("pagehide", appLeave.current); // it stays: nothing of its flow goes with a later reload
    notes.show(failure(id, err, params));
  };
  // the window on another station, or on its flow without one (stationSwitch.ts)
  const { switchTo, openExampleFlow, openExampleStation, openFolderStation, without, afresh } = stationSwitch(
    failed,
    beginOpeningFlow,
  );
  /** The folder or hub just opened, when it is itself a station: the window goes to it, or says that it waits. */
  const stationOfFolder = async (opened: Workspace | null, inside = ""): Promise<"goes" | "waits" | undefined> => {
    const root = rootOf(opened);
    if (GUEST || !opened || !root) return;
    let waits = false;
    const tell = (station: string, { changed, out }: Waiting, start: () => void) => {
      waits = true;
      const why = out
        ? `. ${out} is a link that leads out of its folder`
        : changed.length
          ? `. Station changed: ${changedFiles(changed)}`
          : "";
      notes.show({
        ...toast("simplicial.msg.folder-station-waits", {
          name: inside ? baseName(inside.slice(0, -1)) : opened.name,
          station,
          why,
        }),
        actions: [{ label: "Start station", primary: true, run: start }],
      });
    };
    const goes = await openFolderStation(root, PORT, tell, inside);
    return goes ? "goes" : waits ? "waits" : undefined;
  };
  /** A window with no station or flow named (`paperboat app open`, `example open`, `example copy --open`). An example, or
   *  a copy of one, opens its flow; an example that is a station, or a folder that is one, goes to that station: an
   *  example's running already, else started, as a window on a .psf does with the flow's. True when the window goes. */
  const openBare = async (opened: Served["workspace"]): Promise<boolean> => {
    const root = rootOf(opened);
    if (root && (INSIDE || opened?.kind === "folder") && (await openExampleFlow(root, INSIDE))) return true;
    if (opened?.kind === "folder" && opened.example) return openExampleStation(opened.root);
    return (await stationOfFolder(opened, INSIDE)) === "goes";
  };
  // the examples, and opening one: one of a package you don't have offered first, with the package to install
  const { examples, loadExamples, offer, offerExample, openAnExample } = useExampleOffer(
    example ? opened?.to : ws?.root,
    notes,
    failed,
  );
  // an example's banner's Copy, and a save refused in its window (exampleCopy.ts)
  const { copyTo, copyToHub, copyExampleTo, refuse } = useExampleCopy({
    opened,
    wsName: ws?.name,
    home: userHome,
    notes,
    failed,
  });
  /** Before the open flow is replaced or closed: Save, Don't save, Cancel, when it has changes (unsaved.tsx). */
  // Only a flow that is open: on the station page (Ctrl W closed it) the starter behind it is no one's work, even if it changed as
  // it settled on a slow machine (#418)
  // What an answer is about: the flow as it stands; a live one's own edits, not what others send it.
  const { guard, stands, settled, dirty, work } = useGuard(
    project.dirty && (!!file || untitled),
    liveFlow ? canonical([editedHere.current, changes.overrides, runSettings]) : localProject.work,
  );
  const askedName = file ? fileName : "untitled.psf";
  // the window closing with unsaved work: the flow is all that can be (the Board and the Station page write into it)
  const atClose = useCloseAsk(project.dirty && (!!file || untitled), askedName, work, async () => {
    const root = rootOf(file);
    // a new flow: Save as… asks where, and the window waits for another go
    if (!root || !file) return saveFileAs();
    if ((await writeIn(root, file.path, true)) === false) throw new Error(CHANGED_IN_SAVE);
  });
  /** Don't save, carried out: the flow is being replaced or left now, so its recovery copy and live draft go. */
  const drop = (asked: string | undefined) => {
    if (!stands(asked)) return;
    atClose.gone();
    liveFlow?.discard();
    project.discard();
  };
  /** A way out of this page, after the question. */
  const leaving = (go: () => void, closing?: string) =>
    guard((asked) => {
      drop(asked);
      go();
    }, closing);
  // Another app's page takes this window once it has answered, or opens beside it: the edits go only if the window does.
  const settledForApp = async () => {
    const asks = dirty.current;
    const ok = await settled();
    if (ok && asks) {
      atClose.going();
      const asked = work.current;
      window.removeEventListener("pagehide", appLeave.current);
      appLeave.current = () => drop(asked);
      window.addEventListener("pagehide", appLeave.current);
    }
    return ok;
  };
  // A note's key (E2's Save, E3's Review), wired here; Save through a ref: the note outlives the render that made it.
  const saveNow = useRef<() => void>(() => {});
  const startNow = useRef<() => void>(() => {}); // a waiting station's Start station, likewise
  const shown = ({ act, state, ...n }: Note): Omit<Toast, "id"> => ({
    ...news(n),
    ...(state ? { state } : {}),
    ...(act === "save"
      ? { actions: [{ label: "Save", run: () => saveNow.current() }] }
      : act === "review"
        ? { actions: [{ label: "Review", primary: true, run: () => open("review") }] }
        : {}),
  });
  // The flow file the station was started with (`paperboat open f.psf`, psf.load; #261), opened on its starter as File ›
  // Open opens one: its overrides applied, what doesn't fit kept. The page doesn't know where it is: Save asks where.
  // Once per page (servedFlow.ts). Another file asks first when there are changes (guard), as File › Open does.
  useServedFlow(state.served, (served) => {
    const name = served.name ?? "the flow";
    guard((asked) => {
      drop(asked);
      const { misfits, browserBoard, older } = load(served.psf, null);
      launchFlow.current = true;
      project.opened(browserBoard);
      const v = versionNote(name, stationOf(served.psf), { name: state.engine }, misfits);
      notes.show(
        v ? shown(v) : toast(older ? "simplicial.msg.flow-opened-old" : "simplicial.msg.flow-opened", { name }),
      );
    });
  });
  // The window's station, found once it says hello (by name; in the hub or folder it was started from, if any): its version for the file.
  useEffect(() => {
    if (!state.engine) return;
    const at = rootOf(OPENING.start);
    if (GUEST) {
      void currentSharedStation().then((running) => {
        if (!running) return;
        const place = placeFromRunning(running);
        setHome((h) => h ?? { ...place, ...(at && running.path ? { at } : {}) });
        setRef((r) => (r.name ? r : refOf(place)));
      });
      return;
    }
    findStation(at && OPENING.start?.path ? { ...at, path: OPENING.start.path } : { ...at, name: state.engine }).then(
      (f) => {
        if (!("found" in f)) return;
        setHome(
          (h) =>
            h ?? { ...f.found, ...(at && (f.found.where === "path" || f.found.where === "workspace") ? { at } : {}) },
        );
        setRef((r) => (r.name ? r : refOf(f.found)));
      },
      () => {},
    );
  }, [state.engine]); // eslint-disable-line react-hooks/exhaustive-deps -- current route and station are fixed for the page

  /** Open a flow file read from `at`: on this window's station when it is the flow's (`use`: whatever it names), else after
   *  a word: Can't find it (E1), or Open it on its station (E5); `auto` (the window opened on the file, ?open=): its
   *  station starts, no word; `started` (the window a switch started it in, ?start=): a station that still calls itself
   *  another name is offered as it is, never started again (#263). */
  const takeLoaded = async (
    doc: StationFlow | StationFlow0,
    at: OpenedFile,
    use = false,
    auto = false,
    started = false,
    usePlace?: Place,
    asked?: string,
    dropped: () => boolean = () => false,
  ) => {
    const disk = doc;
    const reference = stationOf(doc);
    const made = GUEST ? sharedStation(reference) : reference;
    const name = baseName(at.path);
    const root = rootOf(at);
    // this window has no station for the flow its address names, not for one opened later
    if (requested.nostation && !auto && !started) return guard((a) => afresh(at, () => drop(a)), undefined, asked);
    if (root) doc = { ...doc, flow: await openLinks(doc.flow, root, at.path) };
    if (dropped()) return;
    if (WITHOUT) {
      load(doc, at);
      if (root) read.current = disk;
      const station = made.name;
      if (!WAITS) return void notes.show(toast("simplicial.msg.flow-without-station", { name }));
      return void notes.show({
        ...(WHY.out
          ? toast("simplicial.msg.station-link-out", { name, station, link: WHY.out })
          : WHY.changed.length
            ? toast("simplicial.msg.station-changed", { name, station, files: changedFiles(WHY.changed) })
            : toast("simplicial.msg.station-waits", { name, station })),
        actions: [{ label: "Start station", primary: true, run: () => startNow.current() }],
      });
    }
    let mine = false;
    // `use` took the flow off the station it names, onto this window's (`left`: its own is there all the same)
    let elsewhere = false,
      left = false;
    let f: Finding | null = null;
    let active: Running | undefined;
    let target: Place | undefined;
    // in a shared hub: the flow's station is unpackaged, so only the host can use it
    let unpackaged: { command?: string } | undefined;
    if (GUEST) {
      try {
        const running = await runningStations();
        active = running
          ? running.find((station) => station.port === PORT && station.engine === state.engine)
          : connectedSharedScratchpad(state.connection === "open", state.engine, URL_, APP_BASE);
        if (!active) return void cantFind(doc, at, null, asked);
        if (use) {
          mine = true;
          f = { found: placeFromRunning(active) };
        } else {
          if (made.name === "scratchpad") {
            const scratchpad = running
              ? running.find((station) => sameRunningStation(station, made))
              : sameRunningStation(active, made)
                ? active
                : undefined;
            if (scratchpad) target = placeFromRunning(scratchpad);
          } else if (root?.hub) {
            const path = made.path === undefined ? undefined : besidePath(at.path, made.path);
            const rows = await listHub(root);
            const found = sharedPackage(made, path || undefined, rows, true);
            if (found && "found" in found) {
              const station = running?.find((item) => sameRunningStation(item, found.found));
              target = { ...found.found, ...(station ? { port: station.port } : {}) };
            } else {
              const folder = unpackagedStation(at.path, made.path, rows);
              if (folder !== undefined) unpackaged = { command: packCommand(folder, rows) };
            }
          }
          const foundTarget = target;
          const exact = foundTarget
            ? running
              ? running.find((station) => sameRunningStation(station, foundTarget))
              : sameRunningStation(active, foundTarget)
                ? active
                : undefined
            : undefined;
          mine = !!exact && exact.port === active.port;
          f = target ? { found: { ...target, ...(exact ? { port: exact.port } : {}) } } : null;
        }
      } catch {
        /* A shared package is usable only when the active station list and current hub listing agree. */
        f = null;
        mine = false;
      }
    } else
      try {
        // A station of a hub or folder is the one this window runs only by its port (a .pst's own path and digest);
        // one found by name, installed or running, by that name: there may be several of the scratchpad.
        const here = (place: Place) =>
          place.port === PORT ||
          ((place.where === "installed" || place.where === "running") && place.name === state.engine);
        // where the flow itself says its station is (from its folder), else by name
        const ofFlow = () =>
          findStation(root ? { ...root, path: at.path } : { name: made.name, version: made.version });
        if (use) {
          mine = true;
          // The flow's own station on this window says whether it moved: by name alone it is only "a running station".
          const flows = usePlace ? null : await ofFlow().catch(() => null);
          const current = usePlace ?? (home?.port === PORT ? home : undefined);
          if (flows && "found" in flows && flows.found.port === PORT) f = flows;
          else if (current) f = { found: current };
          else {
            const starting = rootOf(OPENING.start);
            const exact = await findStation(
              starting && OPENING.start?.path
                ? { ...starting, path: OPENING.start.path }
                : { name: state.engine, version: ref.version },
            );
            f = "found" in exact && here(exact.found) ? exact : null; // never another station's place
          }
          left = !!flows && "found" in flows && !here(flows.found);
          elsewhere = left || !!usePlace || (!!flows && "missing" in flows);
        } else {
          f = await ofFlow();
          mine = "found" in f && here(f.found);
        }
      } catch {
        /* The desktop path must resolve the exact running station before taking this flow. */
      }
    // Looked for and not found, this window's own station is one of that name all the same: with no paperboatd nothing
    // is listed. A lookup that failed says so.
    if (!GUEST && f && !("found" in f) && !made.path && !made.version && !made.sha256)
      mine ||= made.name === state.engine;
    if (dropped()) return;
    if (!mine) {
      if (!f || !("found" in f)) {
        if (unpackaged)
          return project.tell(hostStationNotice(made, unpackaged.command, () => without(at, () => drop(asked))));
        return cantFind(doc, at, f, asked);
      }
      const startedHere =
        GUEST &&
        !!target &&
        !!active?.path &&
        target.path === active.path &&
        !!requested.start &&
        requested.start.hub === root?.hub &&
        requested.start.path === active.path;
      const way = otherWay({ auto, started: started || startedHere });
      if (way === "started") return startedOther(doc, at, asked);
      if (way !== "switch" && !exportedAgain(home, PORT, f.found, root)) return otherStation(disk, at, f.found, asked);
      return guard((a) => void switchTo(f.found, at, { leaving: () => drop(a) }), undefined, asked);
    }
    const place = f && "found" in f ? f.found : null;
    const replace = (a: string | undefined) => {
      drop(a);
      const { misfits, browserBoard, older } = load(doc, at, place ? named(place) : state.engine);
      if (root) read.current = disk;
      taken.current = elsewhere;
      if (disk.paperboat === 1 && root && !WITHOUT) setOriginal(disk);
      if (GUEST && made.name === state.engine && !made.path && !made.version && !made.sha256) setRef(made);
      // the window's station in another hub or folder than the flow's has no path from the flow (E8)
      const apart = place === home && !!home?.at && JSON.stringify(home.at) !== JSON.stringify(root);
      const inThis = place && root && !apart && (place.where === "path" || place.where === "workspace");
      if (place) {
        setHome({ ...place, ...(inThis ? { at: root } : {}) });
        setRef(refOf(place, inThis ? relPath(at.path, place.path) : undefined));
      } else if (elsewhere) setRef({ name: state.engine }); // no list has this window's station: by its name
      setUntitled(false);
      const moved = place && !left ? movedNote(stem(at.path), made, place) : null;
      project.opened(browserBoard || elsewhere || openedChanged({ use, made, place, engine: state.engine }));
      // another station's version and digest say nothing of this one's
      const compared = left && made.name !== place?.name ? { name: made.name } : made;
      const v = place && versionNote(stem(at.path), compared, place, misfits);
      if (moved || !v)
        notes.show(
          moved
            ? shown(moved)
            : toast(older ? "simplicial.msg.flow-opened-old" : "simplicial.msg.flow-opened", { name }),
        );
      if (v) notes.show(shown(v)); // E3 says it opened, and what to look at
    };
    guard(replace, undefined, asked);
  };
  const take = (
    doc: StationFlow | StationFlow0,
    at: OpenedFile,
    use = false,
    auto = false,
    started = false,
    usePlace?: Place,
    asked?: string,
    dropped?: () => boolean,
  ) => duringOpeningFlow(() => takeLoaded(doc, at, use, auto, started, usePlace, asked, dropped));
  // E1: no station found anywhere it looked.
  const cantFind = (doc: StationFlow | StationFlow0, at: OpenedFile, f: Finding | null, asked?: string) => {
    const made = stationOf(doc),
      name = baseName(at.path);
    project.tell(
      cantFindNotice(
        made,
        name,
        f && "missing" in f ? lookedList(f, { kind: at.hub ? "hub" : "folder", name: ws?.name }) : undefined,
        {
          find: at.hub
            ? () => {
                finding.current = { doc, at, asked };
                setFilePick("find");
              }
            : undefined,
          without: () => without(at, () => drop(asked)),
        },
      ),
    );
  };
  /** The window's station and another one (in `root`), as a sentence tells them apart. */
  const mineAnd = (to: Parameters<typeof told>[0], root: Root | undefined): [string, string] => {
    const mine = home?.port === PORT ? home : null;
    const nameOf = (r: Root | undefined) => (r?.hub ? hubOf(r.hub).name : r?.folder && baseName(r.folder));
    const apart = !!mine?.at && !!root && JSON.stringify(mine.at) !== JSON.stringify(root);
    return toldApart(
      mine ? told(mine, apart ? nameOf(mine.at) : undefined) : { name: state.engine },
      told(to, apart ? nameOf(root) : undefined),
    );
  };
  // E5: the flow's station isn't this window's.
  const otherStation = (doc: StationFlow | StationFlow0, at: OpenedFile, place: Place, asked?: string) => {
    // The flow may be taken onto this window's station, unless that would change it for others: a guest's window
    // works in the live flow, where nothing waits for Save, and a live flow's station is not one person's to change.
    const held = () => GUEST || (at.hub === hub && peopleNow.current.some((p) => p.flow === at.path));
    const here = () => {
      if (held()) return otherStation(doc, at, place, asked); // opened by another while the question was up
      void take(doc, at, true, false, false, undefined, asked);
    };
    project.tell(
      otherStationNotice(baseName(at.path), ...mineAnd(place, rootOf(at)), {
        switch: () => guard((a) => void switchTo(place, at, { asked: true, leaving: () => drop(a) }), undefined, asked),
        newWindow: () => void switchTo(place, at, { asked: true, tab: window.open("", "_blank") }),
        ...(held() ? {} : { here }),
      }),
    );
  };
  // #263: the station this window started for the flow calls itself another name than the flow's.
  const startedOther = (doc: StationFlow | StationFlow0, at: OpenedFile, asked?: string) => {
    const here = () => void take(doc, at, true, false, false, undefined, asked);
    project.tell(startedOtherNotice(stem(at.path), stationOf(doc).name, state.engine, here));
  };
  /** Find the station… (E1's): a .pst picked in the hub; another station's name asks first, then the flow opens on it. */
  const foundIt = async (root: Root, path: string) => {
    setFilePick(null);
    const it = finding.current;
    const st = (await listHub(root).catch(() => [])).find((row) => row.kind === "file" && row.path === path)?.station;
    if (!it || !st?.name || !st.sha256 || !/^[a-f\d]{64}$/i.test(st.sha256))
      return void notes.show(toast("simplicial.msg.station-unreadable", { path }));
    const active = GUEST ? await currentSharedStation() : undefined;
    let activePackage: Place | undefined;
    if (!GUEST) {
      try {
        const found = await findStation({ ...root, path });
        if ("found" in found && found.found.path === path && found.found.port === PORT) activePackage = found.found;
      } catch {
        /* An unreadable or no longer active package cannot be the window's current station. */
      }
    }
    const currentMatches = GUEST
      ? sameRunningStation(active, { name: st.name, path, version: st.version, sha256: st.sha256 })
      : !!activePackage &&
        activePackage.name === st.name &&
        activePackage.version === st.version &&
        activePackage.sha256?.toLowerCase() === st.sha256.toLowerCase();
    const leave = () => drop(it.asked);
    const go = () =>
      currentMatches
        ? void take(it.doc, it.at, true, false, false, activePackage, it.asked)
        : void switchTo({ ...root, path }, it.at, { use: true, asked: true, sha256: st.sha256, leaving: leave });
    const made = GUEST ? sharedStation(stationOf(it.doc)) : stationOf(it.doc);
    const referenceMatches =
      st.name === made.name &&
      (made.path === undefined || besidePath(it.at.path, made.path) === path) &&
      made.version === st.version &&
      made.sha256 === st.sha256;
    if (referenceMatches) return go();
    project.tell(notThisNotice(stem(it.at.path), st, made, go));
  };

  /** The station's starter again, no file; `browser`: it may take the browser's old Board layout (New flow, not Close). */
  const fresh = (browser: boolean) => {
    const { browserBoard } = load(
      buildProject({ station: ref, flow: state.starter.graph ?? { nodes: [], edges: [] } }),
      null,
      state.engine,
      browser,
    );
    setRef((r) => refOf({ ...r, name: r.name || state.engine }));
    project.opened(browserBoard);
  };
  /** File › New flow: the station's starter, unsaved until Save asks where. Close file: back to the station page. */
  const newProject = () =>
    guard((asked) => {
      drop(asked);
      fresh(true);
      setUntitled(true);
      setStationPageOver(false);
    });
  const closeFile = () =>
    guard((asked) => {
      drop(asked);
      fresh(false);
      setUntitled(false);
      setStationPageOver(false);
    });
  /** Work somewhere else (a folder, a hub, nothing): the open flow closes first (unsaved work asks), then the station page.
   *  `what`: the folder or hub on its way: the page and the well say so until it is open. */
  const switchWs = (
    to: Parameters<typeof setWorkspace>[0],
    said?: (w: Workspace | null) => string,
    what?: Omit<Opening, "error" | "detail">,
  ) =>
    guard((asked) => {
      const work = () =>
        setWorkspace(to).then((r) => {
          setWs(r.workspace);
          loadRecent();
          drop(asked);
          fresh(false);
          setUntitled(false);
          // a station's folder says it is open in the station's own note
          void stationOfFolder(r.workspace).then((at) => {
            if (said && !at) notes.show(toast("simplicial.msg.workspace-changed", { name: said(r.workspace) }));
          });
        });
      void (what ? opener.open(what, work) : work()).catch((e) => failed("simplicial.msg.workspace-not-changed", e));
    }, closingWs);
  const workInFolder = (path: string) =>
    switchWs({ folder: path }, (w) => w?.name ?? baseName(path), { name: baseName(path), path });
  const connect = (id: string) =>
    switchWs({ hub: id }, (w) => w?.name ?? id, { name: hubs.find((h) => h.id === id)?.name ?? id, hub: id });
  const closeWorkspace = () => switchWs({});
  /** Open folder…: the system's dialog in a Paperboat window, else the path typed. */
  const openFolder = async () => {
    const sh = shell();
    if (!sh) return setAsk("folder");
    const p = await sh.pickFolder("Open folder");
    if (p) workInFolder(p);
  };
  /** Before the Launcher takes this window to another hub: unsaved work is asked about first. */
  const leave = (go: () => void) => leaving(go, closingWs);
  /** Open file…: in a hub, our picker over it; outside one, a local file or a hub (Malachite installed, and a Launcher
   *  that can draw the Hubs window), else a local file. */
  const openFile = async (types: readonly string[] = TYPES) => {
    setOpenTypes(types);
    const known = await listHubs();
    setHubs(known);
    if (ws?.kind === "hub") return setFilePick("open");
    if (known.length && hubsWindow(ws?.root)) return setAsk("open");
    void openLocal(types);
  };
  const openLocal = async (types = openTypes) => {
    const sh = shell();
    if (!sh) return setAsk("file");
    const p = await sh.pickFile([...types], types.includes("psf") ? "Open a flow or a station" : "Open a station");
    if (p) openPath(p);
  };
  /** A file on this computer (its absolute path): its folder, or the hub that holds it, becomes the workspace, then it opens. */
  const openPath = (path: string) =>
    guard(
      (asked) =>
        void (async () => {
          try {
            const r = await setWorkspace({ file: path });
            setWs(r.workspace);
            loadRecent();
            const root = rootOf(r.workspace);
            if (!root || !r.path) throw new Error("not in a folder");
            await openIn(root, r.path, asked);
          } catch (e) {
            failed("simplicial.msg.not-opened", e, { name: baseName(path) });
          }
        })(),
      path.startsWith(`${ws?.root ?? "\0"}/`) ? undefined : closingWs,
    );
  /** Picking a .pst opens its station and shows its page (the window already on it: the page comes over the open flow); a .psf opens on its station. */
  const openIn = async (root: Root, path: string, asked?: string) => {
    setFilePick(null);
    const pick = ++picks.current;
    const dropped = () => pick !== picks.current;
    if (path.endsWith(".pst")) {
      close("picker"); // Choose a station…'s Open .pst… leaves its dialog under the picker
      // no station yet (Choose a station's Open .pst…): straight to it, and picking it there asks for its start
      if (!state.engine) return void switchTo({ ...root, path }, null, { asked: true, leaving: () => drop(asked) });
      const st = (await listHub(root).catch(() => [])).find((row) => row.kind === "file" && row.path === path)?.station;
      if (!st?.name || !st.sha256 || !/^[a-f\d]{64}$/i.test(st.sha256)) {
        notes.show(toast("simplicial.msg.station-unreadable", { path }));
        return;
      }
      let alreadyHere = false;
      if (GUEST) {
        alreadyHere = sameRunningStation(await currentSharedStation(), {
          name: st?.name ?? "",
          path,
          version: st?.version,
          sha256: st?.sha256,
        });
      } else {
        try {
          const current = await findStation({ ...root, path });
          alreadyHere =
            "found" in current &&
            current.found.path === path &&
            current.found.port === PORT &&
            current.found.name === st.name &&
            current.found.version === st.version &&
            current.found.sha256?.toLowerCase() === st.sha256.toLowerCase();
        } catch {
          /* A same-named host is not proof that this package is running. */
        }
      }
      if (dropped()) return;
      if (alreadyHere) return void (file || untitled ? setStationPageOver(true) : undefined); // its page is the window's already, or comes over the flow
      const go = () =>
        guard(
          (a) => void switchTo({ ...root, path }, null, { asked: true, sha256: st.sha256, leaving: () => drop(a) }),
          undefined,
          asked,
        );
      if (exportedAgain(home, PORT, { name: st.name, path }, root)) return go();
      return project.tell(
        openStationNotice(...mineAnd({ where: "workspace", name: st.name, version: st.version, path }, root), {
          switch: go,
          newWindow: () =>
            void switchTo({ ...root, path }, null, { asked: true, tab: window.open("", "_blank"), sha256: st?.sha256 }),
        }),
      );
    }
    try {
      await duringOpeningFlow(async () =>
        take(await readFlow(root, path), { ...root, path }, false, false, false, undefined, asked, dropped),
      );
    } catch (e) {
      failed("simplicial.msg.not-opened", e, { name: path });
    }
  };
  /** File › Open recent and the station page's Recent: a folder, a hub, or a file (its folder or hub comes with it). */
  const openRecent = (e: RecentEntry) =>
    e.kind === "folder" ? workInFolder(e.path) : e.kind === "hub" && e.hub ? connect(e.hub) : openRecentFile(e.path);
  /** File › Open…'s pick. A flow asks first, as one picked in the file tree does: it is read to be opened, so a Save
   *  has to be over by then (it may be the file that is open). */
  const openFromDialog = async (root: Root, path: string) => {
    if (path.endsWith(".pst")) return openIn(root, path);
    setFilePick(null);
    guard((asked) => void openIn(root, path, asked));
  };
  /** A recent file: a guest's is named by its path in the shared hub. */
  const openRecentFile = (path: string) => {
    if (!GUEST) return openPath(path);
    const root = rootOf(ws);
    if (root) guard((asked) => void openIn(root, path, asked));
  };
  const recentItems = recentMenu(
    recentFor({ version: 1, recent }, "simplicial", { hubs: hubs.length > 0 }),
    openRecent,
    () =>
      void clearRecent().then(
        (r) => setRecent(r.recent ?? []),
        (e) => failed("simplicial.msg.recent-not-cleared", e),
      ),
  ).map((item) =>
    // the host's list: a guest reads it, and the command says whose it is to clear
    GUEST && typeof item === "object" && "id" in item && item.id === "recent.clear"
      ? { ...item, disabled: true, why: say("simplicial.msg.host-only", { what: "clear it" }).title }
      : item,
  );
  /** The flow as a download, named after the file; its station by name only (no path). What is open stays as it is. */
  const downloadCopy = () => {
    const { path: _path, ...station } = ref;
    const psf = downloadable(flowFile(station));
    const path = saveName(file, state.engine);
    try {
      if (!liveFlow && !WITHOUT) checkSaveBindings(psf, bindable(state.starter.variables, live));
    } catch (e) {
      return void failed("simplicial.msg.not-saved", e, { name: path });
    }
    download(path, new Blob([JSON.stringify(psf, null, 2)], { type: "application/json" }));
    return { path, station };
  };
  /** Save as… in a browser: a download, and the open flow is that file from now on. */
  const downloadFlow = () => {
    const made = downloadCopy();
    if (!made) return;
    const { path, station } = made;
    keys.current.saved(state.flow, { path });
    setFile({ path });
    setRef(station);
    savedProject();
  };
  /** Save as…: in a hub, our picker; else the system's dialog (its folder, or the hub that holds it, becomes the workspace), else a download. */
  const saveFileAs = async () => {
    if (example) return refuse();
    if (ws?.kind === "hub") return setFilePick("save");
    const sh = shell();
    if (!sh) return downloadFlow();
    const p = await sh.pickSave(saveName(file, state.engine), ["psf"], "Save the flow as");
    if (!p) return;
    try {
      const r = await setWorkspace({ file: p });
      setWs(r.workspace);
      const root = rootOf(r.workspace);
      if (!root || !r.path) throw new Error("not in a folder");
      await saveIn(root, r.path, true); // the system's dialog asked
    } catch (e) {
      failed("simplicial.msg.not-saved", e, { name: baseName(p) });
    }
  };
  /** Write the flow to `path` in a hub or folder: its station's path from there (that place's station of its name), else by name (E8). */
  const sharedPlaceIn = async (root: Root): Promise<Place> => {
    const running = await currentSharedStation();
    if (!running || !root.hub)
      throw new Error(
        "This station is no longer connected to the hub. Choose a station from the hub's station picker.",
      );
    if (running.engine === "scratchpad" && !running.path) return placeFromRunning(running);
    if (!running.path || !running.sha256)
      throw new Error("This station has no .pst path and digest. Choose its package again from Files.");
    const found = sharedPackage(
      {
        name: running.engine,
        ...(running.version !== undefined ? { version: running.version } : {}),
        sha256: running.sha256,
        path: running.path,
      },
      running.path,
      await listHub(root),
    );
    if (!found || !("found" in found))
      throw new Error("This station's .pst is no longer visible in the hub. Open the current package from Files.");
    return { ...found.found, port: running.port };
  };
  const writeIn = async (root: Root, path: string, replace: boolean): Promise<Note | null | false> => {
    if (example) throw new Error(READ_ONLY);
    // Save as… under the name of a flow that went to the trash makes it anew, like any other name
    const anew = !!away && !replace;
    if (liveFlow && root.hub === file?.hub && path === file?.path && !anew) {
      if (GUEST && !WITHOUT) {
        const place = await sharedPlaceIn(root);
        const station =
          place.name === "scratchpad"
            ? ({ name: "scratchpad" } as const)
            : place.path
              ? refOf(place, relPath(path, place.path))
              : (() => {
                  throw new Error("This station has no visible .pst package in the hub. Open a package from Files.");
                })();
        const next = original && !sameStationReference(original.station, place, path) ? station : undefined;
        const all = await sharing.save(next);
        if (next && original) {
          setOriginal({ ...original, station: next });
          setRef(next);
        }
        return all ? null : false;
      }
      return (await sharing.save()) ? null : false;
    }
    const ticket = project.beginSave();
    let uncertain = false;
    try {
      const sameFile = root.hub === file?.hub && root.folder === file?.folder && path === file?.path;
      let place: Place | null = null;
      if (GUEST && !WITHOUT) place = await sharedPlaceIn(root);
      else if (PORT) {
        // none found: by name
        const which = sameFile ? { path } : { name: state.engine, version: ref.version };
        place = await stationIn(root, which, PORT, home).catch(() => null);
      }
      if (!ticket.current()) return false;
      const before = sameFile && original && !taken.current ? original : undefined;
      const unchanged =
        before && !project.changed && place && sameStationReference(before.station, place, path)
          ? before.station
          : undefined;
      const keepReference = () => {
        if (before) return before.station;
        if (!ref.path) return ref;
        const sourceRoot = rootOf(file) ?? home?.at;
        const sourceStation =
          file && sourceRoot && JSON.stringify(sourceRoot) === JSON.stringify(root)
            ? besidePath(file.path, ref.path)
            : home?.at && JSON.stringify(home.at) === JSON.stringify(root)
              ? home.path
              : "";
        // another place: by name, as E8 says (the station stays where it is)
        return sourceStation ? { ...ref, path: relPath(path, sourceStation) } : writtenRef(ref, null, path);
      };
      const station = GUEST
        ? WITHOUT
          ? (unchanged ?? ref)
          : unchanged
            ? sharedStation(unchanged)
            : place?.name === "scratchpad"
              ? { name: "scratchpad" }
              : place?.path
                ? refOf(place, relPath(path, place.path))
                : (() => {
                    throw new Error("This station has no visible .pst package in the hub. Open a package from Files.");
                  })()
        : (unchanged ?? (place ? writtenRef(ref, place, path) : keepReference()));
      const psf = { ...project.view, station };
      let outgoing: StationFlow;
      if (liveFlow) outgoing = liveFlow.copy(psf);
      else {
        outgoing = { ...project.document(), station };
        if (!WITHOUT) checkSaveBindings(outgoing, bindable(state.starter.variables, live), psf.flow);
      }
      if (project.copyOnly && listedAt(root, path))
        throw new Error("This draft may be missing file details. Save a copy under a new name.");
      const opened = sameFile && !anew ? (before ?? read.current) : undefined;
      await writeFlow(root, path, outgoing, opened, project.copyOnly || !replace);
      if (!ticket.current()) return false;
      if (anew) liveFlow?.discard(); // what it couldn't send is in the new file
      setOriginal(outgoing);
      taken.current = false;
      setRetyped([]);
      setRef(station);
      keys.current.saved(state.flow, { ...root, path });
      setFile({ ...root, path });
      setUntitled(false);
      const clean = savedProject(root);
      if (clean && liveFlow) project.opened(); // out of that live flow, on a file as it is on the disk: it can join it
      loadRecent();
      if (place) setHome({ ...place, at: root });
      if (!clean) return false;
      const nameOf = (r: Root) => (r.hub ? hubOf(r.hub).name : baseName(r.folder!));
      const apart = apartFrom(home, place, root);
      return apart ? apartNote(stem(path), state.engine, nameOf(apart), nameOf(root)) : null;
    } catch (error) {
      if (!ticket.current()) return false;
      uncertain = error instanceof UnconfirmedWrite;
      throw error;
    } finally {
      ticket.finish(uncertain);
    }
  };
  /** `replace` false: only as a new file; one that is there is refused, and stays as it is. */
  const saveIn = async (root: Root, path: string, replace: boolean) => {
    setFilePick(null);
    try {
      const apart = await writeIn(root, path, replace);
      if (apart === false) return;
      notes.show(apart ? shown(apart) : toast("simplicial.msg.saved", { name: baseName(path) }));
    } catch (e) {
      failed("simplicial.msg.not-saved", e, { name: baseName(path) });
    }
  };
  /** Save: back where it came from; a new flow, or a download, asks where (Save as…). */
  const saveFile = () => {
    if (example) return refuse();
    const root = rootOf(file);
    if (!root || !file) return void saveFileAs();
    void saveIn(root, file.path, true);
  };
  saveNow.current = saveFile;
  // ?open=: the flow the address asks for, once the station has said hello, or without one (openOnStart.ts)
  useOpenOnStart(
    OPENING,
    { booted, engine: state.engine, starter: state.starter.graph },
    { setWs, take, switchTo, show: (path) => showResults(path), done: () => setPending(false), failed },
  );
  // A shared page has one hub. Keep the opened flow addressable across reloads
  // and app switches, without carrying a transient station port in the URL.
  useEffect(() => {
    if (!GUEST || pending || WITHOUT) return;
    const url = new URL(location.href);
    if (file?.path) url.searchParams.set("open", file.path);
    else url.searchParams.delete("open");
    url.searchParams.delete("station");
    if (url.searchParams.has("start") && state.engine) url.searchParams.delete("start");
    if (url.href !== location.href) window.history.replaceState(window.history.state, "", url);
  }, [file?.path, pending, state.engine]);
  // E6: while the window waits for its station, what the station's start says: failed, and why; installing
  const start = useStationStart(PORT, !booted && !WITHOUT && !!PORT);
  const { failed: startFailed, installing } = start;
  // a start whose port another program took is made again by itself, which takes another port; a run asked for with the
  // first one is asked for again. The splash says nothing of the failure unless that is given up
  const portTaken = !!startFailed?.port_taken && !!OPENING.start;
  const [gaveUp, setGaveUp] = useState(false);
  useEffect(() => {
    if (!portTaken) return;
    if (!againForPort(sessionStorage)) return setGaveUp(true);
    if (RUN_AFTER) askRun(sessionStorage, OPENING.open!);
    const asked = wasAsked(sessionStorage, PORT!, OPENING.start!);
    void switchTo(OPENING.start!, OPENING.open ?? null, { use: OPENING.use, asked }).then((went) => setGaveUp(!went));
  }, [portTaken]);
  const showLog = () => {
    open("console");
    if (PORT)
      void stationLog(PORT).then(
        (text) => {
          for (const line of text.split("\n").filter(Boolean).slice(-200)) log("info", line);
        },
        () => {},
      );
  };
  // the last run's marks on the canvas: each block's state in it, the blocks drawn lit (a lit Lamp), what a Display says
  const { runStates, on: onBlocks, latest } = useRunMarks(state);

  useEffect(() => {
    if (!booted) return;
    const f = requestAnimationFrame(() => requestAnimationFrame(() => setStill(false)));
    return () => cancelAnimationFrame(f);
  }, [booted]);
  useEffect(() => {
    const node = pcol.current;
    if (!node) return;
    const split = node.querySelector<HTMLElement>(".commander-board-split");
    const handle = split?.querySelector<HTMLElement>(".split-handle");
    const measure = () => {
      const zoom = pageZoom();
      setSplitHeight((split ?? node).getBoundingClientRect().height / zoom);
      setSplitHandleHeight(handle ? handle.getBoundingClientRect().height / zoom : 0);
      const head = node.querySelector<HTMLElement>(".pg-board > .panel > .panel-head");
      if (head) {
        const height = head.getBoundingClientRect().height / zoom;
        if (height) setBoardHeadHeight(height);
      }
    };
    const observer = new ResizeObserver(measure);
    observer.observe(node);
    if (split) observer.observe(split);
    if (handle) observer.observe(handle);
    measure();
    return () => observer.disconnect();
  }, [booted]);
  const projectName = file ? stem(file.path) : state.engine;
  useEffect(() => {
    document.title = projectName ? `${project.dirty ? "● " : ""}${projectName} · Simplicial` : "Simplicial";
  }, [projectName, project.dirty]);

  const pages = station ? PAGES : PAGES.filter((p) => p !== "station");
  const hid = (p: Pane) => hidden[mode].includes(p);
  // the panels as laid out: those the window has no room for folded, one opened again lying over the pages; every
  // show or hide of a side panel goes through it (Lookout's drawers, the Variables; the Board's drawer passes through)
  // the side panels are sized by dragging their inner edge (the kit's Panel `onWidth`): their widths are kept in the
  // browser, held to the window, and the fit counts them
  const [varsW, setVarsW] = usePanelWidth("simplicial.variables", VARS_W, { mainMin: PAGES_MIN });
  const [stationW, setStationW] = usePanelWidth("simplicial.station", LOOK_W.st ?? 380, { mainMin: PAGES_MIN });
  const [flowW, setFlowW] = usePanelWidth("simplicial.flow", LOOK_W.fl ?? 480, { mainMin: PAGES_MIN });
  const fit = usePanelFit({
    hidden: Object.fromEntries(PANES[mode].map((p) => [p, hid(p)])),
    onHidden: (next) => dispatch({ type: "layout/panels", hidden: next }),
    ...rowOf(mode, station, { st: stationW, fl: flowW, r: varsW }),
  });
  const shut = (p: Pane) => !!fit.hidden[p];
  const flowInView = (mode !== "navigator" || shownPage === "flow") && !(mode === "lookout" && shut("fl"));
  flowSeen.current = flowInView;
  const boardHeightMax = splitHeight ? Math.floor(splitHeight * 0.6) : BOARD_HEIGHT;
  const boardSplitOtherMin = BOARD_PAGES_MIN + splitHandleHeight;
  const boardSize = Math.min(
    boardHeight,
    splitHeight
      ? maxSize({ min: BOARD_HEIGHT_MIN, max: boardHeightMax, otherMin: boardSplitOtherMin, total: splitHeight })
      : BOARD_HEIGHT,
  );
  const boardSplitSize = shut("bd") ? boardHeadHeight : boardSize;
  const keepBoardHeight = (height: number) => {
    setBoardHeight(height);
    writeStored(BOARD_HEIGHT_KEY, height);
  };
  // Focus mode (Ctrl Shift F, View › Focus mode; paperboat-ui#67): every drawer of every view mode collapses (the
  // Variables, Navigator's; Commander's Board drawer; Lookout's Station and Flow drawers), so a mode switched to is
  // focused too; the same key opens them again as they were. The rail and the bar stay.
  const focusMode = useFocusMode({
    hidden: drawersOf(hidden, station),
    remember: "simplicial.focus",
    onHidden: (next) => dispatch({ type: "layout/drawers", hidden: next }),
  });
  const go = (p: Page) => {
    setStationPageOver(false); // a page of the window, the Flow too, leaves the station page that came over it
    dispatch({ type: "layout/go", page: p, station });
  };

  const inLinked = linkedLock(level, nodes);
  // a waiting station's Run starts it
  const cantRun = (running: boolean) =>
    whyNoRun({ running, opening: pending || openingFlow, connected: state.connection === "open", nodes });
  const whyNot = WAITS ? "" : well?.runWhy || well?.why || cantRun(underway);
  /** Arrange the Board, in view: its page in Navigator, its drawer open in Commander. */
  const arrangeBoard = () => {
    if (!arranging && mode === "navigator") setPage("board");
    if (!arranging && mode === "commander" && hid("bd")) fit.toggle("bd", false);
    setArranging((a) => !a);
  };
  // the flow's station, waiting for a person: it starts and the flow opens on it, and runs when that was Run
  const startWaiting = async (thenRun: boolean) => {
    if (thenRun) askRun(sessionStorage, OPENING.open!);
    else forgetRun(sessionStorage);
    if (!(await switchTo(OPENING.start!, OPENING.open!, { use: true, asked: true }))) forgetRun(sessionStorage);
  };
  startNow.current = () => void startWaiting(false);
  // a board takes fixed steps only: it is sent the solver that Run settings shows for it
  const sentSettings = board ? { ...runSettings, solver: solverOf(runSettings, state.runDefaults) } : runSettings;
  /** What a run, on a board too, or an upload is sent. */
  const sentWith = (graph: Graph) => ({
    flow_file: !file && launchFlow.current ? undefined : stationPath(file),
    graph,
    ...(state.station ? { station: state.station } : {}),
    ...(Object.keys(runSettings).length ? { settings: sentSettings } : {}),
    variables: state.variables,
  });
  /** Runs the flow; with `measure`, for the Tune window: one of its PIDs swings what it drives, and then the run ends. */
  const runWith = (measure?: Measure) => {
    if (WAITS) return void startWaiting(true);
    if (whyNot || openingFlowLeases.current > 0) return;
    setStationPageOver(false); // a run is watched on the flow, not behind the station page
    if (mode === "commander" && hid("bd") && !measure) fit.toggle("bd", false); // a run is watched on the Board
    const graph = resolveMasks(toGraph(nodes, edges, state.loaded?.flow));
    // the run has this for as long as it goes, whatever is edited here since: Tune measures no other in it
    took.current = { graph, variables: state.variables, station: state.station, julix: live, unseen: unseenIn(nodes) };
    sent.current = stoodAt(filled, state);
    if (board) return send({ type: "target.run", ...sentWith(graph) });
    send({ type: "graph.run", ...sentWith(graph), ...(measure ? { measure } : {}) });
  };
  const run = () => runWith();
  // Run on a waiting station started it: the flow, now open on it, runs
  // Upload: the board keeps the program and runs it alone
  const followed = boardState?.state === "running";
  // a flow with pins on its station has a choice of what is behind them, where there is a board to choose or one is named
  const pinned = useMemo(
    () => onPins(nodes, state.station, state.objects, state.blocks),
    [nodes, state.station, state.objects, state.blocks],
  );
  const choosable = pinned && (state.targets.length > 0 || !!runSettings.on);
  // with a model behind the pins every pin of the board stays off: there is nothing to leave on it
  const model = choosable && runSettings.behind !== "real";
  const cantUpload = well?.why || (model ? "only with the real pins" : cantRun(underway && !followed));
  const left = useLeft(boardState);
  const sendUpload = (controls?: Record<string, number>) => {
    setConfirming(null);
    if (!board || cantUpload) return;
    const graph = resolveMasks(toGraph(nodes, edges, state.loaded?.flow));
    left.uploading(board.id, programKey(graph, state.variables, sentSettings));
    send({ type: "target.upload", ...sentWith(graph), ...(controls ? { controls } : {}) });
  };
  // the Board's controls keep a value there: confirmed first, where the flow has one, from what each card shows (a
  // replay aside: `cards.latest` is what the run left, which the card shows again once it is closed)
  const upload = () => {
    if (!board || cantUpload) return;
    const controls = controlsOf(ran.nodes, cards.latest, state);
    if (controls.length) setConfirming(controls);
    else sendUpload();
  };
  // (the graph is put together only where this window left something on the board)
  const alone =
    !!left.left &&
    runsAlone(
      left.left,
      boardState,
      programKey(resolveMasks(toGraph(nodes, edges, state.loaded?.flow)), state.variables, sentSettings),
    );
  // a refusal about a block picks it
  const refused = boardState?.refused;
  const refusedNode = refused?.node;
  // (once for each refusal, not at each word of the station about the board)
  const refusal = refusedNode && `${refusedNode}\n${refused?.text}`;
  useEffect(() => {
    if (refusal) showBlockNow.current?.(refusal.slice(0, refusal.indexOf("\n")));
  }, [refusal]);
  const [runAfter, setRunAfter] = useState(RUN_AFTER);
  useEffect(() => {
    // a run asked for as the station started is dropped where the flow's board isn't there: the page says why, and
    // nothing runs by itself once the board is back
    if (runAfter && lost) setRunAfter(false);
    if (!runAfter || !file || whyNot || openingFlow) return;
    setRunAfter(false);
    run();
  }, [runAfter, file, whyNot, openingFlow]);
  // Julix's live variables: a param can be bound to the flow's variables, then the live ones they don't hide (the
  // station resolves them so)
  const live = useMemo(
    () => liveOf(state.remoteVariables, state.pageVariables),
    [state.remoteVariables, state.pageVariables],
  );
  // what a .pss on the canvas needs and you haven't: the notices at the top of the bay (fileNeeds.tsx)
  const { check: checkFile, notices: needsNotices } = useFileNeeds({
    toolkits: state.toolkits,
    blocks: state.blocks,
    restart: () => setRestartDue(true),
    waits: () => runsNow.current,
    log,
    showConsole: () => open("console"),
    failed,
  });
  // the subsystem files the Flow holds by link: saved, read, placed, located (flow/subsystemFiles.tsx)
  const {
    savePss,
    openLinks,
    placePss,
    pickedPss,
    placeCopy,
    locate,
    element: subsystemPicker,
  } = useSubsystemFiles({
    state,
    file,
    nodes,
    edges,
    setNodes,
    setEdges,
    level,
    shared: !!liveFlow,
    live,
    screenToFlowPosition,
    pickRoot,
    checkFile,
    notes,
    failed,
  });
  /** A card of the library's Subsystems shelf picked (at `at`: dropped there). A file of the hub or folder is linked, as
   *  Place a subsystem file… links it. A copy: a package's (it keeps the original), and any while the flow has no place
   *  to link from. */
  const placeShelved = (c: SubsystemCard, at?: { x: number; y: number }) => {
    if (c.path === undefined)
      return placeCopy(
        c.pss,
        c.id,
        `From the package ${c.package}: a copy, so it stays as it is when the package changes`,
        at,
      );
    if (flowRoot) return void pickedPss(c.path, at);
    placeCopy(c.pss, c.id, "The flow isn't saved yet, so it isn't linked", at);
  };
  // another person's run is stopped after asking; your own, from whichever window, at once
  const cancel = () => {
    const run = going;
    if (!run?.by) return send({ type: "run.cancel" });
    const stop = () => send({ type: "run.cancel", run: run.id });
    if (!someoneElses(run, state.person)) return stop();
    const title = `${nameOf(run.by)} is running ${fileName}. Stop it?`;
    setAskStop({ run: run.id, ask: { title, ok: "Stop", safe: true, run: stop } });
  };
  /** The next run's settings (the run notch's, Run settings…): a new speed reaches the run in progress at once. */
  const setRun = (next: RunSettings) => {
    const speed = (s: RunSettings) => s.speed ?? state.runDefaults.speed ?? 0;
    // another person's run goes at its starter's speed
    if (going && !someoneElses(going, state.person) && speed(next) !== speed(runSettings))
      send({ type: "run.speed", speed: speed(next), ...(going.by ? { run: going.id } : {}) });
    setRunSettings(next);
  };
  const errors = state.logs.filter((l) => l.level === "error").length;

  // the hub's files (the well's Files key: the kit's flyout over the bay) and its other apps (Switch app…, Alt A),
  // paperboat-ui#129: hubFiles.tsx
  const sharedView = useSharedHub(GUEST ? "simplicial" : undefined, file?.path ?? null);
  const filePeople = useMemo(() => filePeopleMap(people), [people]);
  const here = rootOf(ws),
    of = rootOf(file);
  const {
    fly,
    showFiles,
    filesUndo,
    restore,
    trashDialog,
    openHubFile,
    showResults,
    openSwitcher,
    openAnotherApp,
    chosenFiles,
    makeFrom,
    appLabels,
    flyout,
    previewWindow,
    switcherDialog,
  } = useHubFiles({
    sharedView,
    people: sharedView?.files ?? filePeople,
    names: hubNames,
    ws,
    recent,
    shared,
    guard,
    leaving,
    settled: settledForApp,
    openIn,
    example,
    active: file?.path,
    flow: {
      path: here && of && here.hub === of.hub && here.folder === of.folder ? file?.path : undefined,
      free: !file && !untitled,
      dirty: () => dirty.current,
      save: async () => {
        if ((await writeIn(of!, file!.path, true)) === false) throw new Error(CHANGED_IN_SAVE);
      },
      close: closeFile,
      open: (path) => void openIn(here!, path),
    },
    home: userHome,
    changed: () => readFlowsAgain(),
    notes,
    failed,
  });
  // Restored under another name, beside a file that took its own: the window goes on with it
  const movedTo = away?.moved;
  useEffect(() => {
    if (!movedTo || !of || dirty.current) return;
    // Opened anew under a value half typed, its field would enter it into the flow as it is loaded, which takes that
    // for saved: with the cursor in a field, the window only goes by the new name, as a live one does.
    const typing = typeof (document.activeElement as HTMLInputElement | null)?.selectionStart === "number";
    if (typing) goBy({ ...of, path: movedTo });
    else void openIn(of, movedTo);
  }, [movedTo]); // eslint-disable-line react-hooks/exhaustive-deps -- once for each place it goes to
  const astray = away && !(movedTo && !project.dirty) ? away : undefined;

  const picked = pickedOn(nodes);
  // Tune is for the one PID that is picked, else for the flow's only one; its window goes with its PID and its flow
  const pids = nodes.filter((n) => isBlock(n) && !n.data.missing && isPid(n.data.def));
  const pickedNodes = nodes.filter((n) => n.selected);
  const pid = pids.find((n) => pickedNodes.length === 1 && n.selected) ?? (pids.length === 1 ? pids[0] : undefined);
  const tuning = useMemo(
    () => ({ id: tuneOf, toggle: (id: string) => setTuneOf((was) => (was === id ? null : id)) }),
    [tuneOf],
  );
  const tuned = !!tuneOf && pids.some((n) => n.id === tuneOf);
  useEffect(() => {
    if (tuneOf && !tuned) setTuneOf(null);
  }, [tuneOf, tuned]);
  useEffect(() => setTuneOf(null), [state.flow]);
  // The station page shows while the window has a station and no flow in front, or comes over the open flow
  // (stationPageOver); the File menu's "a file is open" is about the flow, not the page.
  const noFlow = booted && !WITHOUT && !pending && !file && !untitled;
  const showStart = noFlow || (stationPageOver && booted && !WITHOUT && !pending);
  // what the page lists: the open folder or hub as the server lists it, read whenever the page shows (null: none is open;
  // undefined: being read), and what changes it (an import)
  const pageRoot = rootOf(ws);
  const [flowRows, setFlowRows] = useState<HubEntry[] | null | undefined>(null);
  const [flowsRead, readFlowsAgain] = useReducer((n: number) => n + 1, 0);
  useEffect(() => {
    if (!pageRoot) return void setFlowRows(null);
    if (!showStart) return;
    let live = true;
    setFlowRows((rows) => rows ?? undefined);
    void listHub(pageRoot).then(
      (rows) => live && setFlowRows(rows),
      () => live && setFlowRows([]),
    );
    return () => {
      live = false;
    };
  }, [showStart, ws?.hub, ws?.root, state.engine, flowsRead]); // eslint-disable-line react-hooks/exhaustive-deps -- pageRoot is ws's
  // the page over a flow ends with that flow: another is open, or the window goes to its Save as
  useEffect(() => setStationPageOver(false), [file?.path, untitled]);
  const scratchpad = state.engine === "scratchpad";
  const packaged = !!home && (home.where === "path" || home.where === "workspace");
  // a .pst or a station folder of the open folder or hub; a shared page has one hub, and its station's path is in it
  const packagePath =
    packaged && (GUEST || JSON.stringify(home.at) === JSON.stringify(pageRoot)) ? home.path : undefined;
  const stationFlows: FlowItem[] | null | undefined = !flowRows
    ? flowRows
    : scratchpad
      ? flowsOnScratchpad(flowRows, GUEST)
      : packagePath
        ? flowsOnPackage(flowRows, packagePath)
        : [];
  // Import a flow…: the picked file waits for the hub's Save as picker, which says where it goes
  const [importing, setImporting] = useState<Picked | null>(null);
  const pickImport = async (picked: File) => {
    try {
      setImporting(readPicked(picked.name, await picked.text()));
      setFilePick("import");
    } catch (e) {
      failed("simplicial.msg.not-imported", e, { name: picked.name });
    }
  };
  const importIn = async (root: Root, path: string, replace: boolean) => {
    const it = importing;
    setFilePick(null);
    setImporting(null);
    if (!it || !root.hub) return;
    const hub = hubOf(root.hub).name;
    try {
      const inHub = stationInHub(it.station, await listHub(root), GUEST);
      await writeFlowText(root, path, it.text, replace);
      const name = stem(path),
        where = importedWhere(hub, path);
      notes.show(
        inHub
          ? toast("simplicial.msg.flow-imported", { name, where })
          : toast("simplicial.msg.flow-imported-no-station", {
              name,
              station: stationWords(it.station),
              hub,
              where,
            }),
      );
      readFlowsAgain();
    } catch (e) {
      failed("simplicial.msg.not-imported", e, { name: baseName(path) });
    }
  };
  // the File menu is the kit's (the same in every app); the rest is Simplicial's own
  const files = fileItems(
    fileMenu({
      noun: "flow",
      workspace: ws,
      file: booted && !noFlow,
      hubs: hubs.length > 0,
      recent: recentItems,
      onNew: newProject,
      onOpenFile: () => void openFile(),
      onOpenFolder: () => void openFolder(),
      onConnect: hubsWindow(ws?.root),
      onSave: saveFile,
      onSaveAs: () => void saveFileAs(),
      onCloseFile: closeFile,
      onCloseWorkspace: closeWorkspace,
      onSettings: () => dispatch({ type: "dialogs/settings", page: "general" }),
    }),
    running,
    example ? READ_ONLY : "",
  );
  // Screenshot and annotate (the kit's): Save writes into the hub's or folder's screenshots/; none in an example
  const shotRoot = ws ? rootOf(ws) : null;
  // Save results… (simplicial#466): the run notch's ⋯, Run › Save results… (Ctrl Alt S) and a Scope's Export open it;
  // Paperboat's results service writes the file into the window's folder or hub from the run's results as they were kept
  const [resultsAsk, setResultsAsk] = useState<SaveResultsAsk | null>(null);
  const resultsWhy = whyNoResults(state.run ?? null, {
    running,
    root: !!shotRoot,
    readOnly: example ? READ_ONLY : "",
  });
  const askResults = (ask: SaveResultsAsk = {}) => {
    if (!resultsWhy) setResultsAsk(ask);
  };
  const writeResults = async (choice: ResultsChoice, replace: boolean) => {
    const kept = state.run?.results;
    if (!shotRoot || !kept) throw new Error(resultsWhy || "This run's results weren't kept");
    await saveResults(shotRoot, kept, choice, replace);
    setResultsAsk(null);
    notes.show(toast("simplicial.msg.results-saved", { path: choice.path, what: savedText(choice) }));
  };
  const shot = useScreenshot({
    app: "simplicial",
    folder: ws?.name,
    save:
      shotRoot && !example
        ? async (files) => {
            for (const f of files) await writeShot(shotRoot, f.path, f.data);
          }
        : null,
    // what is there: the name offered is free, and a file that is there isn't replaced without asking
    existing: shotRoot ? async () => (await listHub(shotRoot)).map((e) => e.path) : undefined,
    notify: notes.show,
  });
  // A shared hub's sign-out, from the hub window and the command: unsaved work is settled first.
  const signOut = () => leaving(hubPage.signOut);
  const commands = [
    ...files,
    ...registry(
      {
        mode,
        page: shownPage,
        station,
        hidden: hid,
        flowInView,
        focus: focusMode.on,
        console: consoleOpen,
        theme,
        running: underway,
        whyNot,
        resultsWhy,
        restartWhy,
        flow: {
          lock,
          undo: history.canUndo,
          redo: history.canRedo,
          copy: !!picked,
          paste: !!flow.current?.canPaste(),
          arrange: canArrangeFlow(nodes, level),
          picked: !lock && (nodes.some((n) => n.selected) || edges.some((e) => e.selected)),
          can: flow.current?.can,
          pid: pid?.id,
        },
        files: filesUndo,
        board: arranging,
        sampleTimes: sampleOverlay,
      },
      {
        setMode,
        go,
        toggle: fit.toggle,
        focus: focusMode.toggle,
        console: () => dispatch({ type: "dialogs/toggle", dialog: "console" }),
        setTheme: pickTheme,
        search: () => dispatch({ type: "dialogs/toggleSearch" }),
        run,
        cancel,
        player: () => player.current?.toggle(),
        station: () => open("picker"),
        runSettings: WITHOUT ? undefined : () => open("runSettings"),
        saveResults: () => askResults(),
        toolkits: WITHOUT ? undefined : () => dispatch({ type: "dialogs/toolkits" }),
        restart: restartStation,
        runtimes: () => void manageRuntimes().catch((e) => failed("simplicial.msg.launcher-not-opened", e)),
        report: () => window.open(ISSUES, "_blank", "noopener"),
        docs: openDocs,
        about: () => open("about"),
        shortcuts: () => dispatch({ type: "dialogs/settings", page: "shortcuts" }),
        undo: () => (filesUndo ? void filesUndo.steps.undo() : history.undo()),
        redo: () => (filesUndo ? void filesUndo.steps.redo() : history.redo()),
        cut: () => flow.current?.cut(),
        copy: () => flow.current?.copy(),
        paste: () => flow.current?.paste(),
        all: () => {
          go("flow");
          flow.current?.selectAll();
        },
        arrange: () => void flow.current?.arrange(),
        arrangeBoard,
        sampleTimes: () => setSampleOverlay((on) => !on),
        placePss,
        block: (act) => flow.current?.act(act),
        tune: () => {
          if (!pid) return;
          if (!flowInView) go("flow");
          setTuneOf(pid.id);
        },
      },
    ),
    ...(GUEST
      ? guestExampleCommands(examples, copyToHub, (e) =>
          notes.show(toast("simplicial.msg.example-needs-host", { name: e.name, package: e.package! })),
        )
      : exampleCommands(examples, (id) => void openAnExample(id), offerExample)),
    ...(GUEST && !sharedView ? [] : hubCommands({ onFiles: showFiles, onSwitch: openSwitcher })).map((c) => ({
      ...c,
      enabled: !!ws,
      why: "no folder open",
    })),
    // the command search's, not a menu's: the files are chosen in Show files
    {
      id: "package.make",
      label: MAKE_LABEL,
      menu: "files",
      group: "files",
      enabled: !!ws && chosenFiles.length > 0,
      why: ws ? describe(MAKE_WHY) : "no folder open",
      meta: chosenFiles.length ? `${chosenFiles.length} file${chosenFiles.length === 1 ? "" : "s"}` : undefined,
      run: () => makeFrom(chosenFiles),
    },
    ...(GUEST ? [{ ...hubPage.signOutCommand, run: signOut }] : []),
    ...shot.commands,
  ];
  // none while Save results is open: the kit's Dialog is modal and the registry waits (Ctrl R started a run behind it, simplicial#554)
  useShortcuts(booted ? commands : []);

  /** Quick add at a point: the cursor over the Flow, else a third down its middle; only where the Flow is in view. */
  const quickAdd = (at?: { x: number; y: number }) => {
    const r = flowBody.current?.getBoundingClientRect();
    if (!r || !flowInView || lock) return;
    dispatch({
      type: "dialogs/search",
      at: at ?? mouse.current ?? { x: r.left + r.width / 2 - 200, y: r.top + r.height / 3 },
    });
  };
  // Esc cancels a run, else leaves a replay (once nothing floats: menus, the Console and the search take Esc first); / is
  // quick add; F1 the docs (pageKeys.ts)
  usePageKeys(
    { booted, running, replay: !!state.replay, search: !!search },
    { cancel, "leave-replay": () => replay.exit(), "quick-add": () => quickAdd() },
  );
  // the other keys are the run's
  const hears = state.run?.status === "running" && !state.run.waiting && !someoneElses(state.run, state.person);
  useRunKeys(hears, send);

  // Ctrl K: the registry's commands, the catalog's blocks and the variables; quick add: the blocks alone, by toolkit
  const hasBoards = state.targets.length > 0;
  const blocks = useMemo(() => addableBlocks(state.blocks, hasBoards), [state.blocks, hasBoards]);
  // F1 in quick add: the chosen block's page
  const pageOf = useMemo(() => blockPages(state.toolkits), [state.toolkits]);
  const [chosenPage, setChosenPage] = useState<string>();
  /** A block in the middle of the Flow in view. */
  const addInMiddle: Placing["place"] = (b, params) => {
    const r = flowBody.current?.getBoundingClientRect();
    if (r) flow.current?.place(b, { x: r.left + r.width / 2, y: r.top + r.height / 2 }, params);
  };
  /** The same, the Flow brought in view first (its page slides in). */
  const addBlock: Placing["place"] = (b, params) => {
    if (flowInView) return addInMiddle(b, params);
    go("flow");
    window.setTimeout(() => addInMiddle(b, params), 520);
  };
  const placing: Placing = {
    // quick add: at its point; Ctrl K: in the middle
    place: (b, params) => (search?.at ? flow.current?.place(b, search.at, params) : addBlock(b, params)),
    lock,
    drawn: (b, params) => ({
      glyph: <BlockMark def={b} params={params} />,
      drawing: () => (
        <>
          <BlockDrawing def={b} params={params} />
          {search?.at && <ChosenPage id={pageOf(b)} onChosen={setChosenPage} />}
        </>
      ),
    }),
  };
  // Ctrl K lists stations from this station's local catalogue or the shared hub's running stations and visible packages.
  const chooseStation = (station: Found) =>
    guard((asked) => {
      if (station.url) {
        drop(asked);
        return openStation(station.url);
      }
      if (!GUEST || !ws?.hub || !station.path) return;
      const hub = ws.hub;
      void (async () => {
        try {
          const current = (await listHub({ hub })).find(
            (row) => row.kind === "file" && row.path === station.path,
          )?.station;
          if (!current?.name || !current.sha256 || !/^[a-f\d]{64}$/i.test(current.sha256))
            throw new Error("That station package is no longer available in this hub.");
          await switchTo({ hub, path: station.path }, null, { sha256: current.sha256, leaving: () => drop(asked) });
        } catch (e) {
          failed("simplicial.msg.station-not-started", e, { station: station.name });
        }
      })();
    });
  const connected = useMemo(() => {
    const station = connectedSharedScratchpad(GUEST && state.connection === "open", state.engine, URL_, APP_BASE);
    return station
      ? { url: `${APP_BASE}/ws/station/${station.port}`, name: station.engine, port: station.port }
      : undefined;
  }, [state.connection, state.engine]);
  const stations = useStations(!!search && !search.at, 0, URL_, connected, ws?.hub).found;
  const block = useBlockAfterInstall({
    blocks: state.blocks,
    ready: state.connection === "open" && !lock,
    restartWhy,
    away: state.connection !== "open",
    restart: restartStation,
    place: addBlock,
  });
  // what other apps offer and what isn't installed, from Paperboat's list
  const fromPaperboat = usePaperboatRows({
    app: APP,
    read: paperboatList,
    listen: useMemo(() => listListen(subscribe), [subscribe]),
    searching: !!search && !search.at,
    plan: packagePlan,
    install: installPackage,
    show: notes.show,
    // a block goes on the flow where the station loads every toolkit, and can start again now
    uses: state.workspace && !lock && !restartWhy ? { block } : undefined,
    guest: GUEST ? { apps: sharedView?.targets.map((t) => t.app) ?? [] } : undefined,
    openApp: openAnotherApp,
    showApps: () => void openApps().catch((e) => failed("simplicial.msg.launcher-not-opened", e)),
    openExample: (id) => void openAnExample(id),
    offerExample,
  });
  const packages = useMemo(
    () => packageNames(fromPaperboat.rows, state.toolkits),
    [fromPaperboat.rows, state.toolkits],
  );
  const blockList = blockItems(blocks, { ...placing, names: packages });
  // a toolkit installed while the page is open: its blocks can be found before the station has them
  const waiting = waitingBlocks(fromPaperboat.rows, {
    blocks: state.blocks,
    toolkits: state.toolkits,
    every: !!state.workspace, // only the scratchpad has it
    guest: GUEST,
    due: state.restartDue ? (running ? "after-runs" : "now") : undefined,
  });
  /** A variable, from a param bound to it or from Ctrl K: the Variables card open, its row in view and picked. */
  const [ledTo, setLedTo] = useState<{ name: string } | null>(null);
  const showVariable = (name: string) => {
    fit.toggle("r", false);
    setLedTo({ name });
  };
  const searchList: SearchItem[] = search?.at
    ? blockList
    : [
        ...searchItems({
          commands,
          blocks: [...blockList, ...waiting],
          stations,
          url: URL_,
          openStation: chooseStation,
          variables: state.variables,
          varValues: state.varValues,
          showVariables: showVariable,
        }),
        ...fromPaperboat.items,
        ...settingItems(SETTING_PAGES, (page) => dispatch({ type: "dialogs/settings", page })),
        ...GUIDE_ITEMS,
      ];

  // a finished clock run on the timeline: the notch's line scrubs it (ReplayBar.tsx)
  const span =
    !running && state.runDefaults.mode === "clock" && state.run ? runSpan(state.traces, state.sceneHistory) : null;
  // what stands in the player's place: the flow's board, or that the station hasn't got it
  const wellBoard = board ?? (lostOn ? { name: lostOn, short: lostOn } : undefined);
  const targetControls: TargetControls | undefined = wellBoard &&
    well && {
      def: wellBoard,
      emulated: !!runSettings.emulated,
      well,
      port: boardState?.port,
      live: followed,
      alone,
      cantUpload,
      onUpload: upload,
      onEnd: () =>
        board && send({ type: "target.end", on: board.id, ...(runSettings.port ? { port: runSettings.port } : {}) }),
      onSettings: WITHOUT ? undefined : () => open("runSettings"),
    };
  const pinChoice: PinChoice | undefined = choosable
    ? {
        targets: state.targets,
        value: runSettings,
        locked: underway ? "Stop the run first" : "",
        onChange: (change) => setRun(changed({ ...runSettings, ...change }, state.runDefaults)),
      }
    : undefined;
  const notch = (
    <RunNotch
      run={going ?? state.run ?? null}
      running={underway}
      target={targetControls}
      pins={pinChoice}
      person={state.person}
      whyNot={whyNot}
      onRun={run}
      waits={WAITS ? waitsShort(WHY) : undefined}
      onStart={() => startNow.current()}
      onCancel={cancel}
      clock={state.runDefaults.mode === "clock"}
      defaults={state.runDefaults}
      value={runSettings}
      onChange={setRun}
      replay={state.replay}
      playback={state.playback}
      span={span}
      controls={replay}
      note={
        span
          ? thinNote(state.sceneHistory.thinned, state.sceneHistory.span(), state.sceneHistory.frames.length)
          : undefined
      }
      native={state.native}
      failed={state.run?.error ?? (state.failed.length ? `${state.failed[0]} failed` : state.run?.logged)}
      onSettings={WITHOUT ? undefined : () => open("runSettings")}
      saveResults={{ why: resultsWhy, run: () => askResults() }}
      handle={player}
    />
  );
  const [hoverVar, setHoverVar] = useState<string | null>(null); // the Variables row the pointer is on: its blocks are marked
  const showBlockNow = useRef<(id: string) => void>(undefined);
  const boundable = useMemo(() => bindable(state.variables, live), [state.variables, live]);
  const vars = useMemo(
    () => ({
      list: boundable,
      values: state.varValues,
      show: (name: string, group?: string) => (group ? showBlockNow.current?.(group) : showVariable(name)),
      hover: hoverVar,
      hints: boundable.map((v) => ({
        name: v.name,
        of: v.type,
        type: typeLine(v),
        value: valueText(v.expr ? state.varValues[v.name] : (v.value ?? state.varValues[v.name]), v.type),
      })),
    }),
    [boundable, state.varValues, hoverVar],
  ); // eslint-disable-line react-hooks/exhaustive-deps
  /** A block picked in the Console, the Station or the Board: the Flow page, the block picked on the canvas, on its
   *  level, in view. */
  const showBlock = (id: string) => {
    go("flow");
    const n = nodes.find((x) => x.id === id);
    if (!n) return;
    setNodes((ns) => selectOnly(ns, id));
    setLevel(shownLevel(n, nodes));
    window.setTimeout(() => void fitView({ nodes: [{ id }], duration: 300, maxZoom: 1.2, padding: 0.6 }), 520); // once the page has slid in
  };
  showBlockNow.current = showBlock;
  // a pane that is a side panel in this mode; Lookout's Station and Flow are sized by their edge, the grid following
  const drawer = (p: Pane, on: boolean) =>
    on
      ? {
          ...fit.panel(p),
          ...(p === "st"
            ? { width: stationW, onWidth: setStationW, mainMin: PAGES_MIN, defaultWidth: LOOK_W.st }
            : p === "fl"
              ? { width: flowW, onWidth: setFlowW, mainMin: PAGES_MIN, defaultWidth: LOOK_W.fl }
              : {}),
        }
      : {};
  const inert = (p: Page) => mode === "navigator" && p !== shownPage;

  return (
    <DocsScope docs={docsAt()}>
      <div
        className={`win frame${still ? " still" : ""}${station ? "" : " nost"}${(["st", "fl", "bd"] as Pane[]).map((p) => (shut(p) ? ` hide-${p}` : "")).join("")}`}
        data-mode={mode}
      >
        <Morph
          app="simplicial"
          label="Simplicial"
          ready={booted}
          failed={!!startFailed && !installing}
          say="Starting the station"
          before={settledForApp}
        />
        {/* its server or its station another's now (their session stopped, another took the port): it says so (#395) */}
        <HelpScope id={HELP["server-gone"]}>
          <ServerGone app="Simplicial" url={URL_ ? [PAGE_SERVER, URL_] : PAGE_SERVER} />
        </HelpScope>
        {putOut && !saidSo && (
          <TakenOut by={putOut.by} download={sharing.keepDraft()} onClose={() => setSaidSo(true)} />
        )}
        <Bar
          people={
            sharedView ? (
              <HubPeople hub={sharedView} open={(p) => openHubFile(p, { explicit: true })} />
            ) : (
              hub && <People people={people} open={(path) => guard((asked) => void openIn({ hub }, path, asked))} />
            )
          }
          booted={booted}
          commands={commands}
          well={
            ws && (
              <WorkspaceWell
                workspace={ws}
                home={userHome}
                recent={recentItems}
                hubs={hubs}
                opening={opener.opening}
                onOpenFolder={() => void openFolder()}
                onClose={GUEST ? undefined : closeWorkspace}
                onLeave={leave}
                onFiles={showFiles}
                filesOpen={fly}
                barFold={1}
                onSignOut={GUEST ? signOut : undefined}
                hubData={hubData}
              />
            )
          }
          mode={mode}
          onMode={setMode}
          station={station}
          fit={fit}
          console={consoleOpen}
          onConsole={() => dispatch({ type: "dialogs/toggle", dialog: "console" })}
          errors={errors}
          conKey={conKey}
          notes={notices}
        />

        {!booted ? (
          <StationSplash
            ready={!!state.starter.graph}
            onReady={() => setBooted(true)}
            onLog={showLog}
            start={portTaken && !gaveUp ? { ...start, failed: null } : start}
            retrying={retrying}
            url={URL_}
            retry={
              OPENING.start
                ? () => void switchTo(OPENING.start!, OPENING.open ?? null, { use: OPENING.use, asked: true })
                : undefined
            }
            without={
              OPENING.open
                ? () =>
                    reloadAt(
                      `${location.pathname}?${toSearch({ open: OPENING.open, nostation: true }, location.search)}${location.hash}`,
                    )
                : undefined
            }
            failed={failed}
          />
        ) : (
          <>
            <PageRail
              help={HELP.pages}
              label="Pages"
              page={shownPage}
              onPage={(p) => go(p as Page)}
              aside={mode !== "navigator"}
              pages={[
                {
                  id: "station",
                  label: "Station",
                  icon: "a-station",
                  keys: "Alt 1",
                  why: station ? undefined : NO_STATION,
                },
                { id: "flow", label: "Flow", icon: "a-flow", keys: "Alt 2" },
                { id: "board", label: "Board", icon: "a-board", keys: "Alt 3", count: running ? "live" : undefined },
              ]}
            />
            <div className="main">
              <div className="pages bay">
                {flyout}
                {previewWindow}
                {/* every line over the flow stands here, under one rule (app.css .bay-lines): a new one is right
                    by itself */}
                <div className="bay-lines">
                  {opened && (
                    <div style={{ display: "contents" }} data-help={HELP["example-banner"]}>
                      <ExampleBanner
                        name={opened.name}
                        pkg={examplePackage(
                          examples.find((x) => x.id === opened.id && x.source !== "index") ?? {
                            package: null,
                            version: null,
                          },
                        )}
                        folder={opened.to && tilde(opened.to, userHome)}
                        onCopy={copyExampleTo}
                      />
                    </div>
                  )}
                  {astray && !showStart && (
                    <GoneBanner
                      onRestore={astray.trash ? () => restore(astray.trash!, file!.path) : undefined}
                      onSaveAs={() => void saveFileAs()}
                      onDownload={() => void downloadCopy()}
                    />
                  )}
                  {needsNotices}
                  {lost && (
                    <Banner
                      icon="error"
                      keys={
                        lost.command ? (
                          <Key size="sm" onClick={() => notes.copy(lost.command!, "Command")}>
                            Copy
                          </Key>
                        ) : undefined
                      }
                    >
                      {lost.text}
                      {lost.command && <CommandLine command={lost.command} copy={false} />}
                    </Banner>
                  )}
                  {refused && overFlow(refused) && (!refusedNode || nodes.some((n) => n.id === refusedNode)) && (
                    <Banner
                      icon="error"
                      keys={
                        refused.why === "block" && refusedNode ? (
                          <Key size="sm" onClick={() => flow.current?.remove(refusedNode)}>
                            Take it out
                          </Key>
                        ) : refused.command ? (
                          <Key size="sm" onClick={() => notes.copy(refused.command!, "Command")}>
                            Copy
                          </Key>
                        ) : undefined
                      }
                    >
                      {refused.text}
                      {refused.command && <CommandLine command={refused.command} copy={false} />}
                    </Banner>
                  )}
                </div>
                {showStart && (
                  <StationPage
                    name={scratchpad ? SCRATCHPAD_NAME : packaged ? home.name : state.engine}
                    version={packaged ? home.version : undefined}
                    line={
                      scratchpad
                        ? SCRATCHPAD_LINE
                        : packaged
                          ? tilde(
                              stationWhere(home, (id) => hubOf(id).name),
                              userHome,
                            )
                          : URL_.replace(/^wss?:\/\//, "")
                    }
                    package={!scratchpad && packaged && home.path.endsWith(".pst")}
                    provides={providesOf(state.blocks, state.engine, scratchpad)}
                    flows={stationFlows ? openFirst(stationFlows, file?.path) : stationFlows}
                    hub={ws?.kind === "hub"}
                    hubs={hubs.length > 0}
                    recent={recent}
                    home={userHome}
                    opening={opener.opening}
                    onChooseStation={() => open("picker")}
                    onOpenPst={() => void openFile(["pst"])}
                    onNew={newProject}
                    onFlow={(f) => (f.open ? setStationPageOver(false) : pageRoot && void openIn(pageRoot, f.path))}
                    onImport={(f) => void pickImport(f)}
                    onOpenFolder={() => void openFolder()}
                    onOpenFile={() => void openFile()}
                    onConnect={hubsWindow(ws?.root)}
                    onRecent={openRecent}
                  />
                )}
                <div
                  ref={pcol}
                  className="pcol"
                  hidden={showStart}
                  style={
                    {
                      "--i": pages.indexOf(shownPage),
                      // Lookout's drawers: the columns are the panels' widths (a hidden one is a slim bar: app.css)
                      ...(mode === "lookout"
                        ? {
                            ...(shut("st") ? {} : { "--stw": `${stationW}px` }),
                            ...(shut("fl") ? {} : { "--flw": `${flowW}px` }),
                          }
                        : {}),
                    } as CSSProperties
                  }
                >
                  <Split
                    className="commander-board-split"
                    direction="column"
                    sized="end"
                    size={boardSplitSize}
                    defaultSize={BOARD_HEIGHT}
                    min={BOARD_HEIGHT_MIN}
                    max={boardHeightMax}
                    otherMin={boardSplitOtherMin}
                    onSize={keepBoardHeight}
                    label="Board height"
                  >
                    <div className="commander-pages">
                      {station && (
                        <StationPanel
                          state={state}
                          send={send}
                          view={stationView}
                          inert={inert("station")}
                          focus={shownPage === "station"}
                          drawer={drawer("st", mode === "lookout")}
                          locked={running || example}
                          changed={changes.overrides.objects}
                          onBlock={showBlock}
                          vars={vars}
                        />
                      )}
                      <SavedAt.Provider value={place}>
                        <FlowPanel
                          inert={inert("flow")}
                          focus={shownPage === "flow"}
                          drawer={drawer("fl", mode === "lookout")}
                          file={file ? fileName : "untitled.psf"}
                          where={file ? [ws?.name, file.path].filter(Boolean).join(" · ") : "Not saved yet"}
                          taken={!!project.baseline && !openingFlow}
                          dirty={project.dirty}
                          live={!!liveFlow}
                          room={
                            liveFlow?.room && file?.hub
                              ? { hub: file.hub, path: file.path, session: liveFlow.room, shared: liveFlow.shared }
                              : undefined
                          }
                          sharing={
                            original && file?.hub && ws?.hub === file.hub && !example && !WITHOUT && !astray
                              ? !putOut
                                ? sharing.control(project, GUEST && autoJoin)
                                : {
                                    label: putOut.by === undefined ? "Access ended" : "Taken out",
                                    title: out,
                                    click: () => setSaidSo(false),
                                  }
                              : undefined
                          }
                          locked={lock}
                          // blocks that only feed stand-ins are no part of a board's program: with a model behind
                          // its pins they run on this computer
                          board={model ? undefined : targetOf(state.targets, runSettings.on)}
                          pinBoard={pinBoardOf(state.targets, runSettings.on)}
                          onLibrary={() => open("library")}
                          body={flowBody}
                          mouse={mouse}
                          runStates={runStates}
                          onBlocks={onBlocks}
                          latest={latest}
                          vars={vars}
                          tune={tuning}
                          boardLive={boardLive}
                          sampleTimes={sampleOverlay ? state.sampleTimes : undefined}
                          over={
                            tuneOf &&
                            tuned && (
                              <TuneWindow
                                key={tuneOf}
                                id={tuneOf}
                                nodes={nodes}
                                edges={edges}
                                flow={state.loaded?.flow}
                                variables={state.variables}
                                julix={live}
                                values={state.varValues}
                                station={state.station}
                                file={flowPath}
                                connected={state.connection === "open"}
                                send={send}
                                subscribe={subscribe}
                                run={{
                                  // your run, started by this window: one from before a reload takes no Measure
                                  ...{
                                    going: hears && !state.run?.by,
                                    at: state.run?.simTime,
                                    until: state.run?.duration,
                                  },
                                  next: Number(runSettings.duration ?? state.runDefaults.duration ?? 0),
                                  took,
                                }}
                                whyNot={
                                  board
                                    ? "Measure runs on this computer: set Runs on to This computer"
                                    : hears && state.run?.by
                                      ? NOT_STARTED_HERE
                                      : whyNot
                                }
                                start={runWith}
                                lock={lock}
                                variableLock={(v) => variableLock(v, varsLocked, varsReadOnly)}
                                readOnly={example ? READ_ONLY : ""}
                                setNodes={setNodes}
                                onClose={() => setTuneOf(null)}
                              />
                            )
                          }
                          blocks={state.blocks}
                          toolkits={state.toolkits}
                          connectors={state.connectors}
                          nodes={nodes}
                          edges={edges}
                          setNodes={setNodes}
                          setEdges={setEdges}
                          onNodesChange={onNodesChange}
                          onEdgesChange={onEdgesChange}
                          active={booted && flowInView}
                          minimap={minimap && mode === "navigator" && shownPage === "flow"}
                          level={level}
                          setLevel={setLevel}
                          lock={lock || inLinked}
                          controls={flow}
                          onQuickAdd={quickAdd}
                          onMask={setMaskOf}
                          fit={FIT}
                          onLocate={locate}
                          onSubsystem={placeShelved}
                          onRefused={(why) => notes.show(toast("simplicial.msg.wire-refused", { why }))}
                        />
                      </SavedAt.Provider>
                    </div>
                    <BoardPanel
                      inert={inert("board")}
                      focus={shownPage === "board"}
                      main={mode === "lookout"}
                      drawer={drawer("bd", mode === "commander")}
                      folded={mode === "commander" && hid("bd")}
                      onArrange={arrangeBoard}
                      state={cards}
                      send={send}
                      monitors={monitors}
                      layout={layout}
                      custom={!!saved}
                      onSave={setBoard}
                      arrange={arranging}
                      onBlock={showBlock}
                      taps={taps}
                      onTap={tap}
                      picture={boardPicture(
                        targetOf(state.targets, runSettings.on),
                        state.target,
                        nodes,
                        runSettings.dt ?? state.runDefaults.dt ?? ENGINE.dt,
                        runSettings.emulated,
                      )}
                      saveResults={{
                        why: resultsWhy,
                        run: (monitor, range) => askResults({ monitor, range }),
                      }}
                      onToolkits={
                        WITHOUT
                          ? undefined
                          : (name) => {
                              dispatch({ type: "dialogs/toolkits", asked: name });
                            }
                      }
                    />
                  </Split>
                </div>
                {!showStart && notch}
              </div>
              <Variables
                {...fit.panel("r")}
                width={varsW}
                onWidth={setVarsW}
                list={state.variables}
                values={state.varValues}
                error={state.varError}
                locked={varsLocked}
                readOnly={varsReadOnly}
                onHover={setHoverVar}
                ledTo={ledTo}
                onLeave={() => setLedTo(null)}
                renameError={(from, to) => {
                  try {
                    if (liveFlow) keptByObjects(from, "rename", original?.overrides, state.station);
                    renameDefinitions(state.variables, from, to, live);
                    renamedIn(nodes, from, to, live);
                    if (!liveFlow) {
                      renamedObjects(state.station, from, to, live);
                      renamedKept(kept, from, to, live);
                    }
                    return "";
                  } catch (e) {
                    return e instanceof Error ? e.message : String(e);
                  }
                }}
                onChange={(variables, rename) => {
                  if (variables.length < state.variables.length) {
                    try {
                      for (const { name } of state.variables)
                        if (!variables.some((v) => v.name === name)) {
                          if (liveFlow) keptByObjects(name, "remove", original?.overrides);
                          renamedObjects(state.station, name);
                          renamedKept(kept, name);
                          if (liveFlow) {
                            renameDefinitions(variables, name);
                            renameBindings(project.view.flow, name);
                          }
                        }
                    } catch (error) {
                      return failed("simplicial.msg.not-saved", error, { name: fileName });
                    }
                  }
                  if (rename) setNodes(renamedIn(nodes, rename.from, rename.to, live));
                  if (rename && !liveFlow) setKept(renamedKept(kept, rename.from, rename.to, live));
                  // a live flow doesn't share the station's objects: each window's stay as they are
                  sendVariables(
                    variables,
                    rename && !liveFlow ? renamedObjects(state.station, rename.from, rename.to, live) : state.station,
                  );
                }}
                starter={state.starter.variables}
                changed={changedVars}
                station={state.engine}
                live={live}
                liveFrom={state.remoteSource || state.pageSource}
              />
            </div>
          </>
        )}

        {(picker || (!booted && retrying && !startFailed && !OPENING.start && !pending)) && (
          <StationPicker
            current={URL_}
            hub={ws?.hub}
            connected={connected}
            wait={!booted}
            onClose={() => close("picker")}
            onStation={chooseStation}
            onAddress={(url) => leaving(() => openStation(url))}
            onOpenPst={() => void openFile(["pst"])}
            recentPst={recent.filter((e) => e.kind === "file" && e.path.endsWith(".pst")).map((e) => e.path)}
            onRecent={openRecentFile}
          />
        )}
        {about && <AboutWindow engine={state.engine} version={state.version} onClose={() => close("about")} />}
        {resultsAsk && state.run && (
          <SaveResultsDialog
            run={state.run}
            monitors={Object.keys(monitors)}
            flowPath={file?.path}
            fidelity={fidelity(runSettings, state.runDefaults)}
            board={
              state.run.board &&
              `${state.run.emulated ? "emulated " : ""}${targetOf(state.targets, state.run.board)?.short ?? state.run.board}`
            }
            ask={resultsAsk}
            onSave={writeResults}
            onClose={() => setResultsAsk(null)}
          />
        )}
        {askStop && <AskDialog ask={askStop.ask} onClose={() => setAskStop(null)} />}
        {confirming && board && (
          <UploadDialog
            board={board.short}
            controls={confirming}
            onUpload={sendUpload}
            onClose={() => setConfirming(null)}
          />
        )}
        {runDialog && (
          <RunSettingsDialog
            defaults={state.runDefaults}
            value={runSettings}
            onChange={setRun}
            onClose={() => close("runSettings")}
            name={state.engine || undefined}
            integrated={state.run?.integrated}
            targets={state.targets}
            target={target}
            flowName={file ? stem(file.path) : undefined}
          />
        )}
        {settings && (
          <HelpScope id={HELP.settings}>
            <SettingsWindow
              key={settings}
              page={settings}
              onClose={() => close("settings")}
              settings={shared}
              set={set}
              station={state.engine || undefined}
              address={URL_}
              runDefaults={state.runDefaults}
              workspace={ws}
              home={userHome}
              commands={commands}
            />
          </HelpScope>
        )}
        {consoleOpen && (
          <HelpScope id={HELP.console}>
            <ConsoleWindow
              logs={consoleLines(state.logs, state.flow)}
              errors={errors}
              onClose={() => close("console")}
              triggerRef={conKey}
              onBlock={
                booted
                  ? (id) => {
                      close("console");
                      showBlock(id);
                    }
                  : undefined
              }
            />
          </HelpScope>
        )}
        {toolkits && (
          <HelpScope id={HELP.toolkits}>
            <Toolkits
              toolkits={state.toolkits}
              connected={state.connection === "open"}
              version={state.version}
              station={state.engine || undefined}
              asked={toolkits.asked}
              send={send}
              restart={restartStation}
              restartWhy={restartWhy}
              onClose={() => {
                close("toolkits");
              }}
            />
          </HelpScope>
        )}
        {maskOf && (
          <MaskDialog
            id={maskOf}
            nodes={nodes}
            known={boundable}
            setNodes={setNodes}
            lock={lock}
            board={pinBoardOf(state.targets, runSettings.on)}
            onClose={() => setMaskOf(null)}
            onSave={(path, replace) =>
              savePss(maskOf, path, replace).catch((e) => {
                if (e.msg === FLOW_EXISTS) return "taken" as const;
                failed("simplicial.msg.not-saved", e, { name: path });
                return null;
              })
            }
          />
        )}
        {library && !lock && (
          <BlockLibrary
            blocks={blocks}
            toolkits={state.toolkits}
            subsystems={shelf}
            names={packages}
            onClose={() => close("library")}
            onToolkits={() => {
              close("library");
              dispatch({ type: "dialogs/toolkits" });
            }}
            used={nodes
              .filter(isBlock)
              .reduce<Record<string, number>>(
                (m, n) => ({ ...m, [n.data.def.type]: (m[n.data.def.type] ?? 0) + 1 }),
                {},
              )}
            onAdd={(b) => {
              addInMiddle(b);
              close("library");
            }}
            onPlace={(c) => {
              close("library");
              placeShelved(c);
            }}
          />
        )}
        {switcherDialog}
        {trashDialog}
        {search && (
          <HelpScope id={chosenPage ?? HELP.search}>
            {search.at ? (
              <QuickAdd
                at={search.at}
                items={searchList}
                blocks={blocks}
                placing={placing}
                onClose={() => close("search")}
              />
            ) : (
              <Search
                items={searchList}
                app="simplicial"
                picked={picked}
                footer={(sel) => exampleFooter(examples, sel)}
                start={firstSteps(FIRST, searchList)}
                onClose={() => close("search")}
              />
            )}
          </HelpScope>
        )}
        {subsystemPicker}
        {fromPaperboat.offer && <HelpScope id={HELP["example-offer"]}>{fromPaperboat.offer}</HelpScope>}
        <WorkflowDialogs
          ws={ws}
          wsHub={wsHub}
          home={userHome}
          hubs={hubs}
          hubOf={hubOf}
          finding={finding}
          foundIt={foundIt}
          openIn={openFromDialog}
          saveName={file ? stem(file.path) : state.engine}
          saveFolder={file && file.hub === wsHub?.id ? folderOf(file.path) : undefined}
          saveIn={saveIn}
          importing={importing}
          importFolder={stationFlows?.[0] && folderOf(stationFlows[0].path)}
          importIn={importIn}
          closeImport={() => {
            setFilePick(null);
            setImporting(null);
          }}
          openLocal={() => openLocal()}
          workInFolder={workInFolder}
          apps={appLabels}
          notes={notices}
          offer={offer}
          copyTo={copyTo}
          openPath={openPath}
        />
        <UnsavedAsk
          name={askedName}
          dirty={dirty}
          write={() => {
            const root = rootOf(file);
            return root && file ? writeIn(root, file.path, true) : null;
          }}
          saveAs={() => void saveFileAs()}
          failed={failed}
        />
        {project.notice && <ProjectNotice notice={project.notice} onClose={project.close} />}
        {review && (
          <Review
            misfits={kept}
            station={home ? named(home) : state.engine}
            file={file ? stem(file.path) : "this flow"}
            onApply={(keep) => {
              setKept(keep);
              close("review");
            }}
            onClose={() => close("review")}
          />
        )}
        {shot.element}
        <DocsWindow docs={docsWindow} shortcuts={() => dispatch({ type: "dialogs/settings", page: "shortcuts" })} />
        <Toasts toasts={notices.toasts} onDismiss={notes.dismiss} />
      </div>
    </DocsScope>
  );
}
