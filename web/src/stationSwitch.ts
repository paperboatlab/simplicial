// The window on another station: the page loads itself again on it (started first when it isn't running), the flow to
// open on it in the address (stationLink.ts's toSearch); an example's window on its flow, or on its folder's station; a
// flow opened without a station.
import { baseName, reloadAt } from "@paperboatlab/ui/workspace";
import {
  APP_BASE,
  GUEST,
  findStation,
  listedAt,
  listHub,
  readPreview,
  rootOf,
  startStation,
  type OpenedFile,
  type Place,
  type Root,
  type Which,
} from "./hubs.ts";
import type { MessageId, Values } from "./messages.ts";
import { exampleFlow, startOf, toSearch } from "./stationLink.ts";
import type { Waiting } from "./stationRouting.ts";
import { keepAsked, keepWhy } from "./waits.ts";

/** The ways the window goes to another station; `failed`: say an error as a toast. */
export function stationSwitch(
  failed: (id: MessageId, err: unknown, params?: Values) => void,
  beginOpening?: () => () => void,
) {
  /** Open the page on another station (started first when it isn't running), the flow to open on it in the address.
   *  `asked`: the person asked for this station; else one written in code may wait, and the flow opens without it.
   *  `leaving`: called as this window goes, so never for a station that wouldn't start. `waits`: what says that the
   *  station waits, with no flow to open, in place of the failure. `start`: what starts a station that runs already: the
   *  window shows its page then, as one that started it does. */
  const switchTo = async (
    to: Place | Which,
    open: OpenedFile | null,
    o: {
      use?: boolean;
      tab?: Window | null;
      sha256?: string;
      asked?: boolean;
      leaving?: () => void;
      waits?: (why: Waiting) => void;
      start?: Which;
    } = {},
  ) => {
    const start = "where" in to ? (startOf(to, rootOf(open)) ?? o.start) : to;
    const finish = o.tab ? undefined : beginOpening?.();
    let navigating = false;
    try {
      let station: string;
      if ("where" in to && to.port) {
        station = GUEST ? `${APP_BASE}/ws/station/${to.port}` : (to.ws ?? `ws://localhost:${to.port}`);
      } else {
        if (!start)
          throw new Error(
            GUEST
              ? "This station has no visible .pst package in the hub. Choose a package from Files or Open .pst."
              : "This station has no .pst or unpackaged station to start. Choose a station from the desktop picker.",
          );
        const digest = "where" in to ? to.sha256 : o.sha256;
        const started = await startStation(start, digest, o.asked);
        if ("waits" in started) {
          if (!open) {
            o.tab?.close();
            if (o.waits) {
              o.waits(started);
              return false;
            }
            const out = started.out ? ` ${started.out} leads out of its folder.` : "";
            failed("simplicial.msg.station-not-started", `This station waits for you to start it.${out}`, {
              station: "name" in to && to.name ? to.name : "the station",
            });
            return false;
          }
          // The flow without its station, which the address keeps: Run starts it
          keepWhy(sessionStorage, open, started);
          const search = toSearch(
            { open: { hub: open.hub, path: open.path }, start, nostation: true },
            location.search,
          );
          o.leaving?.();
          reloadAt(`${location.pathname}?${search}${location.hash}`);
          navigating = true;
          return true;
        }
        if (o.asked) keepAsked(sessionStorage, started.port, start);
        station = GUEST ? `${APP_BASE}/ws/station/${started.port}` : (started.ws ?? `ws://localhost:${started.port}`);
      }
      const search = toSearch(
        {
          station,
          open: open ? { hub: open.hub, path: open.path } : undefined,
          use: o.use,
          start,
        },
        location.search,
      );
      if (o.tab) o.tab.location.href = `${location.pathname}?${search}`;
      else {
        o.leaving?.();
        reloadAt(`${location.pathname}?${search}${location.hash}`); // a morph's way back kept (QA of Morph mode, B1)
        navigating = true;
      }
      return true;
    } catch (e) {
      o.tab?.close();
      failed("simplicial.msg.station-not-started", e, { station: "name" in to && to.name ? to.name : "the station" });
      return false;
    } finally {
      if (!navigating) finish?.();
    }
  };
  /** An example's window: the station of its folder `at`, the one running if there is one (findStation, as a .psf's). */
  const openExampleStation = async (at: string) => {
    const root = { folder: at.replace(/[\\/][^\\/]+[\\/]*$/, "") || "/" },
      path = baseName(at);
    const st = await listHub(root).then(
      () => listedAt(root, path)?.station,
      () => undefined,
    );
    const f = st?.name ? await findStation({ ...root, name: st.name, version: st.version }).catch(() => null) : null;
    const running = f && "found" in f && f.found.port ? f.found : null;
    return switchTo(running ?? { ...root, path }, null);
  };
  /** A folder or hub that is itself a station, its station.toml at its top: the window goes to that station when it runs
   *  or may start by itself. One that waits for the person is told to `waits`: its name, why, and what starts it. `on`:
   *  the port of the window's station. `inside`: a folder of the hub `root` instead, ending in a slash. True when the
   *  window goes. */
  const openFolderStation = async (
    root: Root,
    on: number | undefined,
    waits: (station: string, why: Waiting, start: () => void) => void,
    inside = "",
  ): Promise<boolean> => {
    const at = inside.slice(0, -1) || ".";
    const top: Which = { ...root, path: at };
    const f = await listHub(root)
      .then((rows) =>
        rows.some((r) => r.kind === "file" && r.path === `${inside}station.toml`) ? findStation(top) : null,
      )
      .catch(() => null);
    if (!f || !("found" in f) || f.found.path !== at) return false;
    const { name, port } = f.found;
    if (port && port === on) return false;
    return switchTo(port ? f.found : top, null, {
      start: top,
      waits: (why) => waits(name, why, () => void switchTo({ ...top, name }, null, { asked: true })),
    });
  };
  const reopen = (at: OpenedFile, nostation: boolean, leaving?: () => void) => {
    leaving?.();
    reloadAt(
      `${location.pathname}?${toSearch({ open: { hub: at.hub, path: at.path }, nostation }, location.search)}${location.hash}`,
    );
  };
  /** Open the flow without a station: read only, its blocks lost blocks, nothing runs. */
  const without = (at: OpenedFile, leaving?: () => void) => reopen(at, true, leaving);
  /** Open the flow as a new window does, on its own station: from a window that has none. */
  const afresh = (at: OpenedFile, leaving?: () => void) => reopen(at, false, leaving);
  /** A window on an example's folder, or on a copy of it (its example.toml at the top): the folder `root`, or `inside`
   *  (ending in a slash) of the hub `root`. One that is no station itself opens its flow as a new window does, on the
   *  station the flow names: the scratchpad, or a package beside it. True when the window goes. */
  const openExampleFlow = async (root: Root, inside = ""): Promise<boolean> => {
    const rows = await listHub(root).catch(() => []);
    const paths = rows.filter((r) => r.path.startsWith(inside)).map((r) => r.path.slice(inside.length));
    if (!paths.includes("example.toml") || paths.includes("station.toml")) return false;
    const manifest = await readPreview(root, `${inside}example.toml`, AbortSignal.timeout(10_000)).then(
      (r) => r.text(),
      () => "",
    );
    const path = exampleFlow(paths, manifest);
    if (!path) return false;
    afresh({ ...root, path: inside + path });
    return true;
  };
  return { switchTo, openExampleFlow, openExampleStation, openFolderStation, without, afresh };
}
