import type { Entity as StageEntity, MeshFiles } from "@paperboatlab/ui/stage";
import { heardServer, serverFetch, serverReplaced } from "@paperboatlab/ui/workspace";
import { playOn, startOrStop, usePlayClock } from "@paperboatlab/ui/plot";
import { useCallback, useEffect, useReducer, useRef } from "react";
import { PAGE_SERVER, GUEST, isOut } from "./hubs.ts";
import { withObjects } from "./variableEdits.ts";
import { TraceStore } from "./traces.ts";
import { runRouter } from "./flowRuns.ts";
import { ReplayStore, runSpan, type Playback, type ReplayState } from "./replay.ts";
import { type FilePiece, filePiece, type StationFiles, stationFiles, stationMeshes } from "./stationFiles.ts";
import { nextTarget, type TargetState } from "./target.ts";
import type {
  BlockDef,
  ClientMsg,
  Connectors,
  BoardLayout,
  Entity,
  FlowType,
  Formulas,
  Graph,
  ObjectDef,
  Person,
  RunSettings,
  RunStatus,
  ServerMsg,
  Station,
  StationFlow,
  StationFlow0,
  StationView,
  TargetDef,
  ToolkitStatus,
  Variables,
  VectorComponent,
  View,
} from "./protocol.ts";

/** The run the station is on, or last ran. */
export type RunState = {
  id: string;
  progress: number;
  status: "running" | RunStatus;
  waiting?: boolean;
  startedAt?: number;
  simTime?: number;
  /** How long it goes, s (0: until cancelled): the run's own, whatever this window's next run has. */
  duration?: number;
  /** The board that computed it, by its target's id (Save results… names it); absent: this computer did. */
  board?: string;
  /** That board was an emulated one. */
  emulated?: boolean;
  /** The speed the run took during it (run.speed, #219); absent: the one it started with. */
  speed?: number;
  /** Where the run was (wall clock, ms, and its own clock) when it took that speed: pacing goes on from there. */
  pacedFrom?: { at: number; simTime?: number; progress: number };
  /** How its solver took part (run.finished.integrated): Run settings says what changes nothing. */
  integrated?: "none" | "clock" | "solver";
  /** Why it failed, as its host said (run.finished.error: a station module that ran out of memory in Paperboat's
   *  station host). The run notch says it before anything else. */
  error?: string;
  /** The last error it logged that names no block (a setting the station refused): the run notch says it when no
   *  block failed the run. */
  logged?: string;
  /** A value that is no finite number stopped the run: the page's message of it, the block or station object where it
   *  began, and when (the engine's log line): the run's toast says those. */
  unbounded?: { msg: "simplicial.msg.not-finite" | "simplicial.msg.not-a-number"; block: string; t: string };
  /** Where the engine kept its results, every sample (run.finished.results): Save results… writes them from there. */
  results?: Extract<ServerMsg, { type: "run.finished" }>["results"];
  /** The station goes on with it when a connection that watches it goes: it said which flow it is of (flow.watch). */
  outlives?: boolean;
  /** This connection went while it ran: the station says it again once the window is back, or runs it no more. */
  cut?: boolean;
  /** Who started it, on a watched run this connection didn't start: another person, or another window of the same one. */
  by?: Person;
  /** Waiting: whose run is right before it. */
  after?: Person;
  /** Its starter is gone: it stops at this time (Date.now(), ms) unless their person is back. */
  stopsAt?: number;
  /** It stopped because its starter went away. */
  abandoned?: boolean;
  /** The station said it ended (run.finished): news even if the page never drew it running (news.ts). */
  finished?: boolean;
  /** It had ended before this connection came to its flow (run.finished.past): shown, and no news. */
  past?: boolean;
  /** Who stopped it, on a watched run somebody stopped. */
  stoppedBy?: Person;
};

/** A watched run of another person's. `person`: who this connection is (hello.person). */
export const someoneElses = (run: RunState | null | undefined, person: string | undefined): boolean =>
  !!run?.by && run.by.person !== person;
/** A person of a shared hub by name. */
export const nameOf = (p: Person): string => p.name ?? "Somebody";

/** What the Console says of a watched run's end beyond the run's own lines. `why`: what failed it, if it did. */
function endSaid(run: RunState, person: string | undefined, why: string | undefined): string | undefined {
  if (someoneElses(run, person)) {
    if (run.abandoned) return `stopped: ${nameOf(run.by!)} disconnected`;
    if (run.status === "failed") return `${nameOf(run.by!)}'s run failed${why ? `: ${why}` : ""}`;
  } else if (run.stoppedBy && run.stoppedBy.person !== person) return `${nameOf(run.stoppedBy)} stopped your run`;
  return undefined;
}

/** Each block's resolved sample time in the last run (run.sample_times, #126), by node id. */
export type SampleTimes = Extract<ServerMsg, { type: "run.sample_times" }>["nodes"];

/** What a package change made anywhere did to the toolkits (toolkits.status' `changed`). */
export type ToolkitChanged = NonNullable<Extract<ServerMsg, { type: "toolkits.status" }>["changed"]>;

export type EngineState = {
  connection: "connecting" | "open" | "closed";
  engine: string;
  /** The Paperboat build serving the station (hello.version); absent: an older station. */
  version?: string;
  /** Why this C++ station runs natively, not from its module (hello.native, paperboat#392): the run notch says it. */
  native?: string;
  /** How the Station page shows the station (from hello). */
  stationView: StationView;
  /** The station's run defaults (from hello); empty if it didn't say. */
  runDefaults: RunSettings;
  /** Available optional toolkits and their installation status (from hello and toolkits.status). */
  toolkits: ToolkitStatus[];
  /** The last toolkit change made anywhere (paperboat#258; toolkits.status' `changed`): a new object for each. */
  toolkitChange?: ToolkitChanged;
  /** The station said it starts again by itself for a toolkit, and hasn't come back yet. */
  restartDue?: boolean;
  /** The flow types a sheet may be (from hello, #9); absent: an older station that doesn't say. */
  flows?: FlowType[];
  /** The station hears the folder the page has open (hello.workspace: the scratchpad's, simplicial#412). */
  workspace?: boolean;
  blocks: BlockDef[];
  /** The catalog's connector classes, for blocks' icon ports (§4). */
  connectors: Connectors;
  objects: ObjectDef[];
  /** The boards a flow can be built for (catalog.targets), from the packages the station's computer has. */
  targets: TargetDef[];
  /** How the board the page watches stands (target.state, after target.watch). */
  target: TargetState | null;
  /** The station's default Board layout (from catalog), if it shipped one. */
  board?: BoardLayout;
  entities: Record<string, Entity>;
  /** What reads the files its meshes are in, for whoever draws the scene; another one for each connection. */
  meshes?: MeshFiles;
  view: View;
  /** Last graph the station asked the UI to load, or the flow file opened. */
  loaded: Graph | null;
  /** The flow file the station was started with (--psf, psf.load), for the page to open on its starter (App's load, #261). */
  served?: { name?: string; psf: StationFlow | StationFlow0 };
  /** Counts the flow files opened (File › Open): the canvas takes an opened file's flow over the user's edits. */
  opened: number;
  /** The Station as it is now: the station's (station.load), then the page's edits (station.set). */
  station: Station | null;
  /** The variables as they are now: the station's defaults (#36, variables.load), then the page's edits. */
  variables: Variables;
  /** What the station started with, before any edit: what New project goes back to. */
  starter: { graph: Graph | null; station: Station | null; variables: Variables };
  /** The same station come back (a restart, #298): what the page keeps over the starter the station sends again. Its
   *  flow (the canvas, with any edit since), and its own Station and variables (a flow file's overrides, an edit),
   *  which it sends back to the station (useEngine). `n` counts the returns. */
  back?: { n: number; graph?: Graph; station?: Station; variables?: Variables };
  /** Live variables from another client (variables.remote: Julix's session); never part of the flow. */
  remoteVariables: Variables;
  /** Who sent them ("julix"). */
  remoteSource: string;
  /** The same as the page's server has them (/__paperboat/variables.remote): Julix's, with no station or before it
   *  hears of one. The page hands them to its station (useEngine). */
  pageVariables: Variables;
  pageSource: string;
  /** What the variables come to (variables.values), and why not when they don't hold. */
  varValues: Record<string, number | boolean | string>;
  varError: { text: string; at?: string } | null;
  run: RunState | null;
  /** Every monitor's plotted history (traces.ts), kept outside React state. */
  traces: TraceStore;
  /** The run's Station changes over time, for replay (#284); kept outside React state too. */
  sceneHistory: ReplayStore;
  /** The playhead through the last run (#284); null: live (or nothing to replay). */
  replay: ReplayState | null;
  /** The replay speed and loop the user picked: they outlast a replay (Esc, a new run). */
  playback: Playback;
  /** Ticks when `traces` changed, at most once per animation frame: what plots re-render on. */
  traceVersion: number;
  /** The latest value each monitor sent: what a Display or Image view shows. */
  latest: Record<string, number | string | number[]>;
  /** What the run says the formulas of the Board's blocks came to (run.started). */
  formulas: Formulas;
  /** Component labels for a vector a monitor shows (a Display's readout, a Graph's legend). */
  vectorComponents: Record<string, VectorComponent[]>;
  /** Blocks whose last `node.state` was running (where a Step flow run is). */
  active: string[];
  /** The last run's sample times (View › Sample times). */
  sampleTimes: SampleTimes;
  /** Blocks the last run named as failing it. */
  failed: string[];
  /** Blocks waiting their turn in the run (node.state queued); none once it has finished. */
  queued: string[];
  /** Blocks the last run reused from an earlier one (node.state cached). */
  cached: string[];
  /** What each To series has kept (series.state): its tile's count and last value. */
  series: Record<string, SeriesState>;
  /** Console lines; `node` is the block (or station object) that wrote it or failed, `flow` the flow it is on. */
  /** `run`: the watched run a line is of, which says all its lines again when it is shown again. */
  logs: { level: string; text: string; node?: string; flow?: string; msg?: string; run?: string }[];
  /** Who this connection is among those who watch runs (hello.person); none on a station without watching. */
  person?: string;
  /** The flow on the canvas, by its key (flowRuns.ts): the run, its samples, values and marks above are that flow's. */
  flow: string;
  /** What each other flow's last run made, by key: theirs until they are on the canvas again. */
  others: Record<string, FlowRun>;
};

/** What a flow's run makes, kept by the ids of its blocks: its samples and values, its marks, the run with its results,
 *  and its replay. */
const RUN_FIELDS = [
  "run",
  "traces",
  "sceneHistory",
  "replay",
  "latest",
  "formulas",
  "vectorComponents",
  "active",
  "sampleTimes",
  "failed",
  "queued",
  "cached",
  "series",
] as const;
export type FlowRun = Pick<EngineState, (typeof RUN_FIELDS)[number]>;
/** A flow's own stores, outside React state (FlowRun). */
export type Stores = Pick<FlowRun, "traces" | "sceneHistory">;

export const initial: EngineState = {
  connection: "connecting",
  engine: "",
  stationView: { view: "scene" },
  runDefaults: {},
  toolkits: [],
  blocks: [],
  connectors: {},
  objects: [],
  targets: [],
  target: null,
  entities: {},
  view: { mode: "3d" },
  loaded: null,
  opened: 0,
  station: null,
  variables: [],
  starter: { graph: null, station: null, variables: [] },
  remoteVariables: [],
  remoteSource: "",
  pageVariables: [],
  pageSource: "",
  varValues: {},
  varError: null,
  run: null,
  traces: new TraceStore(),
  sceneHistory: new ReplayStore(),
  replay: null,
  playback: { speed: 1, loop: false },
  traceVersion: 0,
  latest: {},
  formulas: {},
  vectorComponents: {},
  active: [],
  sampleTimes: {},
  failed: [],
  queued: [],
  cached: [],
  series: {},
  logs: [],
  flow: "",
  others: {},
};

/** A block's value at the replay playhead, else the latest one the run sent. */
export function latestOf(state: Pick<EngineState, "latest" | "traces" | "replay">, name: string): unknown {
  if (!state.replay?.active) return state.latest[name];
  const values = state.traces.valuesAt(name, state.replay.time);
  const list = values ? Object.values(values) : [];
  return list.length ? list[list.length - 1] : state.latest[name];
}

/** What samples say besides their history, which is in `traces` already (useEngine adds each as it arrives): the latest
 *  value of each monitor, its vector's labels, and how far the run is. One new state for them all: a batch holds every
 *  sample of 30 ms, and a copy of the maps for each cost samples × monitors (#187). */
function sampled(s: EngineState, list: SignalMsg[]): EngineState {
  const latest = { ...s.latest };
  let { vectorComponents, run } = s;
  let simTime = run?.simTime ?? 0;
  for (const m of list) {
    latest[m.node] = m.v;
    if (m.components) {
      if (vectorComponents === s.vectorComponents) vectorComponents = { ...vectorComponents };
      vectorComponents[m.node] = m.components;
    }
    simTime = Math.max(simTime, m.t);
  }
  if (run) run = { ...run, simTime };
  return { ...s, run, latest, vectorComponents };
}

const runOf = (s: FlowRun): FlowRun => Object.fromEntries(RUN_FIELDS.map((f) => [f, s[f]])) as FlowRun;
const noRun = ({ traces, sceneHistory }: Stores): FlowRun => ({ ...runOf(initial), traces, sceneHistory });
const eachRun = (others: EngineState["others"], to: (r: FlowRun) => FlowRun): EngineState["others"] =>
  Object.fromEntries(Object.entries(others).map(([flow, r]) => [flow, to(r)]));

/** Every flow's run the page has, the canvas's first. */
export const everyRun = (s: { run: RunState | null; failed: string[]; others?: EngineState["others"] }) => [
  s,
  ...Object.values(s.others ?? {}),
];
/** The run the station has going for this page, whichever flow's it is: the run dock shows it, and Stop stops it. */
export const goingRun = (s: Parameters<typeof everyRun>[0]): RunState | null =>
  everyRun(s).find((r) => r.run?.status === "running")?.run ?? null;
/** The Console's lines with `flow` on the canvas: another flow's line doesn't lead to the block of that name here. */
export const consoleLines = (logs: EngineState["logs"], flow: string): EngineState["logs"] =>
  logs.map((l) => (l.flow === undefined || l.flow === flow ? l : { ...l, node: undefined }));

export type SignalMsg = Extract<ServerMsg, { type: "signal" }>;
export type SeriesState = { name: string; kept: number; t: number; v?: number | null | (number | null)[] };

/** What a replay control asks for (#284): the app's own, not the station's. */
export type ReplayAction =
  | { type: "replay.start" }
  | { type: "replay.exit" }
  | { type: "replay.seek"; t: number }
  | { type: "replay.step"; direction: 1 | -1 }
  | { type: "replay.play"; playing: boolean }
  | { type: "replay.speed"; speed: number }
  | { type: "replay.loop"; loop: boolean }
  | { type: "replay.advance"; dt: number };

/** A flow file opened from File › Open, its overrides applied (project.ts): the page's own, not the station's. `key`:
 *  which flow it is (flowRuns.ts). `named`: what the station knows it by (graph.run's flow_file), "" for one that isn't
 *  saved. */
export type Opened = { flow: Graph; station: Station | null; variables: Variables; key: string; named?: string };
export type OpenAction = { type: "file.open"; opened: Opened; stores: Stores };
type SignalsAction = { type: "signals"; list: SignalMsg[] };

export type Action =
  | ServerMsg
  | ReplayAction
  | OpenAction
  | SignalsAction
  /** A run's message, for the flow that asked for the run (flowRuns.ts). */
  | { type: "flow.message"; flow: string; msg: ServerMsg | SignalsAction }
  | { type: "reset" }
  /** `kept`: a shared hub's station, which holds a run for a person whose connection goes. */
  | { type: "connection"; value: EngineState["connection"]; kept?: boolean }
  /** What a lost connection left running and nothing has said since runs no more. */
  | { type: "run.gone" }
  | { type: "meshes"; meshes: MeshFiles }
  /** The page's own edit of what the station keeps without sending back. */
  | { type: "edit"; station?: Station; variables?: Variables }
  /** Julix's variables as the page's server has them. */
  | { type: "variables.page"; source: string; variables: Variables };

/** Max Console lines kept in memory. */
export const MAX_LOGS = 200;

/** The word for what the last run says of a block, if anything: failed, running, queued, cached (done says nothing). */
export function runWord(
  states: {
    active: ReadonlySet<string>;
    failed: ReadonlySet<string>;
    queued: ReadonlySet<string>;
    cached: ReadonlySet<string>;
  },
  id: string,
): "failed" | "running" | "queued" | "cached" | undefined {
  if (states.failed.has(id)) return "failed";
  if (states.active.has(id)) return "running";
  if (states.queued.has(id)) return "queued";
  if (states.cached.has(id)) return "cached";
  return undefined;
}

function pushLog(logs: EngineState["logs"], entry: EngineState["logs"][number]): EngineState["logs"] {
  return [...logs.slice(-(MAX_LOGS - 1)), entry];
}
/** The Console without the lines of the run `run`. */
const without = (logs: EngineState["logs"], run: string): EngineState["logs"] =>
  logs.some((l) => l.run === run) ? logs.filter((l) => l.run !== run) : logs;

const clampTime = (t: number, from: number, to: number) => Math.min(to, Math.max(from, Number.isFinite(t) ? t : from));

/** The replay the run allows, at `t`: its samples and its Station's moves (#289); null when it has neither. */
function replayAt(s: EngineState, t: number): ReplayState | null {
  const span = runSpan(s.traces, s.sceneHistory);
  if (!span) return null;
  const [from, to] = span;
  return { active: true, playing: false, time: clampTime(t, from, to), from, to };
}
/** The replay going on, else one at the run's end: a scrub, Play or a speed starts one. */
const replayOf = (s: EngineState) => s.replay ?? replayAt(s, runSpan(s.traces, s.sceneHistory)?.[1] ?? 0);

/** `s` with the flow `flow` on the canvas: what the one there had run is kept for it, and `flow`'s comes back (none
 *  yet: nothing, in `stores`). */
function onCanvas(s: EngineState, flow: string, stores: Stores): EngineState {
  if (flow === s.flow) return s;
  const { [flow]: back, ...others } = s.others;
  // another connection's run: the station says no more of it once its flow leaves the canvas, and all of it again when
  // the flow is back
  let left = runOf(s);
  if (s.run?.by && s.run.status === "running") {
    s.traces.clear();
    left = noRun(s);
  }
  return {
    ...s,
    ...(back ?? noRun(stores)),
    flow,
    others: { ...others, [s.flow]: left },
    traceVersion: s.traceVersion + 1,
  };
}

/** What each message and action does to the state: one handler per type, picked by `reduce`. */
const handlers: { [K in Action["type"]]?: (s: EngineState, m: Extract<Action, { type: K }>) => EngineState } = {
  // while another flow is on the canvas, a run's message changes only what is kept for its own: what it says of the
  // station's scene or of the variables is not the canvas's. The Console takes every line.
  "flow.message": (s, m) => {
    const kept = s.others[m.flow];
    if (!kept) return reduce(s, m.msg); // it is on the canvas
    const there = reduce({ ...s, ...kept, flow: m.flow }, m.msg);
    return { ...s, logs: there.logs, others: { ...s.others, [m.flow]: runOf(there) } };
  },
  reset: (s) => {
    // A new URL may be a different station: drop everything the old one sent, keeping Console logs.
    return {
      ...initial,
      logs: s.logs,
      traces: s.traces,
      sceneHistory: s.sceneHistory,
      flow: s.flow, // the canvas is the same flow's
      traceVersion: s.traceVersion + 1,
      pageVariables: s.pageVariables,
      pageSource: s.pageSource,
      playback: s.playback,
    };
  },
  connection: (s, m) => {
    if (m.value !== "closed") return { ...s, connection: m.value };
    if (s.connection === "open") {
      // Lost an open connection: a run in flight won't report back. A shared hub's station holds the run of the flow on
      // the canvas, when others may watch it, and says it again to its person once they are back (SharedRuns, 30 s): the
      // host changing what a guest may do cuts their connections, and the run goes on.
      const lost = (run: RunState | null) => (run?.status === "running" ? { ...run, status: "failed" as const } : run);
      const others = eachRun(s.others, (r) => ({ ...r, run: lost(r.run) }));
      const run = m.kept && s.run?.status === "running" && s.run.outlives ? { ...s.run, cut: true } : lost(s.run);
      const logs = pushLog(s.logs, { level: "warn", text: "connection lost, reconnecting…" });
      return { ...s, connection: "closed", run, others, logs, target: null };
    }
    if (s.connection === "connecting" && s.logs.at(-1)?.text !== "waiting for station, reconnecting…") {
      return {
        ...s,
        connection: "closed",
        logs: pushLog(s.logs, { level: "warn", text: "waiting for station, reconnecting…" }),
      };
    }
    return { ...s, connection: "closed" };
  },
  "run.gone": (s) => {
    const gone = (run: RunState | null) =>
      run?.cut && run.status === "running" ? { ...run, status: "failed" as const } : run;
    const run = gone(s.run);
    const others = eachRun(s.others, (r) => ({ ...r, run: gone(r.run) }));
    return run === s.run && Object.entries(others).every(([flow, r]) => r.run === s.others[flow]!.run)
      ? s
      : { ...s, run, others };
  },
  meshes: (s, m) => ({ ...s, meshes: m.meshes }),
  hello: (s, m) => {
    const text = `connected to ${m.engine}`;
    let logs = s.logs.at(-1)?.text === text ? s.logs : pushLog(s.logs, { level: "info", text });
    // The same station back (#298): it sends its starter again, which would replace the page's flow, Station and
    // variables. Another station on the URL takes its own starter.
    const same = !!s.engine && s.engine === m.engine;
    const graph = same && s.loaded ? s.loaded : undefined;
    const station = same && s.station !== s.starter.station && s.station ? s.station : undefined;
    const variables = same && s.variables !== s.starter.variables ? s.variables : undefined;
    const kept = [station && "Station", variables && "variables"].filter(Boolean).join(" and ");
    if (kept)
      logs = pushLog(logs, { level: "info", text: `kept the page's ${kept} and sent them back to ${m.engine}` });
    return {
      ...s,
      back:
        kept || graph
          ? {
              n: (s.back?.n ?? 0) + 1,
              ...(graph ? { graph } : {}),
              ...(station ? { station } : {}),
              ...(variables ? { variables } : {}),
            }
          : undefined,
      ...(s.engine && !same ? { starter: initial.starter } : {}),
      engine: m.engine,
      person: m.person,
      version: m.version,
      native: m.native,
      stationView: m.station ?? { view: "scene" },
      runDefaults: m.run ?? {},
      toolkits: m.toolkits ?? s.toolkits,
      flows: m.flows,
      workspace: m.workspace,
      restartDue: false,
      logs,
    };
  },
  "toolkits.status": (s, m) => {
    // the releases come when they are asked for (toolkit.versions): a status without them leaves those it knows
    const toolkits = m.toolkits.map((t) => {
      const had = t.versions ? undefined : s.toolkits.find((x) => x.name === t.name);
      return had?.versions ? { ...t, versions: had.versions, default: had.default } : t;
    });
    const due = m.changed?.restart ? { restartDue: true } : {};
    return { ...s, toolkits, ...(m.changed ? { toolkitChange: { ...m.changed } } : {}), ...due };
  },
  catalog: (s, m) => {
    return {
      ...s,
      blocks: m.blocks,
      connectors: m.connectors ?? {},
      objects: m.objects ?? [],
      targets: m.targets ?? [],
      board: m.board,
    };
  },
  scene: (s, m) => {
    const entities = Object.fromEntries(m.entities.map((e) => [e.id, e]));
    // A run's scene comes after its run.started: its replay starts from it, as its patches say only what changed (#126).
    // One that comes once the run has moved is the station showing its flow again (back on the canvas while it runs):
    // the history stays, and the station is where the run has got to.
    if (s.run?.status === "running") {
      if (!s.sceneHistory.moved) s.sceneHistory.reset(entities);
      else
        for (const [id, at] of Object.entries(s.sceneHistory.entitiesAt(Infinity))) if (entities[id]) entities[id] = at;
    }
    return { ...s, entities, view: m.view ?? s.view };
  },
  "graph.load": (s, m) => {
    return { ...s, loaded: s.back?.graph ?? m.graph, starter: { ...s.starter, graph: m.graph } };
  },
  "station.load": (s, m) => {
    return { ...s, station: s.back?.station ?? m.station, starter: { ...s.starter, station: m.station } };
  },
  "variables.load": (s, m) => {
    return { ...s, variables: s.back?.variables ?? m.variables, starter: { ...s.starter, variables: m.variables } };
  },
  edit: (s, m) => {
    return { ...s, ...(m.station ? { station: m.station } : {}), ...(m.variables ? { variables: m.variables } : {}) };
  },
  "variables.remote": (s, m) => {
    // A message without a list (or a malformed one) means none, never `undefined`.
    return {
      ...s,
      remoteVariables: Array.isArray(m.variables) ? m.variables : [],
      remoteSource: typeof m.source === "string" ? m.source : "",
    };
  },
  "variables.page": (s, m) => {
    // asked every second: the same answer changes nothing, so that an idle window draws nothing again
    if (m.source === s.pageSource && JSON.stringify(m.variables) === JSON.stringify(s.pageVariables)) return s;
    return { ...s, pageVariables: m.variables, pageSource: m.source };
  },
  "psf.load": (s, m) => {
    // the flow file the station was started with (--psf): App opens it on the starter, as File › Open does
    return { ...s, served: { ...(m.name ? { name: m.name } : {}), psf: m.psf } };
  },
  "file.open": (s, m) => {
    return {
      ...onCanvas(s, m.opened.key, m.stores),
      loaded: m.opened.flow,
      station: m.opened.station ?? s.station,
      variables: m.opened.variables,
      opened: s.opened + 1,
    };
  },
  "variables.values": (s, m) => {
    return { ...s, varValues: m.values, varError: m.error ? { text: m.error, at: m.at } : null };
  },
  "variables.patch": (s, m) => {
    return { ...s, varValues: { ...s.varValues, ...m.values } };
  },
  "scene.patch": (s, m) => {
    // During a run, keep the patch on the run clock: that is what replay puts back (#284).
    // The run's clock follows it too: a flow with no Scope has no signal to say where the run is (#289).
    const running = s.run?.status === "running" ? s.run : null;
    if (running) s.sceneHistory.add(m.t ?? running.simTime ?? 0, m.entities);
    const entities = { ...s.entities };
    for (const p of m.entities) if (entities[p.id]) entities[p.id] = { ...entities[p.id], ...p };
    const run =
      running && m.t !== undefined && Number.isFinite(m.t)
        ? { ...running, simTime: Math.max(running.simTime ?? 0, m.t) }
        : s.run;
    return { ...s, entities, run };
  },
  // `by` is there when this connection didn't start the run (useEngine). A watched run is said again from its start
  // to a connection that comes to it, and to one that fell behind: its Console lines come again with it.
  "run.queued": (s, m) => ({
    ...s,
    logs: without(s.logs, m.run),
    run: {
      id: m.run,
      progress: 0,
      status: "running",
      waiting: true,
      ...(m.by ? { by: m.by } : {}),
      ...(m.after ? { after: m.after } : {}),
      ...(m.flow === undefined ? {} : { outlives: true }),
    },
  }),
  "run.starter": (s, m) => {
    if (s.run?.id !== m.run) return s;
    const { stopsAt: _was, ...run } = s.run;
    return { ...s, run: m.stops_in === undefined ? run : { ...run, stopsAt: Date.now() + m.stops_in * 1000 } };
  },
  "run.started": (s, m) => {
    s.sceneHistory.reset(s.entities);
    return {
      ...s,
      logs: without(s.logs, m.run),
      sceneHistory: s.sceneHistory,
      replay: null,
      run: {
        id: m.run,
        progress: 0,
        status: "running",
        startedAt: Date.now(),
        simTime: 0,
        duration: m.duration,
        // a board's run starts while its program is on its way there; a computer's never does. An emulated board is
        // there on no port
        ...(s.target && s.target.state !== "ready"
          ? { board: s.target.on, ...(s.target.plugged && !s.target.port ? { emulated: true } : {}) }
          : {}),
        ...(m.by ? { by: m.by } : {}),
        ...(m.flow === undefined ? {} : { outlives: true }),
      },
      traceVersion: s.traceVersion + 1,
      latest: {},
      formulas: m.formulas ?? {},
      vectorComponents: {},
      active: [],
      failed: [],
      queued: [],
      cached: [],
      series: {},
      sampleTimes: {}, // the run's come in run.sample_times; a run with none (a run-once) leaves none
    };
  },
  "run.progress": (s, m) => {
    return s.run?.id === m.run ? { ...s, run: { ...s.run, progress: m.fraction } } : s;
  },
  "run.finished": (s, m) => {
    if (s.run?.id !== m.run) return s;
    const { stopsAt, ...was } = s.run;
    const run: RunState = {
      ...was,
      waiting: undefined,
      finished: true,
      past: m.past,
      status: m.status,
      integrated: m.integrated,
      error: m.error,
      results: m.results,
      ...(stopsAt !== undefined && m.status === "cancelled" && !m.stopped_by ? { abandoned: true } : {}),
      ...(m.stopped_by ? { stoppedBy: m.stopped_by } : {}),
    };
    const text = endSaid(run, s.person, run.error ?? (s.failed.length ? `${s.failed[0]} failed` : run.logged));
    const logs = text ? pushLog(s.logs, { level: "info", text, run: m.run }) : s.logs;
    // What never got its turn (the run failed or was cancelled first) is no longer waiting.
    return { ...s, run, logs, active: [], queued: [] };
  },
  "run.sample_times": (s, m) => {
    return s.run?.id === m.run ? { ...s, sampleTimes: m.nodes } : s;
  },
  "run.speed": (s, m) => {
    // The run took a new speed (#219): from here on it paces at it.
    if (!s.run || s.run.status !== "running" || (m.run !== undefined && m.run !== s.run.id)) return s;
    return {
      ...s,
      run: {
        ...s.run,
        speed: m.speed,
        pacedFrom: { at: Date.now(), simTime: s.run.simTime, progress: s.run.progress },
      },
    };
  },
  "target.state": (s, m) => ({ ...s, target: nextTarget(s.target, m) }),
  "node.state": (s, m) => {
    // A block is in one of active, queued and cached at a time (done: none); failed stays.
    const without = (list: string[]) => list.filter((id) => id !== m.node);
    const add = (list: string[], state: string) => (m.state === state ? [...without(list), m.node] : without(list));
    const failed = m.state === "failed" ? add(s.failed, "failed") : s.failed;
    return {
      ...s,
      active: add(s.active, "running"),
      queued: add(s.queued, "queued"),
      cached: add(s.cached, "cached"),
      failed,
    };
  },
  // the page shows nothing of these two
  metric: (s) => s,
  "monitor.state": (s) => s,
  "series.state": (s, m) => {
    const state: SeriesState = { name: m.name, kept: m.kept, t: m.t, v: m.v };
    return { ...s, series: { ...s.series, [m.node]: state } };
  },
  signal: (s, m) => sampled(s, [m]),
  signals: (s, m) => ({ ...sampled(s, m.list), traceVersion: s.traceVersion + 1 }),
  log: (s, m) => {
    const logs = pushLog(s.logs, {
      level: m.level,
      text: m.text,
      node: m.node,
      ...(m.node ? { flow: s.flow } : {}),
      ...(m.msg ? { msg: m.msg } : {}),
      ...(m.run ? { run: m.run } : {}),
    });
    // an error while a run runs, saying why it fails: one that names no block, or a value that is no finite number
    let run = s.run;
    if (m.level === "error" && run?.status === "running") {
      const msg = m.msg === "simplicial.msg.not-finite" || m.msg === "simplicial.msg.not-a-number" ? m.msg : undefined;
      const t = msg && /stopped at (\S+) s\./.exec(m.text)?.[1];
      if (msg && m.node && t) run = { ...run, unbounded: { msg, block: m.node, t } };
      else if (!m.node) run = { ...run, logged: m.text };
    }
    return { ...s, logs, run };
  },
  "replay.start": (s) => {
    const replay = replayAt(s, runSpan(s.traces, s.sceneHistory)?.[1] ?? 0);
    return replay ? { ...s, replay } : s;
  },
  "replay.exit": (s) => {
    return s.replay ? { ...s, replay: null } : s;
  },
  "replay.seek": (s, m) => {
    const r = replayOf(s);
    return r ? { ...s, replay: { ...r, playing: false, time: clampTime(m.t, r.from, r.to) } } : s;
  },
  "replay.step": (s, m) => {
    const r = replayOf(s);
    if (!r) return s;
    // the samples' spacing, else the Station's frames' (a flow with no Scope), else the station's dt
    const dt = s.traces.step(s.sceneHistory.step() ?? s.runDefaults.dt ?? 0.01);
    return { ...s, replay: { ...r, playing: false, time: clampTime(r.time + m.direction * dt, r.from, r.to) } };
  },
  "replay.play": (s, m) => {
    const r = replayOf(s);
    if (!r) return s;
    return { ...s, replay: { ...r, ...startOrStop(r, r, m.playing) } };
  },
  "replay.speed": (s, m) => {
    const r = replayOf(s);
    return r && Number.isFinite(m.speed) && m.speed > 0
      ? { ...s, replay: r, playback: { ...s.playback, speed: m.speed } }
      : s;
  },
  "replay.loop": (s, m) => {
    const r = replayOf(s);
    return r ? { ...s, replay: r, playback: { ...s.playback, loop: m.loop } } : s;
  },
  "replay.advance": (s, m) => {
    if (!s.replay?.playing) return s;
    const { from, to } = s.replay,
      { speed, loop } = s.playback;
    return { ...s, replay: { ...s.replay, ...playOn(s.replay, { from, to, loop }, Math.max(0, m.dt) * speed) } };
  },
};

/** What a station says that this state keeps nothing of, and the Console says nothing of: the Tune window hears its
 *  answers and the notices `engine.event` as listeners (engineNotices.ts), `file` is taken before it comes here, a run's
 *  seeds and recorded series are its results file's, and the page asks for no analysis. */
const ELSEWHERE: ReadonlySet<string> = new Set([
  "analysis.result",
  "engine.event",
  "file",
  "run.recorded",
  "run.seeds",
  "tune.measured",
  "tune.measuring",
  "tune.result",
]);

export function reduce(s: EngineState, m: Action): EngineState {
  if (ELSEWHERE.has(m.type)) return s;
  // own keys only: a type such as "constructor" is unknown, not Object's
  if (Object.hasOwn(handlers, m.type)) return (handlers[m.type] as (s: EngineState, m: Action) => EngineState)(s, m);
  const type = (m as { type?: unknown }).type;
  return { ...s, logs: pushLog(s.logs, { level: "warn", text: `ignored unknown message type "${String(type)}"` }) };
}

const RETRY_MS = 1000;
/** How long a shared station runs a flow after the person who runs it has gone (SharedRuns' grace). */
const HELD_MS = 30_000;
/** How long a station that is back has to say a run it still holds. */
const SAID_MS = 5_000;

/**
 * One WebSocket to a station that speaks protocol v0. Reconnects when the station
 * goes away; on reconnect the station resends catalog, scene and starter graph. To the same station only: its hello
 * says who it is (`server`, new each start, kept by a restart), and another on the address (another session's
 * scratchpad, another Paperboat home's) is taken no further. The kit's ServerGone says so (#395).
 * `ours`: whether what answers is the station this window started, asked before each try until it said hello once:
 * while a slow one starts, another Simplicial's can take its port (#609). One function for the page's life.
 */
export function useEngine(url: string, ours?: () => Promise<boolean>) {
  // Each flow's run has its own stores; the reducer only carries them along.
  const stores = useRef(new Map<string, Stores>());
  const storesOf = useCallback((flow: string): Stores => {
    let own = stores.current.get(flow);
    if (!own) stores.current.set(flow, (own = { traces: new TraceStore(), sceneHistory: new ReplayStore() }));
    return own;
  }, []);
  const [state, dispatch] = useReducer(reduce, initial, (i) => ({ ...i, ...storesOf("") }));
  // The flow on the canvas, as messages find it (React's state may be a render behind), and whose run each is.
  const shown = useRef("");
  const router = useRef(runRouter());
  const canvas = useRef<Opened | undefined>(undefined); // as `open` last had it
  const named = useRef(""); // what the station knows the canvas's flow by
  const me = useRef<string | undefined>(undefined); // who this connection is to those who watch runs
  const kept = useRef(new Map<string, string>()); // each flow's run as the page shows it, by its results' name
  const socket = useRef<WebSocket | null>(null);
  // The socket whose station said its hello and is the page's own (#395): the page sends on it only, so nothing goes to
  // whoever answers the address before it said who it is.
  const heard = useRef<WebSocket | null>(null);
  // Who else hears every message as it arrives (a web station relays them to its page).
  const listeners = useRef(new Set<(m: ServerMsg) => void>());
  const say = useCallback((m: ClientMsg) => {
    if (heard.current?.readyState === WebSocket.OPEN) heard.current.send(JSON.stringify(m));
  }, []);
  /** A station that lets its connections watch each other's runs is told which flow is shown, before anything about
   *  it. `renamed`: the same flow by another name. */
  const showing = useCallback(
    (renamed?: boolean) => {
      router.current.watch(named.current, shown.current);
      const results = kept.current.get(shown.current);
      if (me.current !== undefined)
        say({
          type: "flow.watch",
          flow: named.current,
          ...(renamed ? { renamed } : {}),
          ...(results ? { results } : {}),
        });
    },
    [say],
  );
  const held = useRef<Variables>([]); // the variables the station has: the page's, until a file replaces them
  /** The station is told a flow's variables, then its objects (the scene is built with the variables). */
  const tell = useCallback(
    (o: Opened) => {
      showing();
      if (o.station) for (const m of withObjects(held.current, o.variables, o.station)) say(m);
      else say({ type: "variables.set", variables: o.variables });
    },
    [say, showing],
  );

  useEffect(() => {
    // Sockets from an earlier URL can still fire events after cleanup; `stopped` mutes them.
    let stopped = false;
    let retry: number | undefined;
    let pending: SignalMsg[] = [];
    let pendingFlow = "";
    let frame: number | undefined;
    const flush = () => {
      if (frame !== undefined) cancelAnimationFrame(frame);
      frame = undefined;
      if (!pending.length) return;
      const list = pending;
      pending = [];
      dispatch({ type: "flow.message", flow: pendingFlow, msg: { type: "signals", list } });
    };
    let greeted = false;
    // A run that a lost connection left going has as long as the station holds it to come back, and, once the station
    // is back, a moment to be said again.
    let away = false; // from the loss to the next hello
    let unsaid: number | undefined;
    const goneAfter = (ms: number) => {
      window.clearTimeout(unsaid);
      unsaid = window.setTimeout(() => dispatch({ type: "run.gone" }), ms);
    };
    const again = () => {
      if (stopped) return;
      dispatch({ type: "connection", value: "closed", kept: GUEST });
      if (!away) goneAfter(HELD_MS);
      away = true;
      retry = window.setTimeout(connect, RETRY_MS);
    };
    // Live variables from Julix come on the WebSocket: the station sends them as a client opens and whenever
    // they change (#175).
    const connect = async () => {
      if (serverReplaced(url) || isOut()) return; // (nor to a hub they are out of)
      if (ours && !greeted && !(await ours())) return again();
      if (stopped) return;
      const ws = new WebSocket(url);
      ws.binaryType = "arraybuffer";
      let files: StationFiles | undefined;
      socket.current = ws;
      heard.current = null;
      me.current = undefined;
      router.current = runRouter(); // another connection: its run ids are not the last one's
      dispatch({ type: "connection", value: "connecting" });
      // open once its station said who it is (its hello comes first), not when the socket opens
      ws.onmessage = (e) => {
        if (stopped) return;
        try {
          const msg: ServerMsg | FilePiece =
            typeof e.data === "string" ? (JSON.parse(e.data) as ServerMsg) : filePiece(e.data as ArrayBuffer);
          if (msg.type === "file") return files?.heard(msg);
          if (serverReplaced(url) || (msg.type === "hello" && msg.server && !heardServer(url, msg.server))) {
            ws.close(); // another station: nothing of it reaches the page, nothing of the page reaches it
            return;
          }
          if (heard.current !== ws) {
            heard.current = ws;
            dispatch({ type: "connection", value: "open" });
          }
          if (msg.type === "hello") {
            greeted = true;
            if (away) goneAfter(SAID_MS);
            away = false;
            me.current = msg.person;
            router.current.hello(msg.person);
            if (named.current || kept.current.has(shown.current)) showing();
            files = stationFiles((m) => ws.send(JSON.stringify(m)), !!msg.files);
            const meshes = stationMeshes(files, (level, text) => !stopped && dispatch({ type: "log", level, text }));
            dispatch({ type: "meshes", meshes });
          }
          const flow = router.current.flowOf(msg, shown.current);
          if (msg.type === "signal" || msg.type === "signals") {
            // Plots read the store; React hears of a frame's samples once (#37). A station sends
            // samples taken faster than every 30 ms as one `signals` batch.
            pendingFlow = flow ?? shown.current;
            for (const one of msg.type === "signals" ? msg.list : [msg]) {
              storesOf(pendingFlow).traces.add(one);
              pending.push(one);
            }
            frame ??= requestAnimationFrame(flush);
          } else {
            flush();
            if (msg.type === "run.started") {
              storesOf(flow ?? shown.current).traces.clear();
              kept.current.delete(flow ?? shown.current);
            }
            if (msg.type === "run.finished" && msg.results) kept.current.set(flow ?? shown.current, msg.results.run);
            // who started a run is only news when this connection didn't
            const told =
              (msg.type === "run.queued" || msg.type === "run.started") && !router.current.theirs(msg.run)
                ? { ...msg, by: undefined }
                : msg;
            dispatch(flow === undefined ? told : { type: "flow.message", flow, msg: told });
            // Another flow's run has ended: the station shows the canvas's flow again, over whatever the run last
            // showed or set (a run-once flow sends its scene again as it ends).
            if (msg.type === "run.finished" && flow !== shown.current && router.current.idle() && canvas.current)
              tell(canvas.current);
          }
          for (const listen of listeners.current) listen(msg);
        } catch (err) {
          dispatch({
            type: "log",
            level: "error",
            text: `bad message from station: ${err instanceof Error ? err.message : String(err)}`,
          });
        }
      };
      ws.onclose = () => {
        if (heard.current === ws) heard.current = null;
        files?.close();
        again();
      };
    };
    dispatch({ type: "reset" });
    if (!url) return; // a flow opened without a station (?nostation): nothing to connect to
    void connect();
    return () => {
      stopped = true;
      if (frame !== undefined) cancelAnimationFrame(frame);
      window.clearTimeout(retry);
      window.clearTimeout(unsaid);
      const ws = socket.current;
      if (ws?.readyState === WebSocket.CONNECTING) {
        // Closing a connecting socket logs a browser warning; close it once it is open.
        ws.addEventListener("open", () => ws.close(), { once: true });
      } else if (ws?.readyState === WebSocket.OPEN) {
        ws.close();
      }
    };
  }, [url, ours, storesOf, tell, showing]);

  // Julix's variables through the page's server, which Julix shares with as with a station: the page has them with no
  // station, and its station gets them as soon as it connects (a station Julix hasn't found yet, or never will).
  useEffect(() => {
    if (GUEST) return;
    let stopped = false;
    const poll = async () => {
      try {
        const response = await serverFetch("/__paperboat/variables.remote", { cache: "no-store" }, PAGE_SERVER);
        if (!response.ok) return;
        const body = (await response.json()) as { source?: string; variables?: Variables };
        if (!stopped && Array.isArray(body.variables))
          dispatch({ type: "variables.page", source: body.source ?? "", variables: body.variables });
      } catch {
        // not served by the engine (a test page), or between restarts: the next tick tries again
      }
    };
    void poll();
    const timer = window.setInterval(() => void poll(), 1000);
    return () => {
      stopped = true;
      window.clearInterval(timer);
    };
  }, []);
  // The same station back (#298): the page's own variables, then its Station (the scene is built with them), as File ›
  // Open tells them; the station handles them after the starter it sends on connect.
  const backN = state.back?.n;
  useEffect(() => {
    const back = state.back;
    const ws = heard.current;
    if (!back || state.connection !== "open" || ws?.readyState !== WebSocket.OPEN) return;
    const messages: ClientMsg[] =
      back.variables && back.station
        ? withObjects(state.starter.variables, back.variables, back.station)
        : [
            ...(back.variables ? [{ type: "variables.set" as const, variables: back.variables }] : []),
            ...(back.station ? [{ type: "station.set" as const, station: back.station }] : []),
          ];
    for (const m of messages) ws.send(JSON.stringify(m));
  }, [backN]); // eslint-disable-line react-hooks/exhaustive-deps -- once per return
  const handed = useRef("[]"); // the list this connection's station last had from the page
  useEffect(() => {
    if (state.connection !== "open") {
      handed.current = "[]";
      return;
    }
    const list = JSON.stringify(state.pageVariables);
    if (list === handed.current) return;
    handed.current = list;
    // as Julix sends them: the station keeps this connection's list apart, and drops it when the page goes
    heard.current?.send(
      JSON.stringify({ type: "variables.set", source: state.pageSource || "julix", variables: state.pageVariables }),
    );
  }, [state.connection, state.pageVariables, state.pageSource]);

  // Playback (#284): while a replay plays, advance its clock once per frame. The reducer stops it
  // at the end; a scrub or a speed change does not restart the loop.
  usePlayClock(!!state.replay?.active && state.replay.playing, (dt) => dispatch({ type: "replay.advance", dt }));

  const run = useRef(state.run);
  run.current = state.run;
  held.current = state.variables;
  const send = useCallback((m: ClientMsg) => {
    if (heard.current?.readyState === WebSocket.OPEN) {
      if (m.type === "graph.run") router.current.ask(shown.current); // the run to come is this flow's
      // a key or a Switch of a run another window started, or this one before a reload: by the run's name
      const by = m.type === "input" && run.current?.status === "running" && run.current.by;
      heard.current.send(JSON.stringify(by ? { ...m, run: run.current!.id } : m));
    }
    // The station keeps the list it is told and doesn't send it back: the page holds it too.
    if (m.type === "variables.set" && !m.source) dispatch({ type: "edit", variables: m.variables });
    if (m.type === "station.set") dispatch({ type: "edit", station: m.station });
  }, []);

  /** Hear every message from the station; returns the unsubscribe. */
  const subscribe = useCallback((listen: (m: ServerMsg) => void) => {
    listeners.current.add(listen);
    return () => void listeners.current.delete(listen);
  }, []);

  /** Append a line to the Console from UI-side actions (even before the first run). */
  const log = useCallback((level: "info" | "warn" | "error", text: string, node?: string) => {
    dispatch({ type: "log", level, text, ...(node ? { node } : {}) });
  }, []);

  /** Open a flow file: the canvas, the station's objects and the variables become the file's; the station is told, the
   *  variables first (the scene is built with them). */
  const open = useCallback(
    (o: Opened) => {
      shown.current = o.key;
      canvas.current = o;
      named.current = o.named ?? "";
      dispatch({ type: "file.open", opened: o, stores: storesOf(o.key) });
      tell(o);
    },
    [storesOf, tell],
  );

  /** The canvas's flow is known to the station by `name` from now on (Save, Save as): its runs go with it. */
  const rename = useCallback(
    (name: string) => {
      if (name === named.current) return;
      named.current = name;
      if (canvas.current) canvas.current = { ...canvas.current, named: name };
      showing(true);
    },
    [showing],
  );

  /** The replay's controls (#284): the app's own, not sent to the station. */
  const replay = {
    start: () => dispatch({ type: "replay.start" }),
    exit: () => dispatch({ type: "replay.exit" }),
    seek: (t: number) => dispatch({ type: "replay.seek", t }),
    step: (direction: 1 | -1) => dispatch({ type: "replay.step", direction }),
    play: (playing: boolean) => dispatch({ type: "replay.play", playing }),
    speed: (speed: number) => dispatch({ type: "replay.speed", speed }),
    loop: (loop: boolean) => dispatch({ type: "replay.loop", loop }),
  };

  return { state, send, subscribe, log, replay, open, rename };
}

/** The Station's scene as the kit's stage draws it: at the replay playhead, else live. The page never asks for binary
 *  frames (no ?binary=1), so a mesh's arrays are plain numbers, as the stage takes them. */
export const sceneOf = (s: EngineState): Record<string, StageEntity> =>
  (s.replay?.active ? s.sceneHistory.entitiesAt(s.replay.time) : s.entities) as Record<string, StageEntity>;
