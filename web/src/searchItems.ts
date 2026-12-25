// Ctrl K's items (the kit's Search): the registry's commands, the catalog's blocks, the stations that answer and the
// flow's variables; quick add at a point lists the blocks alone. Each has the words it is found by (searchWords.ts).
// Pure; web/test/searchItems.test.ts runs it.
import {
  type Command,
  EXAMPLES_TO_INSTALL,
  EXAMPLES_TO_INSTALL_LABEL,
  formatNumber,
  isEnabled,
  minus,
  type Picked,
  type SearchItem,
} from "@paperboatlab/ui";
import { type FlowNode, isBlock } from "./flow/flowModel.ts";
import type { ListRow } from "./hubs.ts";
import { MENUS, MODES, PAGES, RESTART, type Mode, type Page } from "./menus.ts";
import type { BlockDef, ParamValue, ToolkitStatus, Variables } from "./protocol.ts";
import { BLOCK_WORDS, FORM_WORDS } from "./searchWords.ts";
import type { Found } from "./stations.ts";

const fmt = (v: unknown) => (typeof v === "number" ? formatNumber(v) : String(v));

// the ways to begin, in the order Ctrl K shows them before anything is typed
const FIRST = ["b:sum", "b:scope", "run.run", "help.docs"];
/** What Ctrl K starts with: of the ways to begin, those that can run now (an empty flow: nothing to run). */
export const firstSteps = (items: SearchItem[]): string[] =>
  FIRST.filter((id) => items.some((it) => it.id === id && !it.disabled));

/** What is picked on the flow, as Ctrl K's first heading names it ("For Gain", "For 3 blocks"). A station object's own
 *  block doesn't count: nothing can be done to it here. */
export const pickedOn = (nodes: FlowNode[]): Picked | undefined => {
  const on = nodes.filter((n) => n.selected && !(isBlock(n) && n.data.def.linked));
  if (!on.length) return undefined;
  const [n] = on;
  return { kind: "block", name: on.length > 1 ? `${on.length} blocks` : isBlock(n) ? n.data.def.label : n.data.label };
};

/** The catalog's blocks a person can add (not a station object's), by toolkit. */
export const addableBlocks = (blocks: BlockDef[]) =>
  blocks.filter((b) => !b.linked).sort((a, b) => (a.group ?? "").localeCompare(b.group ?? ""));

/** The params a row adds its block with, where they aren't its defaults. */
type Params = Record<string, ParamValue>;
export type Placing = {
  /** Adds the block. */
  place: (b: BlockDef, params?: Params) => void;
  /** Why none can be added now ("" when one can). */
  lock?: string;
  /** A row's icon, and the block in the line of help. */
  drawn?: (b: BlockDef, params?: Params) => Pick<SearchItem, "glyph" | "drawing">;
};

/** The blocks as Search items, under their toolkits: a row each, or one for each form people know by a name of its own
 *  (Constant's Number, Matrix, Text and Boolean). */
export const blockItems = (blocks: BlockDef[], o: Placing): SearchItem[] =>
  blocks.flatMap((b): SearchItem[] => {
    const row = (params?: Params): SearchItem => ({
      id: `b:${b.type}`,
      label: b.label,
      alias: BLOCK_WORDS[b.type],
      description: b.description,
      group: b.group ?? "Blocks",
      icon: b.kind === "monitor" ? "a-board" : "a-flow",
      ...o.drawn?.(b, params),
      disabled: !!o.lock,
      why: o.lock,
      run: () => o.place(b, params),
    });
    const forms = b.forms?.filter((f) => FORM_WORDS[b.type]?.[f.name]);
    if (!forms?.length) return [row()];
    return forms.map((f) => ({
      ...row({ form: f.name }),
      ...FORM_WORDS[b.type][f.name],
      id: `b:${b.type}.${f.name}`,
      label: f.name[0].toUpperCase() + f.name.slice(1),
      detail: b.label,
    }));
  });

/** The row for a number typed in quick add: a Constant that holds it. */
export function numberItem(typed: string, blocks: BlockDef[], o: Placing): SearchItem[] {
  const text = typed.trim().replace(/^−/, "-");
  const b = blocks.find((x) => x.type === "constant" && x.forms?.some((f) => f.name === "number"));
  if (!b || !/^[-+]?(\d+\.?\d*|\.\d+)(e[-+]?\d+)?$/i.test(text) || !Number.isFinite(Number(text))) return [];
  const params = { form: "number", value: Number(text) };
  const [row] = blockItems([{ ...b, forms: b.forms!.filter((f) => f.name === "number") }], o);
  return [
    {
      ...row,
      ...o.drawn?.(b, params),
      id: `${row.id}=${text}`,
      label: `${row.label} ${minus(text)}`,
      description: "A constant with this value.",
      run: () => o.place(b, params),
    },
  ];
}

/** The blocks of installed toolkits that the station doesn't have yet, by Paperboat's list: a toolkit's are loaded when
 *  the station starts. `every`: it loads every toolkit (the scratchpad); another station loads those it imports, so the
 *  rest are no rows here. Each says what is missing: a restart, which in a shared hub is the host's. */
export const waitingBlocks = (
  rows: ListRow[],
  o: { blocks: BlockDef[]; toolkits: ToolkitStatus[]; every: boolean; guest: boolean },
): SearchItem[] =>
  rows.flatMap((r) => {
    const type = r.id.slice(r.id.indexOf("/") + 1);
    const loads = o.every || o.toolkits.some((t) => t.required && t.name === r.package);
    if (r.kind !== "block" || !r.installed || !loads || o.blocks.some((b) => b.type === type)) return [];
    return {
      id: r.id,
      label: r.label,
      alias: [...(r.alias ?? []), ...(BLOCK_WORDS[type] ?? [])],
      description: r.description,
      group: r.package ?? "Blocks",
      icon: "a-flow",
      disabled: true,
      why: o.guest ? "The station loads it when the host starts it again" : "The station loads it when it starts again",
      first: o.guest ? undefined : RESTART,
      run: () => {},
    };
  });

// "Dark" and "Navigator" say little on their own, away from their menu's heading
const inWords = (c: Command) =>
  c.id.startsWith("view.theme.")
    ? `Theme: ${c.label}`
    : MODES.includes(c.id.slice(5) as Mode)
      ? `View: ${c.label}`
      : c.label;

/** Everything Ctrl K lists, in its order: commands (what can't run last), blocks, stations, variables. */
export function searchItems(o: {
  commands: Command[];
  blocks: SearchItem[];
  stations: Found[];
  /** The station the page is on now. */
  url: string;
  openStation: (station: Found) => void;
  variables: Variables;
  varValues: Record<string, unknown>;
  showVariables: () => void;
}): SearchItem[] {
  return [
    ...o.commands
      .filter((c) => !c.quiet)
      .sort((a, b) => Number(!isEnabled(a)) - Number(!isEnabled(b)))
      .map(
        (c): SearchItem => ({
          // what can't run goes last
          id: c.id,
          label: inWords(c),
          alias: c.alias,
          description: c.description,
          group: c.group === EXAMPLES_TO_INSTALL ? EXAMPLES_TO_INSTALL_LABEL : c.menu === "help" ? "Help" : "Commands",
          icon: c.id.startsWith("view.") && PAGES.includes(c.id.slice(5) as Page) ? "go" : "command",
          menu: MENUS.find((m) => m.id === c.menu)?.label,
          detail: c.id.startsWith("example:") ? c.meta : undefined,
          shortcut: c.shortcut,
          disabled: !isEnabled(c),
          why: c.why,
          first: c.first,
          on: c.on,
          run: c.run,
        }),
      ),
    // under one heading: the block's toolkit beside its name, or the block its row is a form of
    ...o.blocks.map((b) => ({
      ...b,
      detail: b.detail ?? (b.group === "Blocks" ? undefined : b.group),
      group: "Blocks",
    })),
    ...o.stations.map(
      (f): SearchItem => ({
        id: `s:${f.url ?? `package:${f.path}`}`,
        label: `Station: ${f.name}${!f.url && f.version ? ` ${f.version}` : ""}`,
        group: "Stations",
        icon: "go",
        detail:
          f.url === o.url
            ? `${f.path ? `${f.path}${f.version ? ` · ${f.version}` : ""}` : f.url} · open now`
            : [f.path, f.path && f.version, f.path ? undefined : f.url].filter(Boolean).join(" · "),
        disabled: !!f.url && f.url === o.url,
        why: "The page is on this station",
        run: () => o.openStation(f),
      }),
    ),
    ...o.variables.map(
      (v): SearchItem => ({
        id: `v:${v.name}`,
        label: v.name,
        group: "Variables",
        icon: "a-variables",
        detail: [v.expr ? `ƒ ${v.expr}` : fmt(v.value ?? o.varValues[v.name] ?? ""), v.unit, v.group]
          .filter(Boolean)
          .join(" · "),
        run: o.showVariables,
      }),
    ),
  ];
}
