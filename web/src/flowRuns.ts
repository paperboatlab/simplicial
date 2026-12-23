// What a run makes belongs to the flow that ran. The page keeps it by the ids of the flow's blocks, and two flows may
// name their blocks alike: so each flow the page opens has a key (flowKeys), what its runs made is kept under it
// (engine.ts), and a run's messages go to the flow that asked for the run (runRouter), whichever is on the canvas by
// then. A run that others may watch says its id on every message, and which flow it is of as the page told the station
// with flow.watch. Pure; web/test/flowRuns.test.ts runs both.
import type { OpenedFile } from "./hubs.ts";
import type { ServerMsg } from "./protocol.ts";

/** The keys of the flows the page opens: a file by where it is, so opening it again finds its last run; a flow with no
 *  file its own each time. "" is the station's starter, on the canvas until a flow is opened. */
export function flowKeys() {
  let count = 0;
  const files = new Map<string, string>(); // where a file is → its key
  const where = ({ hub, folder, path }: OpenedFile) => JSON.stringify([hub ?? "", folder ?? "", path]);
  return {
    opened(file: OpenedFile | null): string {
      const known = file ? files.get(where(file)) : undefined;
      if (known) return known;
      const key = `flow ${++count}`;
      if (file) files.set(where(file), key);
      return key;
    },
    /** The flow `key` is now the file `to` (Save as): its runs go with it, and where it was is another flow's. */
    saved(key: string, to: OpenedFile) {
      for (const [at, k] of files) if (k === key) files.delete(at);
      files.set(where(to), key);
    },
  };
}

/** Which flow each station message is about, for one connection. A run's messages are its flow's: the one on the canvas
 *  when the page asked for it (`ask`), or the one a watched run says it is of. `flowOf` says none for the station's own,
 *  which are for the flow on the canvas (`shown`). */
export function runRouter() {
  const runs = new Map<string, string>(); // run id → its flow
  const others = new Set<string>(); // the runs this connection didn't start
  const names = new Map<string, string>(); // a flow as the station was told it (flow.watch) → its key
  let me: string | undefined; // who this connection is among those who watch runs (hello.person)
  let asked: string | undefined; // a graph.run sent and not yet answered
  let last: string | undefined; // the flow of this connection's run that started last
  let going: string | undefined; // that run, until it has finished
  let sceneDue = false; // and its first scene has not come
  return {
    hello(person: string | undefined) {
      me = person;
    },
    /** The station is told that `flow`, which it knows as `name`, is the one shown. */
    watch(name: string, flow: string) {
      if (name) names.set(name, flow);
    },
    ask(flow: string) {
      asked = flow;
    },
    /** No run of this connection's is going. */
    idle: () => going === undefined,
    /** This connection didn't start `run`: another person did, or another window of the same one. */
    theirs: (run: string) => others.has(run),
    flowOf(m: ServerMsg, shown: string): string | undefined {
      if (m.type === "run.queued" || m.type === "run.started") {
        const named = m.flow === undefined ? undefined : names.get(m.flow);
        let flow = runs.get(m.run);
        if (flow === undefined) {
          // a watched run is this connection's when it asked for a run of that flow and the run is its person's
          const mine = m.by === undefined || (asked !== undefined && m.by.person === me && (named ?? asked) === asked);
          if (mine) {
            flow = named ?? asked ?? shown;
            asked = undefined;
          } else {
            others.add(m.run);
            if (named !== undefined && named === asked && m.by?.person !== me) asked = undefined; // it has the flow
            flow = named ?? shown;
          }
          runs.set(m.run, flow);
        }
        if (m.type === "run.started" && !others.has(m.run)) {
          last = flow;
          going = m.run;
          sceneDue = m.by === undefined; // a watched run's scene says its run
        }
        return flow;
      }
      if (m.type === "run.finished" && going === m.run) {
        going = undefined;
        sceneDue = false;
      }
      const run = m.type !== "hello" && "run" in m ? m.run : undefined; // a hello's `run` is its settings
      if (run !== undefined) return runs.get(run);
      switch (m.type) {
        case "run.speed":
        case "signal":
        case "signals":
        case "node.state":
        case "node.progress":
        case "metric":
        case "monitor.state":
        case "frame":
        case "scene.patch":
        case "series.state":
          return last;
        // a run's scene comes after its run.started; any other is the station showing what the canvas asked
        case "scene":
          if (!sceneDue) return undefined;
          sceneDue = false;
          return last;
        case "log":
        case "variables.patch":
          return going === undefined ? undefined : last;
        default:
          return undefined;
      }
    },
  };
}
