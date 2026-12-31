// The workspace and its files (plans/2026-11-26_11-05_one_file_workflow.md): a folder on this computer or a hub
// (paperboat#16), what the page's server works in, switched at runtime (/__paperboat/workspace). The hubs come from
// `paperboat hub list --json` (Malachite's command: no Malachite, no hub); a workspace's tree and its .psf files from
// /__paperboat/hub/files and /hub/file, by `hub=<id>` or `folder=<absolute path>` (engine/core/src/web/hub_routes.cpp). The
// store every Paperboat app shares (recent.json, settings.json under $PAPERBOAT_HOME) is read and written there too.
import { goneBy, hubGoneWords } from "@paperboatlab/ui/gone-words";
import {
  browserSettingsIO,
  eventSocket,
  SERVER_HEADER,
  serverFetch,
  serverReplaced,
  sharedHubPage,
  type AppEntry,
  type AppSession,
  type RecentStore,
  type SettingsIO,
  type Workspace,
} from "@paperboatlab/ui/workspace";
import {
  type DropWrite,
  type FileEntry,
  type FileOpReason,
  sendInParts,
  type Stamp,
  type TrashItem,
} from "@paperboatlab/ui/files";
import { pbrClient } from "@paperboatlab/ui/pbr";
import { PLACE_NAMES, type Hub, type HubPlace } from "@paperboatlab/ui/hub";
import { offeredVersion, type Example } from "@paperboatlab/ui";
import type { StationFlow, StationFlow0, SubsystemFile } from "./protocol.ts";
import { parsePss } from "./flow/pss.ts";
import { parseFlow } from "./project.ts";
import type { NeedCheck } from "@paperboatlab/ui/packages";
import type { Need } from "./needs.ts";
import type { MakeDry as Dry } from "@paperboatlab/ui/packages";
import type { HubPss, ShelfPss } from "./flow/librarySearch.ts";
import { docsUrl } from "./docs.ts";
import { messageSpec, say } from "./messages.ts";
import type { PresenceResponse } from "./presence.ts";
import { type KeptRun, type ResultsChoice, writeResults } from "./saveResults.ts";
import { parseStartedStation, sharedStationStartUrl, type StartedStation, type Waiting } from "./stationRouting.ts";

export { parseFlow };

/** Shared-hub gateway context injected on <html> by page_server.cpp (paperboat#724). */
const docData = typeof document !== "undefined" ? document.documentElement.dataset : undefined;
export const GUEST = docData?.guest === "1";
export const APP_BASE = (docData?.base ?? "").replace(/\/+$/, "");
export const HUB_BASE = (docData?.hubBase ?? "").replace(/\/+$/, "");
export const appUrl = (path: string) => `${APP_BASE}${path}`;
/** What a guest's page asks of the shared hub itself: what it holds, and to sign out. */
export const hubPage = sharedHubPage(HUB_BASE);
/** What a shared hub holds, for the page's own hub window: the route of the Paperboat that shares it. */
export const hubData = GUEST ? hubPage.hubData : undefined;

/** What File › Open shows: flows and stations. Save as writes the first. */
export const TYPES = ["psf", "pst"] as const;
/** Where files are read and written: a hub (its id) or a folder on this computer (its absolute path). */
export type Root = { hub: string; folder?: undefined } | { folder: string; hub?: undefined };
/** The file open now: a path in its hub or folder, or only a name (a download: it has no place to save back to). */
export type OpenedFile = { hub?: string; folder?: string; path: string };
/** A workspace's or a file's root; none for a download. */
export const rootOf = (
  w: { kind?: string; hub?: string; folder?: string; root?: string } | null | undefined,
): Root | undefined =>
  !w
    ? undefined
    : w.hub
      ? { hub: w.hub }
      : w.folder
        ? { folder: w.folder }
        : w.kind === "folder" && w.root
          ? { folder: w.root }
          : undefined;
const key = (r: Root) => r.hub ?? `folder:${r.folder}`;
export const sameRoot = (a: Root | undefined, b: Root | undefined) => !!a && !!b && key(a) === key(b);

/** One hub as the page's server lists it. */
export type ServedHub = {
  id: string;
  name: string;
  place?: string;
  path: string;
  /** The folder can't be used as a hub; with `notHub` or `problem` it is there (as `paperboat hub list --json` says). */
  missing?: boolean;
  /** The folder is there and has no `.paperboat/hub.toml`. */
  notHub?: boolean;
  /** The hub's `hub.toml` can't be read: why. */
  problem?: string;
  conflicts?: number;
  psf?: number;
  pst?: number;
};

export const toHub = (h: ServedHub): Hub => ({
  id: h.id,
  name: h.name,
  path: h.path,
  place: h.place && h.place in PLACE_NAMES ? (h.place as HubPlace) : "local",
  ...(h.missing ? { missing: true } : {}),
  ...(h.notHub ? { notHub: true } : {}),
  ...(h.problem ? { problem: h.problem } : {}),
  ...(h.conflicts ? { conflicts: h.conflicts } : {}),
});

/** A station as a hub entry names it: a .pst's or station folder's station.toml, a .psf's header. */
export type EntryStation = { name: string; sha256?: string; version?: string; path?: string };
/** A row as the server gives it: a .pst's `station`, a .psf's `station`, its `parent` (the path of its .pst; null: its
 *  station is found nowhere) and `warn` (why), which the kit's picker reads (`byParent`); a file's `mtime`, when it was
 *  last written (seconds since 1970), which the station page orders a station's flows by. */
export type Row = {
  path: string;
  kind: "file" | "folder";
  station?: EntryStation;
  parent?: string | null;
  warn?: string;
  mtime?: number;
};
export type HubEntry = FileEntry & { station?: EntryStation; mtime?: number };

/** The server's rows (in tree order) as the kit's FileTree takes them, the station fields kept, a .pst's version its badge. */
export const toEntries = (rows: readonly Row[]): HubEntry[] =>
  rows.map(({ path, kind, ...rest }) => ({
    path,
    kind,
    name: path.slice(path.lastIndexOf("/") + 1),
    depth: path.split("/").length - 1,
    ...rest,
    ...(path.endsWith(".pst") && rest.station?.version ? { badge: rest.station.version } : {}), // a station's version beside it
  }));

/** The file's name in the bar and Save as: "a/b/pendulum.psf" → "pendulum". */
export const stem = (path: string) => path.slice(path.lastIndexOf("/") + 1).replace(/\.psf$/i, "");

/** What the page asks of its own server: that server only (the kit's serverFetch). One that took its port after it
 *  stopped (another session's, another Paperboat home's) is asked nothing, and the window says so (ServerGone, #395). */
// Shared servers may be temporarily unreachable. Keep the kit's server ID guard, but
// use a logical key so a network outage doesn't trigger the local port shutdown probe.
export const PAGE_SERVER = GUEST ? `hub:${APP_BASE}` : "/";
// A guest's page whose sign-in is over is answered 401 by Paperboat to every request from then on, with {gone: {by}} where
// the host took them out (paperboat-ui#822). A guest's page asks every second (presence.ts), so it hears at once; from
// then on the window answers for the host's computer, which is asked nothing more.
/** Why a guest is out of the hub. `by`: who took them out; none where the sign-in only ended. */
export type Out = { by?: string };
let out: Out | undefined;
const waiting = new Set<(out: Out) => void>();
/** Whether this guest is out of the hub. */
export const isOut = () => out !== undefined;
/** Calls `on` once this guest is out of the hub. */
export function onOut(on: (out: Out) => void) {
  if (out) on(out);
  waiting.add(on);
  return () => void waiting.delete(on);
}
async function served(url: string, init?: RequestInit): Promise<Response> {
  if (out) return new Response(out.by === undefined ? "Access ended" : hubGoneWords(out.by).join(" "), { status: 401 });
  return heardOut(await serverFetch(appUrl(url), { cache: "no-store", ...init }, PAGE_SERVER));
}

/** An answer as it came, after what it says of a guest who is out of the hub. */
async function heardOut(r: Response): Promise<Response> {
  if (GUEST && r.status === 401 && !out) {
    const by = goneBy(
      r.status,
      await r
        .clone()
        .json()
        .catch(() => null),
    );
    if (!out) {
      out = { by };
      for (const on of waiting) on(out);
    }
  }
  return r;
}

/** Paperboat's results service, on the hub or folder that is open: every .pbr the page reads or writes. */
export const resultsService = pbrClient({
  base: "/__paperboat/pbr",
  fetch: (url, init) => served(String(url), init),
  // a guest's page reaches its event stream at the app's address, as it does the requests
  eventSource: (url) => eventSocket(appUrl(url)),
});

/** A refusal of the engine's as an Error: its words, and its message's id (X-Paperboat-Msg, web/http.cpp's refuse) with
 *  Learn more on its page, which the toast that says it (docs.ts failed) takes. */
export async function refusal(r: Response): Promise<Error & { msg?: string; help?: string }> {
  const e: Error & { msg?: string; help?: string } = new Error((await r.text()).trim() || `${r.status}`);
  const id = r.headers.get("x-paperboat-msg");
  if (id && messageSpec(id)) Object.assign(e, { msg: id, help: docsUrl(id) });
  return e;
}

async function ask(url: string, init?: RequestInit): Promise<Response> {
  const r = await served(url, init);
  if (!r.ok) throw await refusal(r);
  return r;
}
const q = (r: Root, path?: string) =>
  `?${new URLSearchParams({ ...(r.hub ? { hub: r.hub } : { folder: r.folder! }), ...(path === undefined ? {} : { path }) })}`;
const page = (body?: unknown): RequestInit => ({
  method: "POST",
  headers: { "Content-Type": "application/json", "X-Paperboat-Page": "1" },
  ...(body === undefined ? {} : { body: JSON.stringify(body) }),
});

// the server holds a request whole in memory, and reads it for 30 s at most: a dropped file comes in parts
const PART = 2 * 1024 * 1024;
/** The largest file a drop brings: kDropMax in engine/core/src/web/drop_routes.cpp. */
const DROP_MAX = 2 ** 31;

/** A file or folder a drop on Files brought (engine/core/src/web/drop_routes.cpp): a new one, or refused. `file` null:
 *  the folder. Refused as "taken" where the name is, and the kit takes the next free one. */
export async function addDropped(r: Root, path: string, file: File | null, job: Parameters<DropWrite>[2]) {
  const url = `/__paperboat/hub/add${q(r, path)}`;
  if (serverReplaced(PAGE_SERVER)) throw new Error("another server answers here now");
  // its size is known before anything is sent: one over the limit is refused here, not after it was copied
  if (file && file.size > DROP_MAX)
    throw Object.assign(new Error(say("simplicial.msg.drop-too-large").title), {
      reason: "refused",
      msg: "simplicial.msg.drop-too-large",
    });
  // a guest who is out of the hub sends no file: served() answers for the host's computer
  const answer =
    file && !out
      ? await heardOut(
          await sendInParts(appUrl(url), file, { ...job, part: PART, headers: { "X-Paperboat-Page": "1" } }),
        )
      : await served(file ? url : `${url}&dir=1`, page());
  if (!answer.ok) throw Object.assign(await refusal(answer), { reason: answer.status === 412 ? "taken" : "refused" });
  return (await answer.json()) as { path: string; expect?: Stamp };
}

/** The hubs this machine knows; none without Malachite, for shared-hub guests, or when the page has no server. */
export async function listHubs(): Promise<Hub[]> {
  if (GUEST) return [];
  try {
    const list = (await (await ask("/__paperboat/hubs")).json()) as ServedHub[];
    return Array.isArray(list) ? list.map(toHub) : [];
  } catch {
    return [];
  }
}

/** The rows by root and path, as last listed: what a picked .pst is. */
const listed = new Map<string, HubEntry>();
export const listedAt = (r: Root, path: string) => listed.get(`${key(r)}:${path}`);
export const listHub = async (r: Root): Promise<HubEntry[]> => {
  const rows = toEntries(await (await ask(`/__paperboat/hub/files${q(r)}`)).json());
  // A listing replaces the old view of this root. In particular, an export can replace a .pst at
  // the same path or remove it while this page stays open; retaining absent rows makes a later
  // `listedAt` look authoritative when it is not.
  const prefix = `${key(r)}:`;
  for (const k of listed.keys()) if (k.startsWith(prefix)) listed.delete(k);
  for (const row of rows) listed.set(`${key(r)}:${row.path}`, row);
  return rows;
};
export const readPreview = (r: Root, path: string, signal: AbortSignal) =>
  ask(`/__paperboat/hub/preview${q(r, path)}`, { signal, headers: { "X-Paperboat-Page": "1" } });
export const readFlow = async (r: Root, path: string): Promise<StationFlow | StationFlow0> =>
  parseFlow(await (await ask(`/__paperboat/hub/file${q(r, path)}`)).text());
/** The subsystem files (#235) that the links in a flow are read from (pssLinks.ts), by the route that takes a flow: one's
 *  text, and every .pss in the hub or folder. */
export const pssFiles = (r: Root) => ({
  read: async (path: string) => (await ask(`/__paperboat/hub/file${q(r, path)}`)).text(),
  list: async () => (await listHub(r)).map((e) => e.path).filter((p) => p.endsWith(".pss")),
});
export const writePss = async (r: Root, path: string, file: SubsystemFile, replace: boolean) =>
  writeFlowText(r, path, JSON.stringify(file, null, 2), replace);
/** The server's answer to a flow or subsystem written without `replace` over one that is there: nothing was written. */
export const FLOW_EXISTS = "simplicial.msg.flow-exists";
/** Write a flow's text as it is, to `path` in a hub or folder (Import a flow…): the route Save writes by, whose body is
 *  the file; the same for the desktop and a guest, as far as the server lets the guest write there. */
export const writeFlowText = async (r: Root, path: string, text: string, replace: boolean) =>
  void (await ask(`/__paperboat/hub/file${q(r, path)}${replace ? "" : "&create=1"}`, { ...page(), body: text }));
/** Live requests use the same page and server identity checks as Save. */
export async function askLive(
  hub: string,
  path: string,
  body: Record<string, unknown>,
  keepalive = false,
  signal?: AbortSignal,
) {
  const r = await served(`/__paperboat/hub/live${q({ hub }, path)}`, {
    ...page(body),
    keepalive,
    signal: AbortSignal.any([AbortSignal.timeout(10000), ...(signal ? [signal] : [])]),
  });
  return {
    status: r.status,
    server: r.headers.get(SERVER_HEADER),
    body: r.headers.get("content-type")?.includes("application/json")
      ? await r.json()
      : { why: (await refusal(r)).message },
  };
}

/** Hub-wide presence heartbeat / leave (#632). */
export async function postPresence(
  hub: string,
  body: { window: string; flow?: string | null; action?: "heartbeat" | "leave" | "disconnect" },
  keepalive = false,
): Promise<PresenceResponse | null> {
  const r = await served(`/__paperboat/hub/presence${q({ hub })}`, {
    ...page(body),
    keepalive,
  });
  if (!r.ok) return null;
  const data = (await r.json()) as Partial<PresenceResponse>;
  return data && data.self && Array.isArray(data.participants) ? (data as PresenceResponse) : null;
}
// A lost response can mean a successful replacement. Only an explicit
// refusal from the writer lets us keep trusting the previous baseline.
export class UnconfirmedWrite extends Error {}

/** Writes `flow` to `path`. `before`: that file as this window has it, and only over that. What another program wrote
 *  there since stays, and Save is refused (simplicial.msg.flow-changed). */
export async function writeFlow(
  r: Root,
  path: string,
  flow: StationFlow,
  before?: StationFlow | StationFlow0,
  createOnly = false,
) {
  const text = JSON.stringify(flow, null, 2);
  const url = `/__paperboat/hub/file${q(r, path)}${createOnly ? "&create=1" : ""}`;
  const request = before ? served(`${url}&compare=1`, page({ before, text })) : served(url, { ...page(), body: text });
  const response = await request.catch(() => {
    throw new UnconfirmedWrite("The server did not confirm the save. Check the file before retrying.");
  });
  if (!response.ok) {
    if (response.status < 500 || response.headers.has("x-paperboat-msg")) throw await refusal(response);
    throw new UnconfirmedWrite(`The server did not confirm the save (HTTP ${response.status}).`);
  }
}
/** Why Files' Delete or a Restore was refused, as the kit's undo reads it: not allowed, gone, in the way, not in the trash. */
const REASONS: Record<number, FileOpReason> = { 403: "refused", 404: "missing", 409: "taken", 410: "trash-gone" };
async function askTrash(r: Root, step: string, body?: object) {
  const answer = await served(`/__paperboat/hub/trash${step}${q(r)}`, body && page(body));
  if (!answer.ok) throw Object.assign(await refusal(answer), { reason: REASONS[answer.status] });
  return answer.json();
}
/** What is in the trash, newest first, and how long it keeps things in ms (null: until it is emptied). */
export type TrashList = { list: TrashItem[]; keep: number | null };
/** Files' Delete and the Trash (simplicial#604, engine/core/src/web/trash_routes.cpp), in the open hub or folder. */
export const trashIn = (r: Root) => ({
  list: (): Promise<TrashList> => askTrash(r, ""),
  put: (path: string, expect?: Stamp): Promise<{ id: string; path: string; changed: boolean }> =>
    askTrash(r, "", { path, expect }),
  /** Back to `to`, else where it was; beside a file that took its name. */
  restore: (id: string, to?: string): Promise<{ path: string; expect: Stamp }> => askTrash(r, "/restore", { id, to }),
  purge: (id: string): Promise<unknown> => askTrash(r, "/delete", { id }),
  empty: (): Promise<unknown> => askTrash(r, "/empty", {}),
});
/** Screenshot and annotate's Save (the kit's): an image or the scene into screenshots/, by the route a flow is
 *  written by (hub_routes.cpp takes only screenshots/<name>.webp, .png or .scene.toml there). */
export const writeShot = async (r: Root, path: string, data: Blob) =>
  void (await ask(`/__paperboat/hub/file${q(r, path)}`, {
    method: "POST",
    headers: { "X-Paperboat-Page": "1" },
    body: data,
  }));
/** Save results… (simplicial#466): a run's results, as they were kept, written into the hub or folder this window shows,
 *  which must be the one its server has open: the service writes there and nowhere else. */
export async function saveResults(r: Root, run: KeptRun, choice: ResultsChoice, replace: boolean) {
  if (!GUEST && !sameRoot(rootOf((await getWorkspace()).workspace), r))
    throw new Error(say("simplicial.msg.not-this-folder").title);
  await writeResults(resultsService, run, choice, replace);
}
/** The apps, their installation status and the types each opens (`paperboat app list`, apps.toml `opens`); none without the CLI. */
export async function listApps(): Promise<AppEntry[]> {
  try {
    const list = (await (await ask("/__paperboat/hub/apps")).json()) as (AppEntry & { installed?: unknown })[];
    return Array.isArray(list) ? list : [];
  } catch {
    return [];
  }
}
/** What runs now (`paperboat session list`), for Switch app…; none without the CLI. */
export const listSessions = async (): Promise<AppSession[]> => {
  if (GUEST) return [];
  try {
    const list = await (await ask("/__paperboat/hub/sessions")).json();
    return Array.isArray(list) ? list : [];
  } catch {
    return [];
  }
};
/** Another app's page on this hub or folder, at `path` in it (`paperboat app open <app> <root> --no-open`). */
export const openInApp = async (r: Root, app: string, path: string): Promise<{ url: string }> =>
  (await ask(`/__paperboat/hub/open${q(r, path)}&app=${encodeURIComponent(app)}`, page())).json();
/** Another app's page on the folder or hub this window has open, else on its Start page. */
export const openApp = async (app: string): Promise<{ url: string }> =>
  (await ask(`/__paperboat/app/open?app=${encodeURIComponent(app)}`, page())).json();
/** Manage runtimes…: the CLI opens the Paperboat Launcher on its Runtimes page. */
export const manageRuntimes = async () => void (await ask("/__paperboat/launcher", page()));
/** Find in Packages… (a need no index has): the Launcher on its Packages page. */
export const openPackages = async () => void (await ask("/__paperboat/launcher?page=packages", page()));
/** The Launcher on its Apps page, where an app is installed. */
export const openApps = async () => void (await ask("/__paperboat/launcher?page=apps", page()));
/** What a file needs, as `paperboat package check` answers (paperboat#259): a row per need. `{ refused }` with the CLI's
 *  words when it ran and refused the list (one range it can't read refuses them all, simplicial#330): the page then
 *  says so on every row. Null when it can't be asked (the page has no server of its own), and the page says nothing. */
export async function checkNeeds(needs: Need[]): Promise<NeedCheck[] | { refused: string } | null> {
  try {
    const r = await served("/__paperboat/package/check", page(needs));
    if (r.status === 502) return { refused: (await r.text()).trim() || "paperboat package check failed" };
    if (!r.ok) return null;
    const rows = (await r.json()) as NeedCheck[];
    return Array.isArray(rows) ? rows : null;
  } catch {
    return null;
  }
}
/** Install the version offered (`paperboat package install <package>@<version>`); with none known (""), the one its dry
 *  run names. It goes on in the page server's background (a build can take minutes): this waits on it, giving `onLine`
 *  the CLI's latest line as it changes; a refusal throws the CLI's words. With `reopen`, passes `--reopen` so Paperboat
 *  closes this app, updates it with the package, and opens again where it was. */
export async function installPackage(
  name: string,
  version: string,
  onLine?: (line: string) => void,
  opts?: { reopen?: boolean },
): Promise<void> {
  version ||= offeredVersion(await packagePlan(name)) ?? "";
  const query = new URLSearchParams({ package: name, version, ...(opts?.reopen ? { reopen: "1" } : {}) });
  const { id } = (await (await ask(`/__paperboat/package/install?${query}`, page())).json()) as { id: number };
  await waitInstall(id, name, onLine);
}
async function waitInstall(id: number, name: string, onLine?: (line: string) => void): Promise<number | undefined> {
  let said = "";
  for (;;) {
    const j = (await (await ask(`/__paperboat/package/install?id=${id}`)).json()) as {
      state: string;
      line: string;
      error: string;
      installed?: number;
    };
    if (j.line && j.line !== said && j.state === "working") onLine?.((said = j.line));
    if (j.state === "done") return typeof j.installed === "number" ? j.installed : undefined; // a made package's: what it put in
    if (j.state === "failed") throw new Error(j.error.trim() || `${name} can't be installed`);
    await new Promise((r) => setTimeout(r, 500));
  }
}
type Made = Dry & { hub?: string | null; unpackaged?: { kind: string; name: string; why: string }[] };
/** Make a package from these… (paperboat#259, #282): `paperboat package make` on files of the folder or hub the page
 *  works in (paths in it). A dry run says what it would do; the make goes into the hub's packages/ when the page works in
 *  a hub, else into `to`. The server reads the toolkits its .pss files name and has the package say it needs them; the
 *  answer's `needs` are those, `unpackaged` those that are in no package. A refusal throws the CLI's words. */
export async function makePackage(body: {
  name: string;
  files: string[];
  dry?: boolean;
  to?: string;
  license?: string;
}): Promise<Made> {
  return (await (await ask("/__paperboat/package/make", page(body))).json()) as Made;
}
/** Install it for me now: `package install --from` the made folder, in the background as any install. */
export async function installMade(folder: string, onLine?: (line: string) => void): Promise<number | undefined> {
  const { id } = (await (
    await ask(`/__paperboat/package/install?${new URLSearchParams({ from: folder })}`, page())
  ).json()) as { id: number };
  return waitInstall(id, folder.slice(folder.lastIndexOf("/") + 1), onLine); // what it put in: the made toast says it
}
/** Save as .pbpkg…: `package pack` the made folder into `to`; the CLI's line ("packed …"). A shared hub's guest is told
 *  the file too: it goes to the hub's top under the next free name. */
export const packPackage = async (folder: string, to: string): Promise<string | { line: string; file: string }> => {
  const r = await ask("/__paperboat/package/pack", page({ folder, to }));
  return GUEST ? r.json() : (await r.text()).trim();
};
/** Rows with a .pss each, read as a .pss is: one this page can't open is left out; none when the page has no server of
 *  its own. */
async function pssRows<T extends { pss: SubsystemFile }>(url: string): Promise<T[]> {
  try {
    const rows = (await (await ask(url)).json()) as T[];
    return (Array.isArray(rows) ? rows : []).flatMap((r) => {
      try {
        return [{ ...r, pss: parsePss(JSON.stringify(r.pss)) }];
      } catch {
        return [];
      }
    });
  } catch {
    return [];
  }
}
/** The block library's Subsystems shelf: the .pss files packages installed (paperboat#259, #282). A guest has none: they
 *  are the host's. */
export const listSubsystems = async (): Promise<ShelfPss[]> =>
  GUEST ? [] : pssRows<ShelfPss>("/__paperboat/subsystems");
/** And the .pss files of the hub or folder `r` (#243). */
export const hubSubsystems = (r: Root) => pssRows<HubPss>(`/__paperboat/hub/subsystems${q(r)}`);
/** Paperboat's list (`paperboat list`): everything the manifests offer, installed or not. A guest's is what the share
 *  tells them of the host's. An older Paperboat has none: refused, and the search does without it. */
export const paperboatList = async (): Promise<unknown> =>
  GUEST ? hubPage.list() : (await ask("/__paperboat/list")).json();

/** Paperboat's examples for Simplicial (`paperboat example list`, paperboat#72): Ctrl+K's Open example: <name>. None
 *  without Paperboat, or when the page has no server of its own. */
export async function listExamples(): Promise<Example[]> {
  try {
    const list = (await (await ask("/__paperboat/examples")).json()) as Example[];
    return Array.isArray(list) ? list : [];
  } catch {
    return [];
  }
}
/** Open example: the CLI opens it where it is, in a new window; its banner copies it to `to` (this page's folder).
 *  One of a package you don't have (paperboat#296): it throws the CLI's words with `install` ({package, version,
 *  command}), which the kit's installOffer reads. One that needs an app you don't have or a newer version of one
 *  throws with `needs_app`, which the kit's appOffer reads. */
export async function openExample(id: string, to?: string): Promise<void> {
  const r = await served(`/__paperboat/example/open?${new URLSearchParams({ id, ...(to ? { to } : {}) })}`, page());
  if (r.status === 409) {
    const j = (await r.json()) as { error?: string; install?: unknown; needs_app?: unknown };
    throw Object.assign(new Error(j.error ?? `${id} is in a package you don't have`), {
      ...(j.install !== undefined ? { install: j.install } : {}),
      ...(j.needs_app !== undefined ? { needs_app: j.needs_app } : {}),
    });
  }
  if (!r.ok) throw await refusal(r);
}
/** What installing an example's or flow's package would add (`paperboat package install <name>[@<version>] --dry-run`),
 *  for the offer. With `reopen`, asks for `--reopen` so `ends` lists what would stop. */
export const packagePlan = async (name: string, version?: string, opts?: { reopen?: boolean }): Promise<unknown> =>
  (
    await ask(
      `/__paperboat/package/plan?${new URLSearchParams({
        package: name,
        ...(version ? { version } : {}),
        ...(opts?.reopen ? { reopen: "1" } : {}),
      })}`,
      page(),
    )
  ).json();
/** Dry run of updating or installing an app while it is open (`paperboat app update|install <app> --reopen --dry-run`):
 *  lists what would end and not come back (`ends`). */
export const planAppReopen = async (action: "install" | "update", app: string): Promise<unknown> =>
  (await ask(`/__paperboat/app/reopen?${new URLSearchParams({ action, app, dry: "1" })}`, page())).json();
/** Update or install an app while it is open and open the example afterwards (`--reopen --example`). */
export const runAppReopen = async (action: "install" | "update", app: string, example: string): Promise<unknown> =>
  (await ask(`/__paperboat/app/reopen?${new URLSearchParams({ action, app, example })}`, page())).json();
/** The example banner's Copy (paperboat#75): `paperboat example copy <id> --to <to> --open`; the copy's path. Without
 *  `to`, a shared hub's: into a new folder of that hub, its path there. */
export const copyExample = async (id: string, to?: string): Promise<string> =>
  (
    (await (
      await ask(`/__paperboat/example/copy?${new URLSearchParams({ id, ...(to ? { to } : {}) })}`, page())
    ).json()) as {
      path: string;
    }
  ).path;

// ---- The workspace, switched at runtime, and the shared store ----

/**
 * What the page's server works in now, and the home folder (shown as ~). `example`: an example's folder, read-only
 * (paperboat#75): its id (PAPERBOAT_EXAMPLE, or the platform's list; "" when only its place says so) and name.
 */
export type Served = {
  workspace: (Workspace & { example?: { id: string; name: string } }) | null;
  home?: string;
  path?: string;
};
export const getWorkspace = async (): Promise<Served> => (await ask("/__paperboat/workspace")).json();
/** Work in a folder (or the hub that holds it), a hub, the folder or hub of a file (`path`: the file's in it), or nothing.
 *  `stay`: the folder or hub that is open stays (`path`: only for a file in it). */
export const setWorkspace = async (
  to: { folder: string } | { hub: string } | { file: string; stay?: true } | Record<string, never>,
): Promise<Served> => (await ask("/__paperboat/workspace", page(to))).json();
/** The recent list every app shares; in a shared hub, that hub's files, by their paths in it. */
export const getRecent = async (): Promise<RecentStore> => (await ask("/__paperboat/recent")).json();
export const clearRecent = async (): Promise<RecentStore> =>
  GUEST ? { version: 1, recent: [] } : (await ask("/__paperboat/recent", page({ clear: true }))).json();
/** settings.json (every app's settings, the kit's schema): read, a patch written by `paperboat settings set` (its lock),
 *  and live: the server sends the file over a socket, when it opens and at each change. */
export const settingsIO: SettingsIO = GUEST
  ? browserSettingsIO() // a guest's own, kept in their browser: the file is the host's
  : {
      get: async () => (await ask("/__paperboat/settings")).json(),
      put: async (patch) => (await ask("/__paperboat/settings", page(patch))).json(),
      // the page going (a morph, a close): what is picked and not yet written, in a request that outlives the page
      flush: (patch) => void served("/__paperboat/settings", { ...page(patch), keepalive: true }).catch(() => {}),
      // over a socket: a request held until the next change would be one of the six a browser keeps open to this address
      watch: (on) => {
        const events = eventSocket(appUrl("/__paperboat/settings/events"));
        events.onmessage = ({ data }) => on(JSON.parse(data));
        return () => events.close();
      },
    };

// ---- A flow's station (station/find, station/start): plans/2026-11-26_12-55_psf_pst_rework.md ----

/** Where a station was found: by the flow's path, in the hub, installed, running; `path` is in the hub for the first two. */
export type Place = {
  where: "path" | "workspace" | "installed" | "running";
  path: string;
  name: string;
  version?: string;
  sha256?: string;
  port?: number;
  ws?: string;
};
export type Finding =
  | { found: Place }
  | { missing: { name: string; version?: string }; looked: { where: Place["where"]; at?: string }[] };
/** What to find or start: a flow (or a .pst, a station folder) in a hub or folder, or a station by name. */
export type Which = { hub?: string; folder?: string; path?: string; name?: string; version?: string };

const params = (w: Which) => `?${new URLSearchParams(Object.entries(w).filter((e): e is [string, string] => !!e[1]))}`;

/** The station a flow (or a name) resolves to. */
export const findStation = async (w: Which): Promise<Finding> =>
  GUEST ? { missing: { name: w.name ?? "" }, looked: [] } : (await ask(`/__paperboat/station/find${params(w)}`)).json();
/** The station that runs on `port`, where it is in `root`, looked for as the one of a flow (`path`) or by its name; null
 *  when it isn't there. A new file, looked for by name, is on the window's `own` package or folder while one of its name
 *  is listed where it was found, whatever else has that name and whatever is there now (exported again, say). Else the
 *  server answers the newest copy in the hub, which may be another one: then the others are asked for by their paths
 *  (#657). */
export async function stationIn(
  root: Root,
  which: { path: string } | { name: string; version?: string },
  port: number,
  own?: (Place & { at?: Root }) | null,
): Promise<Place | null> {
  if ("name" in which && own?.port === port && sameRoot(own.at, root)) {
    if ((await listHub(root)).some((row) => row.path === own.path && row.station?.name === own.name)) return own;
  }
  const place = (f: Finding) => ("found" in f ? f.found : null);
  const here = (p: Place | null) =>
    p && (p.where === "path" || p.where === "workspace") && p.port === port ? p : null;
  const first = place(await findStation({ ...root, ...which }));
  if (here(first) || first?.where !== "workspace") return here(first);
  for (const row of await listHub(root)) {
    // a flow's row has the station it names, any other row the station it is
    if (row.station?.name !== first.name || row.path.endsWith(".psf") || row.path === first.path) continue;
    const other = here(place(await findStation({ ...root, path: row.path })));
    if (other) return other;
  }
  return null;
}
/** Start a station (a .pst or folder in a hub, or an installed one by name): its port, once it is on its way.
 *  `asked`: the person pressed Run or a button that says so; without it, one written in code may wait for them. */
export const startStation = async (
  w: Which,
  expectedSha256?: string,
  asked = false,
): Promise<StartedStation | Waiting> => {
  let url = `/__paperboat/station/start${params(w)}`;
  // a .pst of a hub or folder, and nothing else asked for
  const root: Root | undefined = w.hub ? { hub: w.hub } : w.folder ? { folder: w.folder } : undefined;
  const pst =
    w.path?.endsWith(".pst") && Object.keys(w).every((key) => key === "hub" || key === "folder" || key === "path")
      ? w.path
      : undefined;
  if (GUEST || (root && pst)) {
    if (!root || !pst || (GUEST && !root.hub))
      throw new Error("Choose a visible .pst package from Files or Open .pst.");
    const entry = (await listHub(root)).find((row) => row.kind === "file" && row.path === pst);
    const digest = entry?.station?.sha256;
    if (!entry?.station?.name || !digest || !/^[a-f\d]{64}$/i.test(digest))
      throw new Error(
        "This .pst has no readable station metadata in the hub. Refresh Files and choose a package again.",
      );
    if (
      expectedSha256 !== undefined &&
      (!/^[a-f\d]{64}$/i.test(expectedSha256) || expectedSha256.toLowerCase() !== digest.toLowerCase())
    )
      throw new Error(
        "That station package changed while it was opening. Choose it again to open the current package.",
      );
    url =
      root.folder === undefined
        ? sharedStationStartUrl(root.hub, pst, digest)
        : `/__paperboat/station/start?${new URLSearchParams({ folder: root.folder, path: pst, sha256: digest })}`;
  }
  if (asked && !GUEST) url += "&asked=1";
  const answer = await served(url, page());
  // a guest's start goes to the share, which runs a station as WebAssembly only and answers any other with a bare 422
  if (GUEST && answer.status === 422)
    throw new Error(
      "Guests can start only a C++ station packed with WebAssembly. Only the host can run this one, on their computer.",
    );
  if (!answer.ok) throw await refusal(answer);
  const started = (await answer.json()) as unknown;
  return parseStartedStation(started, GUEST);
};
/** What the start of the station on `port` wrote (its build). */
export const stationLog = async (port: number): Promise<string> => {
  if (GUEST && !(await runningStations())?.some((station) => station.port === port))
    throw new Error("That station is not available to this hub.");
  return (await ask(`/__paperboat/station/log?port=${port}`)).text();
};
/** Install the toolkits the start on `port` failed for, then start it again there (the wait screen's Install). */
export const installMissing = async (port: number): Promise<void> => {
  if (GUEST) throw new Error("Only the host can install toolkits.");
  await ask(`/__paperboat/station/install?port=${port}`, page());
};
/** What the wait screen polls: each station starting or running. */
export type Status = {
  name: string;
  state: "building" | "starting" | "installing" | "failed" | "running";
  stage?: string;
  /** "starting" only: the seconds it has been at this stage. */
  stage_elapsed?: number;
  port: number;
  error?: string;
  /** "failed" only because nobody asked for the start: the station waits for a person. */
  waits?: boolean;
  /** Failed for these optional toolkits, not installed: the wait screen offers to install them. */
  missing?: string[];
  /** "failed" because another program had the port by the time the station wanted it: it is started again. */
  port_taken?: boolean;
};
/** A running station. Shared guests get only active hub stations and the scratchpad, with package identities;
 *  desktop keeps the existing local list. */
export type Running = { engine: string; port: number; path?: string; version?: string; sha256?: string };
export async function runningStations(): Promise<Running[] | null> {
  try {
    const list = (await (await ask("/__paperboat/stations")).json()) as unknown;
    if (!Array.isArray(list)) return null;
    const stations = list.flatMap((item): Running[] => {
      if (
        !item ||
        typeof item !== "object" ||
        typeof item.engine !== "string" ||
        !Number.isInteger(item.port) ||
        item.port < 1 ||
        item.port > 65535 ||
        (item.path !== undefined && typeof item.path !== "string") ||
        (item.version !== undefined && typeof item.version !== "string") ||
        (item.sha256 !== undefined && typeof item.sha256 !== "string")
      )
        return [];
      // a station is on record by its port: one that says no name of its own goes by the list's
      const engine = item.engine || (typeof item.name === "string" ? item.name : "");
      const scratchpad = engine === "scratchpad" && item.path === undefined;
      if (
        GUEST &&
        !scratchpad &&
        (typeof item.path !== "string" ||
          !item.path.endsWith(".pst") ||
          item.path.startsWith("/") ||
          item.path.includes("\\") ||
          /(^|\/)\.\.(\/|$)/.test(item.path) ||
          typeof item.sha256 !== "string" ||
          !/^[a-f\d]{64}$/i.test(item.sha256))
      )
        return [];
      return [
        {
          engine,
          port: item.port,
          ...(item.path !== undefined ? { path: item.path } : {}),
          ...(item.version !== undefined ? { version: item.version } : {}),
          ...(item.sha256 !== undefined ? { sha256: item.sha256 } : {}),
        },
      ];
    });
    const counts = new Map<number, number>();
    for (const station of stations) counts.set(station.port, (counts.get(station.port) ?? 0) + 1);
    return stations.filter((station) => counts.get(station.port) === 1);
  } catch {
    return null;
  }
}
export const stationStatus = async (): Promise<Status[]> =>
  GUEST ? [] : (((await (await ask("/__paperboat/status")).json()) as { stations?: Status[] }).stations ?? []);
