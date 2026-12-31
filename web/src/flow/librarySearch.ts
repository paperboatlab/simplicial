// The block library's lookups (BlockLibrary.tsx), pure: the palette groups in their order, a block's kind in
// words, a search over names first, then descriptions, ports, params and their package's words, and the toolkits on
// their shelves, under their package's label; and on the Subsystems shelf the .pss files of the open hub or folder
// (#243), a card each by its path (lib/tank), and those packages installed (paperboat#259, P7, #282), a card each under
// the package's name (mytools/tank).
import { type ListRow, rank } from "@paperboatlab/ui";
import type { ReactNode } from "react";
import { typeOf } from "../blockAfterInstall.ts";
import type { BlockDef, SubsystemFile, ToolkitStatus } from "../protocol.ts";
import { hasStepPorts, inForm } from "./flowModel.ts";

/** The order the library prefers for groups it knows; any other group follows by name. Only an order: which packages are
 *  built in, the station says (its built-in toolkit's `packages`); these only when it names none. */
const ORDER = ["base", "signal", "continuous", "discrete", "math", "board", "step", "string", "group", "list"];

export const groupOf = (b: BlockDef) => b.group ?? "other";
/** The groups that are built-in packages: those the station names, or, from a station before #195, the preferred
 *  order's. */
export const builtInGroups = (toolkits: ToolkitStatus[]) =>
  new Set(toolkits.find((t) => t.builtin && t.packages)?.packages ?? ORDER);
/** Which entry of the library's list a card is under (LibraryToolkit.key). */
export const shelfOf = (x: BlockDef | SubsystemCard) => ("package" in x ? `subsystems:${x.package}` : groupOf(x));

export function groupsOf(blocks: BlockDef[]): string[] {
  const rank = (g: string) => (ORDER.includes(g) ? ORDER.indexOf(g) : ORDER.length);
  return [...new Set(blocks.map(groupOf))].sort((a, b) => rank(a) - rank(b) || a.localeCompare(b));
}

/** What the card's tag says: a step block is "step", else the station's kind. */
export const kindWord = (b: BlockDef) => (hasStepPorts(b) ? "step" : b.kind);

/** What Paperboat's list (`paperboat list`) calls the package a toolkit comes from, and the words a package's
 *  description gives it and its blocks to be found by (the library's search, quick add and Ctrl K). A built-in group
 *  stays as it is. */
export function packageNames(rows: readonly ListRow[], toolkits: ToolkitStatus[]) {
  const builtIn = builtInGroups(toolkits);
  const packages = new Map(rows.filter((r) => r.kind === "package").map((r) => [r.id.slice("package:".length), r]));
  const listed = new Map(rows.filter((r) => r.kind === "block" && r.installed).map((r) => [typeOf(r), r]));
  return {
    /** A toolkit's name as a person reads it: its package's label, else the group's. */
    label: (group: string) => (builtIn.has(group) ? group : (packages.get(group)?.label ?? group)),
    /** What else a block is found by: the description's words for it, then its package's name and words. */
    words: (b: Pick<BlockDef, "type" | "group">): string[] => {
      const group = b.group ?? "other";
      if (builtIn.has(group)) return [];
      const row = listed.get(b.type);
      const name = row?.package ?? group;
      const of = packages.get(name);
      return [...new Set([...(row?.alias ?? []), of?.label ?? name, ...(of?.alias ?? [])])];
    },
  };
}
export type PackageNames = ReturnType<typeof packageNames>;

/** Best matches first (the kit's rank): the name, then names that start with the query, then names with its words, then
 *  the rest (description, group, kind, ports and params, and `words`: packageNames'). */
export function findBlocks(blocks: BlockDef[], query: string, words: (b: BlockDef) => string[] = () => []): BlockDef[] {
  return rank(blocks, query, (b) => [
    `${b.label} ${b.type}`,
    [
      b.description,
      b.group,
      kindWord(b),
      ...b.inputs.map((p) => p.id),
      ...b.outputs.map((p) => p.id),
      ...inForm(b, {}).params.map((p) => p.id),
      ...words(b),
    ].filter((x): x is string => !!x),
  ]);
}

/** The library's shelves, in order: the headings of its toolkit list. The User toolkit is kept a place for the blocks a
 *  person imports (simplicial#82); nothing lands there yet. */
export const SHELVES = [
  "Built in",
  "This station",
  "Installed",
  "User toolkit",
  "Subsystems",
  "Not installed",
] as const;
export type Shelf = (typeof SHELVES)[number];

/** A toolkit in the library's list (the kit's Toolkit): a palette group the station offers, an optional toolkit not
 *  installed, or a package's subsystems. `count` is how many of its blocks the station offers. `key` tells it apart: a
 *  package may bring a toolkit and subsystems under one name. */
export type LibraryToolkit = {
  key: string;
  name: string;
  kind: string;
  installed: boolean;
  group: Shelf;
  count: number;
  description?: string;
  repo?: string;
  version?: string;
  blocks?: string[];
  /** Its own icon in place of the kit's mark (the kit's Toolkit.art): none yet. For the User toolkit (#82) and a toolkit
   *  that ships an icon (its toolkit.toml), once the station says so. */
  art?: ReactNode;
};

/** Every palette group as a toolkit on its shelf: the built-in packages, the station's own blocks, the optional toolkits
 *  installed; then the optional toolkits not installed. In the shelves' order, each shelf in groupsOf's. */
export function libraryToolkits(
  blocks: BlockDef[],
  toolkits: ToolkitStatus[],
  subsystems: SubsystemCard[] = [],
  label: (group: string) => string = (group) => group,
): LibraryToolkit[] {
  const optional = new Map(toolkits.filter((t) => !t.builtin).map((t) => [t.name, t]));
  const builtIn = builtInGroups(toolkits);
  const known = (v?: string) => (v && v !== "unknown" ? v : undefined);
  const offered = groupsOf(blocks).map((g): LibraryToolkit => {
    const count = blocks.filter((b) => groupOf(b) === g).length;
    const t = optional.get(g);
    if (builtIn.has(g)) return { key: g, name: g, kind: "built in", installed: true, group: "Built in", count };
    if (t)
      return {
        key: g,
        name: label(g),
        kind: "optional",
        installed: true,
        group: "Installed",
        count,
        description: t.description,
        repo: t.repo,
        version: known(t.version),
      };
    return { key: g, name: label(g), kind: "this station", installed: true, group: "This station", count };
  });
  const absent = [...optional.values()]
    .filter((t) => !t.installed && !offered.some((o) => o.key === t.name))
    .map(
      (t): LibraryToolkit => ({
        key: t.name,
        name: label(t.name),
        kind: "optional",
        installed: false,
        group: "Not installed",
        count: 0,
        description: t.description,
        repo: t.repo,
        version: t.default ?? t.versions?.[0],
        blocks: t.blocks,
      }),
    );
  const packages = [...new Map(subsystems.map((c) => [shelfOf(c), c.package]))].map(
    ([key, name]): LibraryToolkit => ({
      key,
      name,
      kind: "subsystems",
      installed: true,
      group: "Subsystems",
      count: subsystems.filter((c) => c.package === name).length,
    }),
  );
  return [...offered, ...packages, ...absent]
    .map((t, i) => [t, i] as const)
    .sort(([a, i], [b, j]) => SHELVES.indexOf(a.group) - SHELVES.indexOf(b.group) || i - j)
    .map(([t]) => t);
}

/** A .pss a package installed, as the page server gives it (/__paperboat/subsystems: the `subsystem-library` add-on's
 *  files, $PAPERBOAT_HOME/subsystems/<package>/). */
export type ShelfPss = { package: string; file: string; pss: SubsystemFile };
/** A .pss of the open hub or folder (/__paperboat/hub/subsystems, #243), `path` in it. */
export type HubPss = { path: string; pss: SubsystemFile };

/** One on the Subsystems shelf: `id` is what it is called, never a block's type: its name under the package's
 *  (mytools/tank), or its path in the hub or folder (lib/tank). `package` is its row on the shelf. */
export type SubsystemCard = {
  id: string;
  package: string;
  /** A file of the open hub or folder: where it is there; it is placed as a link to it. A package's is copied. */
  path?: string;
  label: string;
  note?: string;
  ports: string;
  /** The toolkits it needs, when it needs any: "control ^0.3.1". */
  needs?: string;
  pss: SubsystemFile;
};

/** Its In or Out blocks: those at its top, not a nested group's. */
function portsOf(f: SubsystemFile, type: string) {
  const nested = new Set((f.flow.groups ?? []).flatMap((g) => g.nodes));
  return (
    f.flow.nodes
      .filter((n) => n.type === type && !nested.has(n.id))
      .map((n) => n.id)
      .join(", ") || "–"
  );
}

function card(file: string, row: string, pss: SubsystemFile): SubsystemCard {
  const needs = (pss.toolkits ?? []).map((t) => [t.name, t.version].filter(Boolean).join(" ")).join(", ");
  return {
    id: file.replace(/\.pss$/i, ""),
    package: row,
    label: pss.label ?? pss.name,
    ...(pss.note ? { note: pss.note } : {}),
    ports: `${portsOf(pss, "inport")} → ${portsOf(pss, "outport")}`,
    ...(needs ? { needs } : {}),
    pss,
  };
}
const byId = (a: SubsystemCard, b: SubsystemCard) => a.id.localeCompare(b.id);

/** The packages' cards, by package and then name. */
export const subsystemCards = (shelf: ShelfPss[]): SubsystemCard[] =>
  shelf.map((s) => card(`${s.package}/${s.file}`, s.package, s.pss)).sort(byId);

/** The cards of the hub's or folder's own files, by their paths, in the shelf's row `row`. */
export const hubCards = (files: HubPss[], row: "This hub" | "This folder"): SubsystemCard[] =>
  files.map((f) => ({ ...card(f.path, row, f.pss), path: f.path })).sort(byId);

/** Best matches first, as findBlocks: its name under the package's and its label, then its note and ports. */
export const findSubsystems = (cards: SubsystemCard[], query: string): SubsystemCard[] =>
  rank(cards, query, (c) => [`${c.id} ${c.label}`, [c.note, c.ports].filter((x): x is string => !!x)]);
