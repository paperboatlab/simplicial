// What a .pss needs (paperboat#259, P7, #282): its `toolkits` (#237 records them on save) asked of `paperboat package
// check` through the page server (hubs.ts checkNeeds; the CLI holds the one version rule), and the kit's NeedsNotice
// rows from the answer. Simplicial adds what only it knows: the file's blocks each toolkit brings and this station
// hasn't, which stay lost blocks until the install. Pure; fileNeeds.tsx holds the notice and runs the installs.
import { firstLine } from "@paperboatlab/ui";
import { needMet, type NeedCheck, type NeedRow } from "@paperboatlab/ui/packages";
import type { BlockDef, SubsystemFile, ToolkitStatus } from "./protocol.ts";

export type Need = { kind: string; name: string; range: string };

/** The needs `package check --needs` takes: each toolkit at the range the file was saved with ("" when it has none). */
export const pssNeeds = (f: Pick<SubsystemFile, "toolkits">): Need[] =>
  (f.toolkits ?? []).map((t) => ({ kind: "toolkit", name: t.name, range: t.version ?? "" }));

/** The check's rows, each with what it is under its name: "toolkit · its blocks lqr, kalman" (the file's blocks this
 *  station hasn't that the toolkit's registry entry lists), else just its kind. */
export function needRows(
  checks: NeedCheck[],
  f: SubsystemFile,
  toolkits: ToolkitStatus[],
  blocks: BlockDef[],
): NeedRow[] {
  const lost = [...new Set(f.flow.nodes.map((n) => n.type))].filter((t) => !blocks.some((b) => b.type === t));
  return checks.map((c) => {
    const brings = lost.filter((t) => toolkits.find((x) => x.name === c.name)?.blocks?.includes(t));
    return {
      ...c,
      sub: brings.length ? `${c.kind} · its block${brings.length > 1 ? "s" : ""} ${brings.join(", ")}` : c.kind,
    };
  });
}

/** A shared hub's guest's rows (paperboat#1254): the toolkits the file asks for that the station hasn't installed, by the
 *  station's own list. A guest may not ask the host's Paperboat, and the station tells them of every toolkit a hub file
 *  asks for (session.cpp guests_toolkits). None before the list is here; an older version is the host's to judge. */
export function guestRows(f: SubsystemFile, toolkits: ToolkitStatus[], blocks: BlockDef[]): NeedRow[] {
  if (!toolkits.length) return [];
  const missing = pssNeeds(f)
    .filter((n) => !toolkits.some((t) => t.installed && t.name === n.name))
    // `install`: what the host would put in. The notice says the host has to, and draws no key for a guest
    .map(
      (n): NeedCheck => ({
        ...n,
        state: "missing",
        have: null,
        from: null,
        install: { package: n.name, version: "", update: false },
      }),
    );
  return needRows(missing, f, toolkits, blocks);
}

const unmet = (rows: NeedCheck[]) => rows.filter((r) => !needMet(r));

/** "lift-control.pss needs 2 packages.", or the one by name: "lift-control.pss needs control." */
export function needsTitle(file: string, rows: NeedCheck[]): string {
  const left = unmet(rows);
  return `${file} needs ${left.length === 1 ? left[0].name : `${left.length} packages`}.`;
}

/** What happens meanwhile: the blocks stay lost, and an install restarts the station. */
export const needsText = (rows: NeedCheck[]) =>
  unmet(rows).length === 1
    ? "Its blocks stay as lost blocks until it is installed; installing restarts the station to load them."
    : "Their blocks stay as lost blocks until they are installed; installing restarts the station to load them.";

/** The check refused the whole list (simplicial#330: one range it can't read, `^0.1`, refuses them all): a row per need,
 *  each failed with the CLI's words ("couldn't be checked · meshop: '^0.1' isn't a range Paperboat reads"), nothing
 *  offered, and all it said under Details. Never no notice at all. */
export function refusedRows(needs: Need[], why: string): NeedRow[] {
  const said = firstLine(why) || "paperboat package check failed";
  return needs.map((n) => ({
    kind: n.kind,
    name: n.name,
    range: n.range,
    state: "unknown",
    have: null,
    from: null,
    install: null,
    work: { state: "failed", text: `couldn't be checked · ${said}`, why },
  }));
}

/** What a refused check means meanwhile. */
export const refusedText = (rows: NeedCheck[]) =>
  `Paperboat couldn't check ${rows.length === 1 ? "it" : "them"}, so nothing is offered; ${rows.length === 1 ? "its" : "their"} blocks stay as lost blocks until ${rows.length === 1 ? "it is" : "they are"} installed.`;
