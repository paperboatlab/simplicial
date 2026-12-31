// What the Flow canvas tells its blocks and wires: shared through context, so a node or an edge
// redraws from it without the canvas passing props through React Flow.

import { createContext } from "react";
import type { Connectors, TargetDef, Variables } from "../protocol.ts";
import type { GroupData } from "./groups.ts";
import type { Held, PinList } from "./pins.ts";
import type { FlowPlace } from "./seriesFile.ts";
import type { VarHint } from "@paperboatlab/ui/canvas";

/** What the last run said about blocks (`node.state`): where a Step flow is, which failed. */
export const RunStates = createContext<{
  active: ReadonlySet<string>;
  failed: ReadonlySet<string>;
  /** Waiting their turn in the run (queued). */
  queued: ReadonlySet<string>;
  /** Reused from an earlier run (cached). */
  cached: ReadonlySet<string>;
}>({
  active: new Set(),
  failed: new Set(),
  queued: new Set(),
  cached: new Set(),
});

/** What the canvas knows of icon ports: the catalog's connectors. */
export const ConnectorsContext = createContext<Connectors>({});

/** The blocks whose latest value in the run is on (above 0.5, or true): a compact plate's live icon (a lit Lamp). */
export const OnBlocks = createContext<ReadonlySet<string>>(new Set());
/** A block's latest value in the run, or the one at a replay's playhead: what a Display's plate says. */
export const Latest = createContext<(block: string) => unknown>(() => undefined);
/** Where the open flow is saved: From series reads its file from there. null for one not saved in a hub or folder. */
export const SavedAt = createContext<FlowPlace | null>(null);

/** What the pin settings list (pins.ts): the board the flow runs on, the pins its blocks hold, their types, which of
 *  a subsystem's settings are pins (`groupPins`), and what is said of a block on a pin that another has (`takenPins`). */
export const Pins = createContext<{
  board?: TargetDef;
  held: readonly Held[];
  types: ReadonlySet<string>;
  groups: Readonly<Record<string, PinList>>;
  taken: ReadonlyMap<string, string>;
}>({
  held: [],
  types: new Set(),
  groups: {},
  taken: new Map(),
});

/** Why the flow can't be edited now (a run is in progress); "" while it can. */
export const Lock = createContext("");
/** While a board runs the flow: what sends it a new number for a block's setting, for the settings its program can
 *  take then (`target.state.live`); the others, as the rest of the flow, wait for a new Run. */
export const BoardLive = createContext<(block: string, setting: string) => ((value: number) => void) | undefined>(
  () => undefined,
);
/**
 * The station's variables and what they come to: a bound param's chip says its value; `show` leads to one in the
 * Variables card, or to the subsystem (`group`) whose parameter it is;
 * `hints` are what a typed param suggests; `hover` is the variable the pointer is on in the card (its blocks are marked).
 */
export const Vars = createContext<{
  list: Variables;
  values: Readonly<Record<string, unknown>>;
  show: (name: string, group?: string) => void;
  hints: readonly VarHint[];
  hover: string | null;
}>({ list: [], values: {}, show: () => {}, hints: [], hover: null });

/** Tune a PID (TuneWindow.tsx): the one its window is open for, and opening it or, for that one, closing it. */
export const Tune = createContext<{ id: string | null; toggle: (id: string) => void }>({ id: null, toggle: () => {} });

/** Actions a group offers, provided by the Flow editor. */
export const GroupActions = createContext<{
  update: (id: string, change: Partial<GroupData>) => void;
  ungroup: (id: string) => void;
  /** Open a subsystem or story: show its level. */
  enter: (id: string) => void;
  /** What is happening inside a group: its most urgent block's state. */
  stateOf: (id: string) => "failed" | "running" | undefined;
  /** Show a subsystem's or story's parameters (its mask). */
  mask: (id: string) => void;
  /** Find a linked group's missing file (the picker). */
  locate: (id: string) => void;
}>({
  update: () => {},
  ungroup: () => {},
  enter: () => {},
  stateOf: () => undefined,
  mask: () => {},
  locate: () => {},
});
