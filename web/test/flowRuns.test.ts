// What a run makes belongs to the flow that ran (flowRuns.ts, engine.ts): two flows may name their blocks alike, and
// neither shows the other's samples, values, marks or results. web/e2e/flowRuns.test.ts drives the same in the page.
import assert from "node:assert/strict";
import { test } from "node:test";
import { consoleLines, goingRun, initial, reduce, type Action, type EngineState, type Stores } from "../src/engine.ts";
import { flowKeys, runRouter } from "../src/flowRuns.ts";
import { news } from "../src/news.ts";
import type { ServerMsg } from "../src/protocol.ts";
import { ReplayStore } from "../src/replay.ts";
import { TraceStore } from "../src/traces.ts";

const stores = (): Stores => ({ traces: new TraceStore(), sceneHistory: new ReplayStore() });
const play = (s: EngineState, ...actions: Action[]) => actions.reduce(reduce, s);
const start = (): EngineState => ({ ...initial, ...stores() });
const opened = (key: string): Action => ({
  type: "file.open",
  opened: { key, flow: { nodes: [], edges: [] }, station: null, variables: [] },
  stores: stores(),
});
const of = (flow: string, msg: ServerMsg): Action => ({ type: "flow.message", flow, msg });
const recordOf = (s: EngineState, flow: string) => (flow === s.flow ? s : s.others[flow]);
/** A sample as useEngine takes it: into its flow's store, then to the reducer. */
const sample = (s: EngineState, flow: string, node: string, t: number, v: number): EngineState => {
  recordOf(s, flow).traces.add({ node, t, v });
  return reduce(s, of(flow, { type: "signals", list: [{ type: "signal", node, t, v }] } as unknown as ServerMsg));
};
const values = (s: EngineState, node: string) => s.traces.channels(node).flatMap((c) => [...c.buf.values]);
const box = (x: number) => ({ id: "box", type: "box", position: [x, 0, 0] }) as never;

test("two flows with a block of the same name: each one's run stays its own, and the first shows its again", () => {
  let s = play(start(), opened("swing"), of("swing", { type: "run.started", run: "r1" }));
  s = sample(s, "swing", "scope", 0.5, 2);
  s = play(
    s,
    of("swing", { type: "node.state", node: "lamp", state: "failed" }),
    of("swing", { type: "run.finished", run: "r1", status: "done", results: { spool: "s1" } as never }),
  );

  s = reduce(s, opened("balance"));
  assert.deepEqual(values(s, "scope"), []);
  assert.deepEqual(s.latest, {});
  assert.deepEqual(s.failed, []);
  assert.equal(s.run, null); // nothing to scrub or save here

  s = play(s, of("balance", { type: "run.started", run: "r2" }));
  s = sample(s, "balance", "scope", 0.5, -1);
  s = reduce(s, of("balance", { type: "run.finished", run: "r2", status: "done" }));
  assert.deepEqual(values(s, "scope"), [-1]);

  s = reduce(s, opened("swing"));
  assert.deepEqual(values(s, "scope"), [2]);
  assert.equal(s.latest.scope, 2);
  assert.deepEqual(s.failed, ["lamp"]);
  assert.equal(s.run?.id, "r1");
  assert.equal(s.run?.results?.spool, "s1");
});

test("a run goes on while another flow is on the canvas: it fills its own flow's run, and the canvas is left alone", () => {
  let s = play(start(), opened("swing"), of("swing", { type: "run.started", run: "r1" }));
  s = play(s, of("swing", { type: "scene", entities: [box(0)] } as never));
  s = sample(s, "swing", "scope", 0.5, 1);
  s = play(s, opened("balance"), { type: "scene", entities: [box(7)] } as never); // the station shows the canvas's flow
  assert.equal(goingRun(s)?.id, "r1");

  s = sample(s, "swing", "scope", 1, 2);
  s = play(
    s,
    of("swing", { type: "scene.patch", t: 1, entities: [{ id: "box", position: [3, 0, 0] }] } as never),
    of("swing", { type: "variables.patch", values: { gain: 9 } } as never),
    of("swing", { type: "node.state", node: "scope", state: "running" }),
    of("swing", { type: "run.progress", run: "r1", fraction: 0.4 }),
  );
  assert.equal(s.run, null);
  assert.deepEqual(values(s, "scope"), []);
  assert.deepEqual(s.active, []);
  assert.deepEqual(s.entities.box, box(7));
  assert.deepEqual(s.varValues, {});
  assert.equal(goingRun(s)?.progress, 0.4);

  // back on it while it runs: what it has made so far, and the station shown again keeps where it has got to
  s = play(s, opened("swing"), { type: "scene", entities: [box(0)] } as never);
  assert.deepEqual(values(s, "scope"), [1, 2]);
  assert.deepEqual(s.active, ["scope"]);
  assert.deepEqual((s.entities.box as unknown as { position: number[] }).position, [3, 0, 0]);
  assert.equal(s.sceneHistory.frames.length, 1);

  s = play(s, opened("balance"), of("swing", { type: "run.finished", run: "r1", status: "done" }));
  assert.equal(goingRun(s), null);
  assert.equal(reduce(s, opened("swing")).run?.status, "done");
});

test("a flow opened twice is one flow; one renamed while open (Save as) takes its run along", () => {
  const keys = flowKeys();
  const swing = { hub: "h1", path: "Swing up.psf" };
  const key = keys.opened(swing);
  assert.equal(keys.opened({ ...swing }), key);
  assert.notEqual(keys.opened({ folder: "/x", path: "Swing up.psf" }), key); // another place's file of that name
  assert.notEqual(keys.opened(null), keys.opened(null)); // New flow, then New flow

  let s = play(start(), opened(key), of(key, { type: "run.started", run: "r1" }));
  s = sample(s, key, "scope", 0.5, 2);
  s = reduce(s, opened(keys.opened(swing))); // opened again while on the canvas
  assert.deepEqual(values(s, "scope"), [2]);

  const renamed = { hub: "h1", path: "Swing up 2.psf" };
  keys.saved(key, renamed);
  assert.deepEqual(values(s, "scope"), [2]); // the canvas is the same flow still
  s = play(s, opened(keys.opened(null)), opened(keys.opened(renamed)));
  assert.deepEqual(values(s, "scope"), [2]);
  assert.notEqual(keys.opened(swing), key); // the old file, left on disk, has its own
});

test("a run's messages go to the flow that asked for it, the station's own to the flow on the canvas", () => {
  const router = runRouter();
  const at = (m: object, shown = "balance") => router.flowOf(m as ServerMsg, shown);
  assert.equal(at({ type: "scene" }), undefined);
  router.ask("swing");
  assert.equal(at({ type: "run.queued", run: "r1" }), "swing");
  assert.equal(at({ type: "run.started", run: "r1" }), "swing");
  assert.equal(router.idle(), false);
  assert.equal(at({ type: "signals", list: [] }), "swing");
  assert.equal(at({ type: "scene" }), "swing"); // the run's
  assert.equal(at({ type: "scene" }), undefined); // the station showing another flow
  assert.equal(at({ type: "log" }), "swing");
  for (const type of ["hello", "catalog", "variables.values", "station.load"]) assert.equal(at({ type }), undefined);

  // a second run is asked while the first goes: the first's end is still its own
  router.ask("balance");
  assert.equal(at({ type: "run.finished", run: "r1", status: "cancelled" }), "swing");
  assert.equal(router.idle(), true);
  assert.equal(at({ type: "log" }), undefined); // no run goes: the station's line
  assert.equal(at({ type: "run.started", run: "r2" }, "swing"), "balance");
  assert.equal(at({ type: "node.state" }, "swing"), "balance");
  assert.equal(at({ type: "series.state" }, "swing"), "balance"); // a To series' count is its run's
});

test("a lost connection fails the run going on another flow too", () => {
  let s = play(start(), opened("swing"), of("swing", { type: "run.started", run: "r1" }), opened("balance"));
  s = play(s, { type: "connection", value: "open" }, { type: "connection", value: "closed" });
  assert.equal(goingRun(s), null);
  assert.equal(reduce(s, opened("swing")).run?.status, "failed");
});

test("a run that fails while another flow is open is still said", () => {
  let s = play(start(), { type: "connection", value: "open" }, opened("swing"));
  s = play(s, of("swing", { type: "run.started", run: "r1" }), opened("balance"));
  const failed = play(
    s,
    of("swing", { type: "node.state", node: "pid", state: "failed" }),
    of("swing", { type: "run.finished", run: "r1", status: "failed" }),
  );
  const [n] = news(s, failed);
  assert.equal(n.about, "run");
  assert.match(n.detail!, /^pid failed/);
  assert.deepEqual(news(s, reduce(s, opened("swing"))), []); // switching flows is no news
});

test("a Console line leads to a block only on its own flow", () => {
  let s = play(start(), opened("swing"), of("swing", { type: "run.started", run: "r1" }), opened("balance"));
  s = reduce(s, of("swing", { type: "log", level: "error", node: "scope", text: "scope failed" }));
  assert.equal(consoleLines(s.logs, s.flow).at(-1)!.node, undefined);
  assert.equal(consoleLines(s.logs, "swing").at(-1)!.node, "scope");
});

const ada = { person: "p1", name: "Ada", color: 2 };
const bo = { person: "p2", name: "Bo", color: 3 };
const started = (run: string, by = ada, flow = "hub/swing.psf") =>
  ({ type: "run.started", run, by, flow }) as unknown as ServerMsg;

test("a watched run of another's goes to the flow it names, and what comes without a run does not follow it", () => {
  const router = runRouter();
  router.hello(bo.person);
  router.watch("hub/swing.psf", "swing");
  assert.equal(router.flowOf(started("r1"), "swing"), "swing");
  assert.equal(router.theirs("r1"), true);
  const at = (m: object) => router.flowOf(m as ServerMsg, "balance");
  assert.equal(at({ type: "run.progress", run: "r1", fraction: 0.5 }), "swing");
  assert.equal(at({ type: "scene", run: "r1", entities: [] }), "swing");
  assert.equal(at({ type: "signals", run: "r1", list: [] }), "swing");
  // the station's own: the canvas's
  assert.equal(at({ type: "scene", entities: [] }), undefined);
  assert.equal(at({ type: "log", level: "info", text: "x" }), undefined);
  assert.equal(router.idle(), true); // nothing of this connection's goes
});

test("a run is this connection's when it asked for one of that flow; another window's is not", () => {
  const router = runRouter();
  router.hello(ada.person);
  router.watch("hub/swing.psf", "swing");
  router.ask("swing");
  router.flowOf(started("r1"), "swing");
  assert.equal(router.theirs("r1"), false);
  router.flowOf({ type: "run.finished", run: "r1", status: "done" } as ServerMsg, "swing");
  router.flowOf(started("r2"), "swing"); // Ada's other window
  assert.equal(router.theirs("r2"), true);
});

test("a Run that the station ignored is not taken for the next one of the person's other window", () => {
  const router = runRouter();
  router.hello(ada.person);
  router.watch("hub/swing.psf", "swing");
  router.ask("swing"); // Bo's run got there first
  router.flowOf(started("r1", bo), "swing");
  router.flowOf(started("r2", ada), "swing");
  assert.equal(router.theirs("r2"), true);
});

/** Bo's page showing "swing", which Ada runs. */
const watching = (): EngineState =>
  play(
    { ...start(), person: bo.person },
    opened("swing"),
    of("swing", { type: "run.started", run: "r1", by: ada } as unknown as ServerMsg),
    of("swing", { type: "log", level: "info", text: "running", run: "r1" } as ServerMsg),
  );
const finished = (more: object = {}) =>
  of("swing", { type: "run.finished", run: "r1", status: "cancelled", ...more } as ServerMsg);
const texts = (s: EngineState) => s.logs.map((l) => l.text);

test("a watched run says its starter, and when they are gone in how long it stops", () => {
  let s = watching();
  assert.deepEqual(s.run?.by, ada);
  s = reduce(s, of("swing", { type: "run.starter", run: "r1", stops_in: 30 }));
  assert.ok(Math.abs(s.run!.stopsAt! - Date.now() - 30_000) < 1000);
  const back = reduce(s, of("swing", { type: "run.starter", run: "r1" }));
  assert.equal(back.run?.stopsAt, undefined);
  s = reduce(s, finished());
  assert.equal(s.run?.abandoned, true);
  assert.equal(texts(s).at(-1), "stopped: Ada disconnected");
});

test("a run said again from its start says its Console lines once", () => {
  const s = play(watching(), of("swing", { type: "run.started", run: "r1", by: ada } as unknown as ServerMsg));
  assert.deepEqual(texts(s), []);
});

test("the starter is told who stopped their run; a watcher of a failed one, whose it was", () => {
  const own = play(
    { ...start(), person: ada.person },
    opened("swing"),
    of("swing", { type: "run.started", run: "r1" }),
    finished({ stopped_by: bo }),
  );
  assert.equal(texts(own).at(-1), "Bo stopped your run");
  const failed = play(
    watching(),
    of("swing", { type: "node.state", node: "inertia", state: "failed" }),
    finished({ status: "failed" }),
  );
  assert.equal(texts(failed).at(-1), "Ada's run failed: inertia failed");
});

test("another's run that goes is let go of when its flow leaves the canvas; one that ended stays", () => {
  const going = reduce(watching(), opened("balance"));
  assert.equal(going.others.swing.run, null);
  assert.equal(goingRun(going), null);
  const ended = play(watching(), finished({ status: "done" }), opened("balance"));
  assert.equal(ended.others.swing.run?.status, "done");
});
