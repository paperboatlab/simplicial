import assert from "node:assert/strict";
import { test } from "node:test";
import { initial, reduce, type EngineState } from "../src/engine.ts";
import { RESTART_LABEL } from "../src/menus.ts";
import { news, restartWaits } from "../src/news.ts";
import { ReplayStore } from "../src/replay.ts";
import { TraceStore } from "../src/traces.ts";

const open = { connection: "open" as const, engine: "cartpole", run: null, failed: [] };
const running = { ...open, run: { id: "r1", progress: 0.5, status: "running" as const } };

test("the first hello says nothing: the splash showed it", () => {
  assert.deepEqual(news({ ...open, connection: "connecting", engine: "" }, open), []);
});

test("losing the station is working until it is back", () => {
  assert.deepEqual(
    news(open, { ...open, connection: "closed" }).map((n) => [n.about, n.state]),
    [["station", "working"]],
  );
  assert.deepEqual(
    news({ ...open, connection: "connecting" }, open).map((n) => [n.about, n.state]),
    [["station", "done"]],
  );
  assert.deepEqual(news({ ...open, connection: "connecting" }, { ...open, connection: "closed" }), []); // a retry that missed
});

test("a run that ends in a fault names the block; done and cancelled say nothing", () => {
  const [n] = news(running, { ...running, run: { ...running.run, status: "failed" }, failed: ["pid"] });
  assert.equal(n.state, "failed");
  assert.match(n.detail!, /^pid failed · see the Console/);
  assert.deepEqual(news(running, { ...running, run: { ...running.run, status: "done" } }), []);
  assert.deepEqual(news(running, { ...running, run: { ...running.run, status: "cancelled" } }), []);
});

test("a run stopped on a state past every number says which block, when and what to do, in one toast", () => {
  const was: EngineState = { ...initial, ...open, traces: new TraceStore(), sceneHistory: new ReplayStore() };
  const started = reduce(was, { type: "run.started", run: "r3" });
  const said = reduce(started, {
    type: "log",
    level: "error",
    node: "d",
    msg: "simplicial.msg.not-finite",
    text: "d: its state is no longer finite: the run stopped at 13.65 s. The clock step may be too long for it.",
  });
  const failed = reduce(said, { type: "run.finished", run: "r3", status: "failed" });
  // the error's line and the run's end come apart, or together: the run's toast alone says it, once
  for (const pairs of [
    [
      [was, started],
      [started, said],
      [said, failed],
    ],
    [[was, failed]],
    [[started, failed]],
  ] as const) {
    const toasts = pairs.flatMap(([a, b]) => news(a, b));
    assert.deepEqual(
      toasts.map((n) => [n.about, n.title, n.detail, n.state, n.msg]),
      [["run", "d is no longer finite", "The run stopped at 13.65 s.", "failed", "simplicial.msg.not-finite"]],
    );
  }
  // a solver with steps of its own that gives up on a value that is no number, said in its own words
  const nan = reduce(started, {
    type: "log",
    level: "error",
    node: "root",
    msg: "simplicial.msg.not-a-number",
    text: "root: it gave a value that isn't a number: the run stopped at 2 s. Look at what it computes there.",
  });
  const gave = news(started, reduce(nan, { type: "run.finished", run: "r3", status: "failed" }));
  assert.deepEqual(
    gave.map((n) => [n.about, n.title, n.detail, n.msg]),
    [["run", "root gave a value that isn't a number", "The run stopped at 2 s.", "simplicial.msg.not-a-number"]],
  );
});

test("a run lost with the station fails as well; a saved failed run opened does not", () => {
  const lost = news(running, { ...running, connection: "closed", run: { ...running.run, status: "failed" } });
  assert.deepEqual(
    lost.map((n) => n.about),
    ["station", "run"],
  );
  assert.match(lost[1].detail!, /went away/);
  assert.deepEqual(news(open, { ...open, run: { id: "record", progress: 1, status: "failed" } }), []);
});

test("a watched run: who failed or dropped it, and to its starter who stopped it", () => {
  const ada = { person: "p1", name: "Ada" },
    bo = { person: "p2", name: "Bo" };
  const theirs = { ...running, person: "p2", run: { ...running.run, by: ada } };
  const [failed] = news(theirs, { ...theirs, run: { ...theirs.run, status: "failed" }, failed: ["inertia"] });
  assert.equal(failed.title, "Ada's run failed");
  assert.match(failed.detail!, /^inertia failed/);
  const [gone] = news(theirs, { ...theirs, run: { ...theirs.run, status: "cancelled", abandoned: true } });
  assert.deepEqual([gone.title, gone.detail], ["Ada's run stopped", "Ada disconnected"]);
  // somebody stopping it is nothing to tell its watchers
  assert.deepEqual(news(theirs, { ...theirs, run: { ...theirs.run, status: "cancelled", stoppedBy: bo } }), []);
  const own = { ...running, person: "p1" };
  const [stopped] = news(own, { ...own, run: { ...own.run, status: "cancelled", stoppedBy: bo } });
  assert.equal(stopped.title, "Bo stopped your run");
  // lost with the station, it may go on: only the station's own toast
  const lost = news(theirs, { ...theirs, connection: "closed", run: { ...theirs.run, status: "failed" } });
  assert.deepEqual(
    lost.map((n) => n.about),
    ["station"],
  );
});

test("a run whose start and failure both come before the page draws is told all the same, once", () => {
  const was: EngineState = {
    ...initial,
    ...open,
    person: "p2",
    traces: new TraceStore(),
    sceneHistory: new ReplayStore(),
  };
  const failing = (by?: { person: string; name: string }) =>
    reduce(reduce(was, { type: "run.started", run: "r2", by }), { type: "run.finished", run: "r2", status: "failed" });
  const theirs = failing({ person: "p1", name: "Ada" });
  assert.deepEqual(
    news(was, theirs).map((n) => n.title),
    ["Ada's run failed"],
  );
  assert.deepEqual(news(theirs, { ...theirs }), []);
  assert.deepEqual(
    news(was, failing()).map((n) => n.title),
    ["The run failed"],
  );
});

test("a run that was over when the page came to its flow is shown, not told", () => {
  const was: EngineState = {
    ...initial,
    ...open,
    person: "p2",
    traces: new TraceStore(),
    sceneHistory: new ReplayStore(),
  };
  const started = reduce(was, { type: "run.started", run: "r2", by: { person: "p1", name: "Ada" } });
  const over = reduce(started, { type: "run.finished", run: "r2", status: "failed", past: true });
  assert.equal(over.run?.status, "failed");
  assert.deepEqual(news(was, over), []); // its start and end drawn together
  assert.deepEqual(news(started, over), []); // and one after the other
});

// paperboat#258: a toolkit installed, updated or removed anywhere
const cart = {
  ...open,
  engine: "cart",
  toolkits: [
    { name: "control", repo: "", installed: true, required: true },
    { name: "optimization", repo: "", installed: true },
  ],
};
const change = (c: Partial<NonNullable<typeof cart & { toolkitChange: unknown }>["toolkitChange"]> & object) =>
  ({ added: [], removed: [], package: null, from: "launcher", ...c }) as never;
const toolkit = (name: string, version: string) => ({ kind: "toolkit", name, version });
const subsystems = (name: string, version: string) => ({ kind: "subsystem-library", name, version });

test("a toolkit this station uses, updated anywhere: Restart station or Later; the old blocks run until then", () => {
  const [n] = news(cart, {
    ...cart,
    toolkitChange: change({
      added: [toolkit("control", "0.3.1")],
      package: { name: "control", version: "0.3.1", was: "0.3.0" },
    }),
  });
  assert.deepEqual(
    { about: n.about, title: n.title, detail: n.detail, restart: n.restart, state: n.state },
    {
      about: "toolkit",
      title: "Toolkit control updated to 0.3.1",
      detail: 'the station "cart" runs the old blocks until it restarts · from the Launcher',
      restart: true,
      state: "warning",
    },
  );
});

test("a toolkit the station starts again for by itself: said so, with no key, now or at the run's end", () => {
  for (const [restart, said] of [
    ["now", "its blocks come in a moment"],
    ["after-runs", "its blocks come when the run ends"],
  ]) {
    const [n] = news(cart, {
      ...cart,
      toolkitChange: change({ added: [toolkit("mpc", "0.1.2")], restart }),
    });
    assert.deepEqual(
      { detail: n.detail, restart: n.restart, state: n.state },
      { detail: `${said} · from the Launcher`, restart: undefined, state: "done" },
    );
  }
});

test("while a run goes the notice has no Restart station and says why; after it, it is as it was", () => {
  const act = (label: string) => ({ label, run: () => {} });
  const asks = { detail: "it runs the old blocks", actions: [act(RESTART_LABEL), act("Later")] },
    other = { detail: "saved", actions: [act("Show")] },
    plain = { detail: "done" };
  const list: Parameters<typeof restartWaits>[0] = [asks, other, plain];
  const [waits, ...rest] = restartWaits(list, "A run is in progress");
  assert.equal(waits.detail, "it runs the old blocks · A run is in progress");
  assert.deepEqual(
    waits.actions?.map((a) => a.label),
    ["Later"],
  );
  assert.deepEqual(rest, [other, plain]);
  assert.equal(restartWaits(list, ""), list);
});

test("in a shared hub a restart is the host's: the same news offers no key and says who restarts", () => {
  const now = { ...cart, toolkitChange: change({ added: [toolkit("control", "0.3.1")] }) };
  const [n] = news(cart, now, false);
  assert.equal(n.restart, undefined);
  assert.equal(n.detail, 'the station "cart" runs the old blocks until the host restarts it · from the Launcher');
});

test("a toolkit it doesn't use: said, nothing to restart; the same change twice says it once", () => {
  const c = change({
    added: [toolkit("mpc", "0.1.2")],
    package: { name: "mpc", version: "0.1.2", was: "" },
    from: "terminal",
  });
  const [n] = news(cart, { ...cart, toolkitChange: c });
  assert.equal(n.title, "Toolkit mpc 0.1.2 installed");
  assert.equal(n.detail, "a station that uses it loads it when it starts · from the terminal");
  assert.equal(n.restart, undefined);
  assert.deepEqual(news({ ...cart, toolkitChange: c }, { ...cart, toolkitChange: c }), []);
});

test("a toolkit the station needs, removed: said missing, and no Restart (it couldn't start without it)", () => {
  const [gone] = news(cart, {
    ...cart,
    toolkitChange: change({ removed: [toolkit("control", "0.3.1")], from: "julix" }),
  });
  assert.deepEqual(
    { title: gone.title, detail: gone.detail, restart: gone.restart, state: gone.state },
    {
      title: "Toolkit control removed",
      detail: 'the station "cart" needs control to start again; it keeps the blocks it loaded until then · from Julix',
      restart: undefined,
      state: "warning",
    },
  );
  // one it doesn't need, removed: a plain note
  const [other] = news(cart, { ...cart, toolkitChange: change({ removed: [toolkit("mpc", "0.1.2")] }) });
  assert.deepEqual(
    [other.detail, other.restart],
    ["a station that used it needs it again to start · from the Launcher", undefined],
  );
});

test("a package's subsystems are no toolkit: said as what they are, and no station restarts for them", () => {
  const said = (c: Parameters<typeof change>[0]) =>
    news(cart, { ...cart, toolkitChange: change(c) }).map((n) => [n.title, n.detail, n.state, n.restart]);
  const shelf = "in the block library, under Subsystems · from Simplicial";
  assert.deepEqual(
    said({
      added: [subsystems("lab-blocks", "0.1.0")],
      package: { name: "lab-blocks", version: "0.1.0", was: "" },
      from: "simplicial",
    }),
    [["Subsystems of lab-blocks 0.1.0 installed", shelf, "done", undefined]],
  );
  assert.deepEqual(
    said({
      added: [subsystems("lab-blocks", "0.2.0")],
      removed: [subsystems("lab-blocks", "0.1.0")],
      package: { name: "lab-blocks", version: "0.2.0", was: "0.1.0" },
      from: "simplicial",
    }),
    [["Subsystems of lab-blocks updated to 0.2.0", shelf, "done", undefined]],
  );
  assert.deepEqual(said({ removed: [subsystems("lab-blocks", "0.2.0")] }), [
    ["Subsystems of lab-blocks removed", "a flow that has one keeps its copy · from the Launcher", "done", undefined],
  ]);
  // a package may bring a toolkit and subsystems under one name: its toolkit says it, and what the station does
  const both = said({
    added: [toolkit("control", "0.3.1"), subsystems("control", "0.3.1")],
    package: { name: "control", version: "0.3.1", was: "0.3.0" },
  });
  assert.deepEqual(
    both.map((n) => [n[0], n[3]]),
    [["Toolkit control updated to 0.3.1", true]],
  );
});

// an error line the engine said with its catalogue id (session.cpp): a toast with Learn more on its page; a run's
// own failure says it once (the run's toast), and a line without an id stays in the Console
test("an engine error with its message's id is a toast that links the message; others stay in the Console", () => {
  const line = {
    level: "error",
    text: "invalid variables: level: not a number",
    msg: "simplicial.msg.invalid-variables",
  };
  const [n] = news({ ...open, logs: [] }, { ...open, logs: [line] });
  assert.deepEqual(
    [n.about, n.title, n.state, n.msg, n.help],
    [
      "engine",
      line.text,
      "failed",
      line.msg,
      "https://paperboatlab.org/docs/simplicial/next/help/simplicial.msg.invalid-variables.html",
    ],
  );
  assert.deepEqual(
    news({ ...open, logs: [] }, { ...open, logs: [{ level: "error", text: "pid: division by zero" }] }),
    [],
  );
  assert.deepEqual(news({ ...running, logs: [] }, { ...running, logs: [line] }), []);
});

test("an engine error is a toast also when the station's restart ends the connection right after it", () => {
  const first = { level: "info", text: "connected to furuta" };
  const line = {
    level: "error",
    text: "The station still runs its old code",
    msg: "simplicial.msg.module-behind",
  };
  const lost = { level: "warn", text: "connection lost, reconnecting…" };
  const was = { ...open, logs: [first] };
  const now = { ...open, connection: "closed" as const, logs: [first, line, lost] };
  assert.deepEqual(
    news(was, now)
      .filter((n) => n.about === "engine")
      .map((n) => n.title),
    [line.text],
  );
  // said once
  assert.deepEqual(news(now, { ...now, logs: [...now.logs, lost] }), []);
});

test("a shared station's run is not failed by a lost connection: it is said again, or it went away", () => {
  const open2 = reduce({ ...initial, engine: "cartpole" }, { type: "connection", value: "open" });
  const started = (flow?: string) =>
    reduce(open2, { type: "run.started", run: "r1", duration: 10, ...(flow ? { flow } : {}) });
  const lost = (s: EngineState) => reduce(s, { type: "connection", value: "closed", kept: true });
  const cut = lost(started("flow.psf"));
  assert.equal(cut.run?.status, "running");
  assert.deepEqual(
    news(started("flow.psf"), cut).map((n) => n.about),
    ["station"],
  );
  // the station says it again, from its start
  const back = reduce(reduce(cut, { type: "connection", value: "open" }), {
    type: "run.started",
    run: "r1",
    duration: 10,
    flow: "flow.psf",
  });
  assert.equal(reduce(back, { type: "run.gone" }), back);
  assert.equal(back.run?.status, "running");
  // it never does
  const gone = reduce(reduce(cut, { type: "connection", value: "open" }), { type: "run.gone" });
  assert.equal(gone.run?.status, "failed");
  assert.match(news(cut, { ...gone, connection: "open" }).at(-1)!.detail!, /went away/);
  // a run nobody else may watch ends with its connection, and so does every run of a station that holds none
  assert.equal(lost(started()).run?.status, "failed");
  assert.equal(reduce(started("flow.psf"), { type: "connection", value: "closed" }).run?.status, "failed");
});
