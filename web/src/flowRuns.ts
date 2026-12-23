// What a run makes belongs to the flow that ran. The page keeps it by the ids of the flow's blocks, and two flows may
// name their blocks alike: so each flow the page opens has a key (flowKeys), what its runs made is kept under it
// (engine.ts), and a run's messages go to the flow that asked for the run (runRouter), whichever is on the canvas by
// then. Pure; web/test/flowRuns.test.ts runs both.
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
 *  when the page asked for it (`ask`). `flowOf` says none for the station's own, which are for the flow on the canvas
 *  (`shown`). */
export function runRouter() {
  const runs = new Map<string, string>(); // run id → its flow
  let asked: string | undefined; // a graph.run sent and not yet answered
  let last: string | undefined; // the flow of the run that started last
  let going: string | undefined; // that run, until it has finished
  let sceneDue = false; // and its first scene has not come
  return {
    ask(flow: string) {
      asked = flow;
    },
    /** No run is going on this connection. */
    idle: () => going === undefined,
    flowOf(m: ServerMsg, shown: string): string | undefined {
      switch (m.type) {
        case "run.queued":
        case "run.started": {
          const flow = runs.get(m.run) ?? asked ?? shown;
          runs.set(m.run, flow);
          asked = undefined;
          if (m.type === "run.started") {
            last = flow;
            going = m.run;
            sceneDue = true;
          }
          return flow;
        }
        case "run.finished":
          if (going === m.run) {
            going = undefined;
            sceneDue = false;
          }
          return runs.get(m.run);
        case "run.progress":
        case "run.sample_times":
          return runs.get(m.run);
        case "run.speed":
          return m.run === undefined ? last : runs.get(m.run);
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
