// Tune: the gains of a PID by how fast and how calm its loop should be (its rules are tune.ts). The station finds the
// plant the PID drives in the flow, or the PID measures it during a run, and answers with new gains and how the loop does
// with them and with the present ones. A floating window (the kit's, as the docs window), not a dialog: the canvas pans,
// zooms and edits under it.
// Nothing changes in the flow until Apply.
import { FloatingWindow, formatNumber, Key, Segmented, Slider, useThemeVersion } from "@paperboatlab/ui";
import { isRef } from "@paperboatlab/ui/canvas";
import { Plot2D, type PlotAxes, type PlotSeries } from "@paperboatlab/ui/plot";
import { useReactFlow } from "@xyflow/react";
import {
  type Dispatch,
  type SetStateAction,
  useEffect,
  useLayoutEffect,
  useMemo,
  useReducer,
  useRef,
  useState,
} from "react";
import { HELP } from "../docs.ts";
import { linkedLock, NO_CONNECTION } from "../locks.ts";
import { say } from "../messages.ts";
import type {
  ClientMsg,
  FlowType,
  Graph,
  Measure,
  ServerMsg,
  Station,
  TunedLoop,
  Variable,
  Variables,
} from "../protocol.ts";
import { toGraph } from "./flowGraph.ts";
import type { FlowNode, Wire } from "./flowModel.ts";
import { levelOf } from "./groups.ts";
import { resolveMasks } from "./pss.ts";
import {
  type Answer,
  asked,
  type Axis,
  axisFor,
  changes,
  keyOf,
  type Kind,
  labelsOf,
  outputsShown,
  padded,
  placeIn,
  plantText,
  rows,
  runKey,
  type Stands,
  START,
  strengthAt,
  swingSpan,
  type Took,
  unseenIn,
  ticksIn,
  tune,
  type TuneState,
  unread,
  valueAt,
  within,
  written,
  writes,
} from "./tune.ts";

type Props = {
  /** The PID's node id. */
  id: string;
  nodes: FlowNode[];
  edges: Wire[];
  flow: FlowType | null | undefined;
  variables: Variables;
  /** Julix's live ones, which a run takes under the flow's. */
  julix: Variables;
  /** What the variables come to (variables.values). */
  values: Readonly<Record<string, unknown>>;
  /** The station's objects. */
  station: Station | null | undefined;
  /** The flow as the station knows it (graph.run's flow_file). */
  file: string;
  connected: boolean;
  send: (m: ClientMsg) => void;
  subscribe: (listen: (m: ServerMsg) => void) => () => void;
  /** This person's run of this flow goes: its PID can swing during it. `at`: its time, `until`: its length, s.
   *  `next`: the length of one started now, 0 without an end. `took`: what the window's last run was given. */
  run: { going: boolean; at?: number; until?: number; next: number; took: { readonly current: Took | undefined } };
  /** Why no run can start; "" when one can. */
  whyNot: string;
  /** Start a run that measures. */
  start: (measure: Measure) => void;
  /** Why the flow can't be edited now; "" while it can. A variable can be all the same: */
  lock: string;
  /** why the Variables card doesn't take a change of this one now, or "". */
  variableLock: (v: Variable) => string;
  /** Why nothing here can ever be written (an example): there is no Apply. */
  readOnly: string;
  setNodes: Dispatch<SetStateAction<FlowNode[]>>;
  onClose: () => void;
};

const SLOW_MS = 6000; // then the window says that there is no answer yet, and waits until there is more to ask
let asks = 0; // ids of requests, one after the other over every window opened

/** Asks the station about the loop, one request at a time: an answer that is late asks again for what is wanted by then,
 *  and one that is slow holds no other request back, for it may never come. */
function useTune(p: Props, graph: Graph) {
  const [state, dispatch] = useReducer(tune, START);
  // a station that comes back may run another build: nothing the window holds is said of it
  const [link, setLink] = useState({ up: p.connected, build: 0 });
  if (link.up !== p.connected) setLink({ up: p.connected, build: link.build + (p.connected ? 1 : 0) });
  const unseen = useMemo(() => unseenIn(p.nodes), [p.nodes]);
  const stands: Stands = useMemo(
    () => ({ graph, variables: p.variables, julix: p.julix, station: p.station, build: link.build, unseen }),
    [graph, p.variables, p.julix, p.station, link.build, unseen],
  );
  // of an answer, and of a measured plant and why there is none
  const [answerKey, plantKey] = useMemo(() => [keyOf(stands), keyOf(stands, p.id)], [stands, p.id]);
  // "old": a station from before 0.16.0, which says that it doesn't know the question
  const [wait, setWait] = useState<"" | "slow" | "old">("");
  type Flight = { id: string; key: string; moved: boolean; measured: boolean; slow?: boolean; timer: number };
  const flight = useRef<Flight | null>(null);
  const measure = useRef(""); // the id of the measuring that goes on
  const late = useRef(false);
  const want = asked(state);
  const now = useRef({ ...p, graph, want, moved: state.moved, answerKey, plantKey });
  now.current = { ...p, graph, want, moved: state.moved, answerKey, plantKey };

  const ask = useRef(() => {
    const at = now.current;
    if (!at.connected) return;
    if (flight.current && !flight.current.slow) return void (late.current = true);
    late.current = false;
    const id = `tune-${++asks}`;
    const timer = window.setTimeout(() => {
      setWait((w) => w || "slow");
      if (flight.current) flight.current.slow = true;
      if (late.current) ask();
    }, SLOW_MS);
    flight.current = { id, key: at.answerKey, moved: at.moved, measured: !!at.want.plant, timer };
    at.send({
      type: "tune.request",
      id,
      pid: at.id,
      graph: at.graph,
      flow_file: at.file,
      variables: at.variables,
      ...at.want,
    });
  }).current;

  const wanted = JSON.stringify([want, answerKey]);
  // biome-ignore lint/correctness/useExhaustiveDependencies: `wanted` is all that the request holds
  useEffect(() => {
    if (!p.connected) {
      window.clearTimeout(flight.current?.timer);
      flight.current = null;
      setWait("");
      if (measure.current) {
        measure.current = "";
        const error = say("simplicial.msg.station-lost", { station: null }).title;
        const lost = { type: "tune.measured" as const, id: "", pid: p.id, error };
        dispatch({ type: "measured", measured: lost, key: now.current.plantKey });
      }
      return;
    }
    ask();
  }, [wanted, p.connected]);

  useEffect(
    () =>
      p.subscribe((m) => {
        if (m.type === "tune.result" && m.id === flight.current?.id) {
          window.clearTimeout(flight.current.timer);
          const { key, moved, measured } = flight.current;
          flight.current = null;
          setWait("");
          dispatch({ type: "answer", answer: m, moved, measured, key });
          if (late.current) ask();
        } else if (m.type === "log" && m.text === "unknown message: tune.request") {
          window.clearTimeout(flight.current?.timer);
          flight.current = null;
          setWait("old");
        } else if (m.type === "tune.measuring" && m.id === measure.current) dispatch({ type: "swing", swing: m });
        else if (m.type === "tune.measured" && m.id === measure.current) {
          measure.current = "";
          dispatch({ type: "measured", measured: m, key: now.current.plantKey });
        }
      }),
    [p.subscribe],
  );
  useEffect(
    () => () => {
      window.clearTimeout(flight.current?.timer);
      if (measure.current) now.current.send({ type: "tune.stop" });
    },
    [],
  );

  // A measured plant is of the flow it was measured in, and of what Apply makes of that one, with its undo: any other
  // change drops it (a variable of Apply's may be used elsewhere too, which the person was told).
  const measuredIn = useRef(new Set<string>());
  useEffect(() => {
    if (!measuredIn.current.has(plantKey)) dispatch({ type: "flow", key: plantKey });
  }, [plantKey, state.plant, state.measuring]);

  return {
    state,
    dispatch,
    silent: wait === "old",
    slow: wait === "slow",
    /** The answer is for the flow as it stands. */
    current: state.answered === answerKey,
    /** Why there is no plant, when that was said of the flow as it stands. */
    why: state.whyFor === plantKey ? state.why : "",
    /** Apply makes these of the flow round the PID. */
    applies: (flows: Pick<Stands, "graph" | "variables">[]) => {
      for (const flow of flows) measuredIn.current.add(keyOf({ ...stands, ...flow }, p.id));
    },
    measure: () => {
      // a run that goes has the flow it took, which another person's edit leaves behind: it would measure that one.
      // A window loaded while the run already went has no record of it, and no Measure to press (NOT_STARTED_HERE).
      const took = p.run.took.current;
      if (p.run.going && !(took && runKey(took, stands, p.id) === plantKey)) {
        const { title, detail } = say("simplicial.msg.tune-run-older", {});
        const stale = { type: "tune.measured" as const, id: "", pid: p.id, error: `${title}. ${detail}` };
        return dispatch({ type: "measured", measured: stale, key: plantKey });
      }
      measuredIn.current = new Set([plantKey]);
      const id = (measure.current = `measure-${++asks}`);
      dispatch({ type: "measure" });
      const m = { id, pid: p.id, strength: strengthAt(state.push) };
      if (p.run.going) p.send({ type: "tune.measure", ...m });
      else p.start(m);
    },
    stop: () => p.send({ type: "tune.stop" }),
  };
}

export function TuneWindow(p: Props) {
  const { id, nodes, edges, variables } = p;
  const graph = useMemo(() => resolveMasks(toGraph(nodes, edges, p.flow)), [nodes, edges, p.flow]);
  const { state: s, dispatch, silent, slow, current, why, applies, measure, stop } = useTune(p, graph);

  const box = useRef<HTMLElement>(null);
  // where it first stands (app.css): nobody sees it
  const room = useRef<HTMLDivElement>(null);
  useKeptFocus(box);
  const measuring = busy(s);
  const swinging = measuring || (!!s.swing?.t.length && !s.plant);
  const cannot = unread(s) && !swinging;
  /** Measure is here: for a plant that can't be read and can be measured, and once it swung. */
  const offered = swinging || (cannot && !!s.answer?.measurable);
  const plots = !cannot && !silent;
  // what it shows has come, so it is as high as it gets; a later change of the flow doesn't move the canvas for this
  const [filled, setFilled] = useState(false);
  if (!filled && (s.answer || silent)) setFilled(true);
  useSeen(id, box, room, filled, plots);

  const params = graph.nodes.find((n) => n.id === id)?.params ?? {};
  const number = (name: string) => {
    const v = params[name];
    return isRef(v) ? Number(p.values["var" in v ? v.var : v.expr.trim()]) : Number(v);
  };
  const [u_min, u_max] = [number("u_min"), number("u_max")];
  const limits = u_min < u_max ? [u_min, u_max] : [];

  // who gives it its gains, when wires do: there is nothing to write then
  const wires = params.external_gains === true ? edges.filter((e) => e.target === id && isGain(e.targetHandle)) : [];
  const givers = [...new Set(wires.map((e) => e.source))].join(", ");
  const list = s.tuned && s.answer && !givers ? writes(nodes, variables, id, s.answer.now?.gains, s.tuned.gains) : [];
  const editsFlow = list.some((w) => w.kept.at !== "variable");
  const held = list.flatMap(({ kept }) =>
    kept.at === "variable" ? variables.filter((v) => v.name === kept.name).map(p.variableLock) : [],
  );
  const none = !!s.answer?.error && !s.answer.new;
  // what isn't answered yet may be another plant's gains
  const out = !p.connected ? NO_CONNECTION : current ? "" : say("simplicial.msg.tune-waiting", {}).title;
  const whyNot = out
    ? out
    : !list.length
      ? none
        ? "No gains were found"
        : "These are the gains it has"
      : (editsFlow &&
          (p.lock ||
            linkedTo(
              nodes,
              list.map(({ kept }) => (kept.at === "mask" ? kept.group : kept.at === "param" ? id : "")),
            ))) ||
        held.find(Boolean) ||
        "";
  const apply = () => {
    const next = written(nodes, variables, id, list);
    const after = next.nodes === nodes ? graph : resolveMasks(toGraph(next.nodes, edges, p.flow));
    // one of the two can be there without the other for a moment, or after an undo
    applies([graph, after].flatMap((g) => [variables, next.variables].map((v) => ({ graph: g, variables: v }))));
    if (next.nodes !== nodes) p.setNodes((ns) => written(ns, variables, id, list).nodes);
    if (next.variables !== variables) p.send({ type: "variables.set", variables: next.variables });
  };

  const { ends } = s;
  const keys = measuring ? (
    <>
      <span className="tune-gains">{periodText(s, p.run)}</span>
      <Key onClick={stop}>Stop</Key>
    </>
  ) : swinging || cannot || silent ? (
    <>
      <span className="tune-gains">{!silent && offered && !p.run.going && !p.whyNot && startText(p.run)}</span>
      <Key onClick={p.onClose}>Close</Key>
      {!silent && offered && (
        <Key
          kind="primary"
          disabled={!p.run.going && !!p.whyNot}
          title={(!p.run.going && p.whyNot) || undefined}
          onClick={measure}
        >
          {swinging ? "Measure again" : "Measure"}
        </Key>
      )}
    </>
  ) : (
    <>
      <span className="tune-gains">
        {changes(s.answer?.now?.gains, s.tuned?.gains).map(({ gain, from, to }) => (
          <span key={gain}>
            {gain} {from}
            {from !== undefined && to !== undefined && " → "}
            {to !== undefined && <b>{formatNumber(to, 3)}</b>}
          </span>
        ))}
      </span>
      <Key onClick={p.onClose}>Close</Key>
      {!p.readOnly && !givers && (
        <Key kind="primary" disabled={!!whyNot} title={whyNot || undefined} onClick={apply}>
          Apply
        </Key>
      )}
    </>
  );
  const view = (
    <FloatingWindow
      name="simplicial.tune"
      width={720}
      min={{ w: 360, h: 280 }}
      opensIn={() => room.current}
      title="Tune"
      tags={[id]}
      label={`Tune ${id}`}
      help={HELP.tune}
      className={`tune${plots ? "" : " low"}`}
      windowRef={box}
      onClose={p.onClose}
      actions={keys}
    >
      <Plant
        s={s}
        silent={silent}
        why={offered ? why : ""}
        again={p.whyNot && !p.run.going ? p.whyNot : ""}
        measure={measure}
      />
      {!silent && (plots || offered) && (
        <div className="tune-body">
          {plots && (swinging ? <Swing s={s} id={id} /> : <Loops s={s} id={id} limits={limits} />)}
          <div className="tune-side">
            {offered ? (
              <>
                <Slider
                  label="Push"
                  ends={["gentle", "hard"]}
                  value={s.push}
                  says={`${formatNumber(strengthAt(s.push), 2)} times the usual push`}
                  disabled={measuring}
                  onChange={(value) => dispatch({ type: "push", value })}
                />
                {swinging && <Facts s={s} />}
                {measuring && <p>{say("simplicial.msg.tune-measuring", {}).detail}</p>}
              </>
            ) : (
              ends && (
                <>
                  <Segmented<Kind>
                    label="Its terms"
                    options={KINDS.filter((k) => k.value !== "PD" || s.kind === "PD" || s.pd)}
                    value={s.kind}
                    onChange={(kind) => dispatch({ type: "kind", kind })}
                  />
                  <Slider
                    label="Speed"
                    ends={["slower", "faster"]}
                    value={placeIn(s.speed, ends.speed, true)}
                    says={`crosses 1 at ${formatNumber(s.speed, 3)} rad/s`}
                    onChange={(v) => dispatch({ type: "speed", value: valueAt(v, ends.speed, true) })}
                  />
                  <Slider
                    label="Damping"
                    ends={["less", "more"]}
                    value={placeIn(s.damping, ends.damping, false)}
                    says={`${Math.round(s.damping)}° of phase margin`}
                    onChange={(v) => dispatch({ type: "damping", value: valueAt(v, ends.damping, false) })}
                  />
                  <Table now={s.answer?.now} tuned={s.tuned} />
                </>
              )
            )}
          </div>
        </div>
      )}
      <Notes s={s} slow={slow} givers={givers} list={swinging || cannot ? [] : list} readOnly={p.readOnly} />
    </FloatingWindow>
  );
  return (
    <>
      <div ref={room} className="tune-room" />
      {view}
    </>
  );
}

const KINDS: { value: Kind; label: string; hint: string }[] = [
  { value: "PI", label: "PI", hint: "Proportional and integral" },
  { value: "PD", label: "PD", hint: "Proportional and derivative" },
  { value: "PID", label: "PID", hint: "With the derivative: faster, and noise reaches its output more" },
];
/** It measures, or the answer for the plant it has just found isn't there yet: the swing stays until then. */
const busy = (s: TuneState) => s.measuring || (!!s.plant && !s.answer);
const isGain = (port: string | null | undefined) => port === "kp" || port === "ki" || port === "kd";

/** Why one of these blocks and groups can't change here: it is inside a linked subsystem, and its file has it. */
function linkedTo(nodes: FlowNode[], ids: string[]): string {
  return ids.map((id) => linkedLock(levelOf(id, nodes), nodes)).find(Boolean) ?? "";
}

/** The window has the keys as it opens, and keeps them when the key that was pressed goes or greys (Measure, Apply):
 *  Escape still closes it. Once the person is on the canvas, they are the canvas's. */
function useKeptFocus(box: { current: HTMLElement | null }) {
  const inside = useRef(true);
  useEffect(() => {
    const el = box.current;
    if (!el) return;
    el.focus({ preventScroll: true });
    const came = () => void (inside.current = true);
    const left = (e: globalThis.FocusEvent) => {
      const key = e.target as HTMLElement;
      if (key instanceof HTMLButtonElement && key.disabled) return;
      if (e.relatedTarget) return void (inside.current = el.contains(e.relatedTarget as Node));
      // to nothing: a person pressed beside it, unless the key itself went (a moment later it is out of the page)
      queueMicrotask(() => {
        if (key.isConnected) inside.current = false;
      });
    };
    el.addEventListener("focusin", came);
    el.addEventListener("focusout", left);
    return () => {
      el.removeEventListener("focusin", came);
      el.removeEventListener("focusout", left);
    };
  }, [box]);
  useLayoutEffect(() => {
    const at = document.activeElement;
    if (inside.current && (at === document.body || (at instanceof HTMLButtonElement && at.disabled)))
      box.current?.focus({ preventScroll: true });
  });
}

/** The canvas moves when the window would cover its PID, so that the block and the bar under it stay in sight: up, over
 *  the window, as it first stands; for a window a person put elsewhere, beside it or under it. */
function useSeen(
  id: string,
  box: { current: HTMLElement | null },
  room: { current: HTMLElement | null },
  filled: boolean,
  plots: boolean,
) {
  const { getViewport, setViewport } = useReactFlow();
  // biome-ignore lint/correctness/useExhaustiveDependencies: as the window fills and grows, not as the canvas moves
  useEffect(() => {
    if (!filled) return;
    const see = () => {
      const at = document
        .querySelector(`.pg-flow .react-flow__node[data-id="${CSS.escape(id)}"]`)
        ?.getBoundingClientRect();
      const own = box.current?.getBoundingClientRect(),
        // the Flow, or in Commander the Flow and the Board under it
        flow = room.current?.offsetParent?.getBoundingClientRect();
      if (!at || !own || !flow) return;
      const BAR = 64; // the selection's bar under the block
      const GAP = 16;
      if (at.right < own.left || at.left > own.right || at.bottom + BAR <= own.top || at.top >= own.bottom) return;
      const above = own.top - BAR - at.height,
        beside = own.left - GAP - at.width,
        under = own.bottom + GAP;
      const by =
        above >= flow.top + GAP
          ? { x: 0, y: above - at.top }
          : beside >= flow.left + GAP
            ? { x: beside - at.left, y: 0 }
            : under + at.height + BAR <= flow.bottom
              ? { x: 0, y: under - at.top }
              : { x: 0, y: flow.top + GAP - at.top };
      const v = getViewport();
      void setViewport({ ...v, x: v.x + by.x, y: v.y + by.y }, { duration: 200 });
    };
    // the kit puts the window in its place only after it is first drawn: read it two frames on
    let frame = requestAnimationFrame(() => (frame = requestAnimationFrame(see)));
    return () => cancelAnimationFrame(frame);
  }, [id, filled, plots]);
}

/** What the PID drives, and how it is known; else why it isn't, and what can be done. */
function Plant({
  s,
  silent,
  why,
  again,
  measure,
}: {
  s: TuneState;
  silent: boolean;
  why: string;
  again: string;
  measure: () => void;
}) {
  if (silent) {
    const m = say("simplicial.msg.tune-silent", {});
    return (
      <p>
        {m.title}. {m.detail}.
      </p>
    );
  }
  if (busy(s)) return <p>{say("simplicial.msg.tune-measuring", {}).title}.</p>;
  if (why) return <p>{say("simplicial.msg.tune-not-measured", { why }).detail}</p>;
  if (unread(s)) {
    if (!s.answer?.measurable) return <p>{s.answer?.error}.</p>;
    const m = say("simplicial.msg.tune-unread", { why: s.answer?.error ?? "" });
    return <p>{m.detail}.</p>;
  }
  const plant = s.answer?.plant;
  if (!plant) return <p>Looking at what it drives…</p>;
  const text = plantText(plant);
  return (
    <p className="tune-plant">
      <span>
        {/* a long one goes on in the next line, at one of its signs */}
        Plant <b>{text.replace(/([+−/]|after) /g, "$1\u00a0")}</b>
        {s.plant
          ? `, measured${s.plant.fit ? `: it explains ${formatNumber(s.plant.fit, 3)} % of the swing` : ""}`
          : ", read from the flow"}
      </span>
      {s.plant && (
        <Key size="sm" kind="quiet" disabled={!!again} title={again || undefined} onClick={measure}>
          Measure again
        </Key>
      )}
    </p>
  );
}

/** What Apply will do beyond writing three numbers into the PID, and why there is none. */
function Notes({
  s,
  slow,
  givers,
  list,
  readOnly,
}: {
  s: TuneState;
  slow: boolean;
  givers: string;
  list: ReturnType<typeof writes>;
  readOnly: string;
}) {
  const out: string[] = [];
  const add = (m: { title: string; detail?: string }) => out.push(`${m.title}${m.detail ? `: ${m.detail}` : ""}`);
  if (slow) add(say("simplicial.msg.tune-waiting", {}));
  if (s.answer?.plant && s.answer.error) out.push(s.answer.error);
  if (givers) add(say("simplicial.msg.tune-gains-wired", { where: givers }));
  else if (readOnly && s.answer?.plant) out.push(readOnly);
  else
    for (const { gain, kept } of list) {
      const what =
        kept.at === "variable"
          ? `the variable ${kept.name}`
          : kept.at === "mask"
            ? `${kept.name} of ${kept.label}`
            : "";
      // what others use changes with it; a formula of theirs becomes a number
      if (what && kept.formula !== undefined) add(say("simplicial.msg.tune-variable-formula", { what }));
      else if (what) add(say("simplicial.msg.tune-variable", { what }));
      else if (kept.formula) add(say("simplicial.msg.tune-formula", { gain, formula: kept.formula }));
    }
  if (!out.length) return null;
  return (
    <div className="tune-notes" role="status">
      {out.map((t) => (
        <p key={t}>{t}</p>
      ))}
    </div>
  );
}

function Table({ now, tuned }: { now: TunedLoop | undefined; tuned: TunedLoop | null }) {
  return (
    <table className="tune-facts">
      <thead>
        <tr>
          <td />
          <th scope="col">now</th>
          <th scope="col">tuned</th>
        </tr>
      </thead>
      <tbody>
        {rows(now, tuned).map((r) => (
          <tr key={r.label}>
            <th scope="row">{r.label}</th>
            <td>{r.now}</td>
            <td>{r.tuned}</td>
          </tr>
        ))}
      </tbody>
    </table>
  );
}

/** A swing in numbers, as they become known. */
function Facts({ s }: { s: TuneState }) {
  const m = s.swing?.last;
  const text = (v: number | undefined, before = "", after = "") =>
    v === undefined ? "–" : `${before}${formatNumber(v, 3)}${after}`;
  return (
    <table className="tune-facts">
      <tbody>
        <tr>
          <th scope="row">Around</th>
          <td>{text(m?.around)}</td>
        </tr>
        <tr>
          <th scope="row">Swing</th>
          <td>{text(m?.swing, "± ")}</td>
        </tr>
        <tr>
          <th scope="row">Period</th>
          <td>{text(m?.period, "", " s")}</td>
        </tr>
      </tbody>
    </table>
  );
}

/** What Measure starts when nothing runs: the flow goes its own length first, so that the loop stands still by then. */
const startText = (run: Props["run"]) =>
  run.next > 0 ? `runs ${formatNumber(run.next, 3)} s, then measures, then stops` : "runs, measures, then stops";

function periodText(s: TuneState, run: Props["run"]) {
  const m = s.swing?.last;
  if (s.plant) return "";
  if (m && "of" in m) return `period ${Math.min(m.done + 1, m.of)} of ${m.of}`;
  return run.until && run.at !== undefined
    ? `at ${formatNumber(run.at, 3)} of ${formatNumber(run.until, 3)} s, then it swings`
    : "waiting for the run";
}

// ── the plots ──

/** The colours a canvas needs as values, read again when the theme changes (the plots draw on it themselves). */
function useInks() {
  useThemeVersion();
  const read = getComputedStyle(document.documentElement);
  const token = (name: string) => read.getPropertyValue(name).trim();
  return {
    now: `color-mix(in srgb, ${token("--text-muted")} 65%, ${token("--surface-raised")})`, // the one to compare with
    tuned: token("--accent"),
    dash: token("--text-muted"),
    word: token("--text-muted"),
  };
}

type Curve = Pick<PlotSeries, "x" | "y" | "color" | "lineWidth" | "lineStyle">;
/** One plot under its name: its curves over the same seconds as the one under it, `width` characters of labels beside it. */
function Face({
  name,
  legend,
  y,
  x,
  width,
  times,
  curves,
  words = [],
  high,
}: {
  name: string;
  legend?: boolean;
  y: Axis;
  /** Seconds, from 0. */
  x: number;
  width: number;
  times?: boolean;
  curves: Curve[];
  words?: { x: number; text: string }[];
  /** The plot's height, px. */
  high: number;
}) {
  const inks = useInks();
  const xticks = ticksIn(0, x, 6);
  const labels = labelsOf(xticks);
  const axes: PlotAxes = {
    xlim: [0, x],
    ylim: y.lim,
    yticks: y.ticks,
    yticklabels: padded(labelsOf(y.ticks), width),
    xticks,
    // the upper one has them blank: the labels' room is the same, so the two end at one edge
    xticklabels: labels
      .map((l, i) => (i === labels.length - 1 ? `${l} s` : l))
      .map((l) => (times ? l : l.replace(/./g, " "))),
    xticksvisible: false,
    yticksvisible: false,
    grid: true,
    box: false,
    legend: { show: false },
  };
  const layers = words.length
    ? [
        {
          kind: "text" as const,
          items: words.map((w) => ({
            x: w.x,
            y: y.lim[1],
            text: w.text,
            color: inks.word,
            offset: [6, -3] as const,
            valign: "top",
          })),
        },
      ]
    : [];
  return (
    <figure className="tune-plot">
      <figcaption>
        <b>{name}</b>
        {legend && (
          <span className="tune-legend">
            <i /> now <i className="tuned" /> tuned
          </span>
        )}
      </figcaption>
      <div style={{ height: high }}>
        <Plot2D series={curves as PlotSeries[]} layers={layers} axes={axes} interactive={false} />
      </div>
    </figure>
  );
}
const flat = (at: number, x: number, color: string): Curve => ({
  x: [0, x],
  y: [at, at],
  color,
  lineStyle: "dashed",
  lineWidth: 0.75,
});
const NOW = 1.35,
  TUNED = 1.65; // points

/** How the loop answers a jump of its set point and then a load, with the gains it has and with the new ones. */
function Loops({ s, id, limits }: { s: TuneState; id: string; limits: number[] }) {
  const inks = useInks();
  const kept = useRef<{ y: Axis | null; u: Axis | null }>({ y: null, u: null });
  const a = s.answer as Answer | null;
  if (!a?.t?.length) return <div className="tune-plots" />;
  const t = a.t,
    until = t[t.length - 1],
    around = s.plant?.around ?? 0,
    held = s.plant?.held ?? 0,
    step = a.step ?? 0,
    target = around + step;
  const loops = [a.now, s.tuned].filter((l) => !!l);
  // one that runs away would leave the others flat
  const near = (list: number[], lo: number, hi: number) => list.map((v) => Math.min(hi, Math.max(lo, v)));
  const least = Math.min(around, target) - Math.abs(step),
    most = Math.max(around, target) + 1.5 * Math.abs(step);
  const y = axisFor([around, target, ...loops.flatMap((l) => near(l.y, least, most))], 4, kept.current.y, 0.2);
  // a limit shows once the PID gives more than half of the way to it
  const us = outputsShown(loops, held);
  const reached = limits.filter((l) => us.some((u) => (u - held) / (l - held) > 0.5));
  const own = axisFor([held, ...us, ...reached], 2, kept.current.u);
  kept.current = { y, u: own };
  const u = reached.length
    ? { ...own, ticks: [...reached, ...(within(0, own.lim) ? [0] : [])].sort((a, b) => a - b) }
    : own;
  const width = Math.max(...[...labelsOf(y.ticks), ...labelsOf(u.ticks)].map((l) => l.length));
  const curves = (of: (l: TunedLoop) => number[]): Curve[] => [
    ...(a.now ? [{ x: t.slice(0, of(a.now).length), y: of(a.now), color: inks.now, lineWidth: NOW }] : []),
    ...(s.tuned ? [{ x: t.slice(0, of(s.tuned).length), y: of(s.tuned), color: inks.tuned, lineWidth: TUNED }] : []),
  ];
  return (
    <div className="tune-plots">
      <Face
        name={a.measured?.[0] ?? ""}
        legend
        y={y}
        x={until}
        width={width}
        high={204}
        curves={[flat(target, until, inks.dash), ...curves((l) => l.y)]}
        words={[
          { x: 0, text: "the target jumps" },
          ...(a.load_at && a.load ? [{ x: a.load_at, text: "a load comes" }] : []),
        ]}
      />
      <Face
        name={id}
        y={u}
        x={until}
        width={width}
        times
        high={106}
        curves={[...reached.map((l) => flat(l, until, inks.dash)), ...curves((l) => l.u)]}
      />
    </div>
  );
}

/** What is measured and what the PID gives, while the PID swings it. */
function Swing({ s, id }: { s: TuneState; id: string }) {
  const inks = useInks();
  const kept = useRef<{ y: Axis | null; u: Axis | null; x: number }>({ y: null, u: null, x: 0 });
  const m = s.swing?.last;
  if (!s.swing?.t.length || m?.around === undefined || m.held === undefined) return <div className="tune-plots" />;
  const from = s.swing.t[0],
    t = s.swing.t.map((v) => v - from);
  const push = m.push ?? 0;
  const y = axisFor([m.around, ...s.swing.y], 4, kept.current.y);
  const u = axisFor([m.held - 1.2 * push, m.held + 1.2 * push, ...s.swing.u], 3, kept.current.u);
  const x = swingSpan(t[t.length - 1], kept.current.x);
  kept.current = { y, u, x };
  const width = Math.max(...[...labelsOf(y.ticks), ...labelsOf(u.ticks)].map((l) => l.length));
  const curve = (list: number[]): Curve => ({ x: t, y: list, color: inks.tuned, lineWidth: TUNED });
  return (
    <div className="tune-plots">
      <Face
        name={m.measured?.[0] ?? ""}
        y={y}
        x={x}
        width={width}
        high={204}
        curves={[flat(m.around, x, inks.dash), curve(s.swing.y)]}
      />
      <Face name={id} y={u} x={x} width={width} times high={106} curves={[curve(s.swing.u)]} />
    </div>
  );
}
