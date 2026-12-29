// What the splash says while the window waits for its station (E6): installing toolkits, the start failed, or
// connecting (again). Pure; web/test/splash.test.ts runs it.
import type { Status } from "./hubs.ts";

/** Names in words: "a", "a and b", "a, b and c". */
export const words = (names: string[]) =>
  names.length < 2 ? names.join("") : `${names.slice(0, -1).join(", ")} and ${names.at(-1)}`;

/** The line under "Loading station.py": the station's address, then once its file has run for a while, for how long. */
export function loadingDetail(seconds: number, url: string) {
  if (seconds < 15) return url;
  const time = `${Math.floor(seconds / 60)}:${String(Math.floor(seconds % 60)).padStart(2, "0")}`;
  return `It has been running for ${time}. The station starts once the file has run to its end`;
}

/** The splash's line and the detail under it. `installing`: the toolkits being installed; `stage`: where the start or
 *  the install is, and none while nothing is under way; `failed`: the station's start, failed; `retrying`: the first
 *  try found no station; `url`: the station's. */
export function splashWords(at: {
  installing: string[] | null;
  stage?: string;
  failed: Status | null;
  retrying: boolean;
  url: string;
}): { say: string; detail: string } {
  const { installing, failed } = at;
  if (installing)
    return {
      say: `Installing the ${words(installing)} toolkit${installing.length > 1 ? "s" : ""}`,
      detail: `Built once, then the station starts${at.stage ? ` · ${at.stage}` : ""}`,
    };
  if (failed)
    return {
      say: `${failed.name} ${failed.waits ? "is not started" : "didn't start"}`,
      detail: failed.error ?? "see the log",
    };
  if (at.stage === "podman") return { say: "Starting Podman", detail: at.url };
  if (at.stage === "connecting" || at.stage === "waiting") return { say: "Connecting to the station", detail: at.url };
  if (at.stage?.startsWith("loading:")) return { say: `Loading ${at.stage.slice("loading:".length)}`, detail: at.url };
  if (at.stage?.startsWith("runtime:")) {
    const id = at.stage.slice("runtime:".length);
    const [runtime, version] = id.split("@", 2);
    const name = runtime === "python" ? "Python" : runtime === "julia" ? "Julia" : runtime;
    return { say: version ? `Starting ${name} ${version}` : `Starting the ${name} runtime`, detail: at.url };
  }
  // "retrying" only when nothing is starting the station: a stage with no words of its own is still a start
  if (at.retrying && !at.stage) return { say: "Waiting for the station", detail: `${at.url} · retrying` };
  return { say: "Connecting to the station", detail: at.url };
}
