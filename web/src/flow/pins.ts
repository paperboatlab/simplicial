// The pins of a board as blocks' settings name them (a setting's `pins`): what a setting's list offers, who has a pin,
// why one can't be had, and a free one for a new block. Which pins a board has and which are taken comes from its target
// file, and from nowhere else. Pure; web/test/pins.test.ts.
import { isRef } from "@paperboatlab/ui/canvas";
import type { BlockDef, ParamDef, ParamValue, TargetDef } from "../protocol.ts";
import { type BlockNode, type FlowNode, inForm, isBlock } from "./flowModel.ts";
import { isFrame } from "./groups.ts";

export type PinList = NonNullable<Extract<ParamDef, { pins?: unknown }>["pins"]>;
/** A setting that names a pin: a text, and which of a board's lists holds it. */
export type PinParam = ParamDef & { pins: PinList; default: string };
export const isPinParam = (p: ParamDef): p is PinParam => "pins" in p && !!p.pins;

/** What a list says of a pin, beside it: who has it, or why it can't be picked. */
export type PinNote = { meta?: string; disabled?: boolean; why?: string };

/** A pin a block's setting holds. */
export type Held = { pin: string; block: string; setting: string; label: string };

const pinParams = (def: BlockDef, params: Record<string, ParamValue>) =>
  def.params
    .filter(isPinParam)
    .filter((p) => !p.if || !!(params[p.if] ?? def.params.find((q) => q.id === p.if)?.default));

/**
 * The subsystem settings a name stands for where `node` uses it, from the nearest one outwards (a subsystem's value may
 * be a name of the one around it), and the pin the last of them holds. None: the name is the flow's or a station's.
 */
function settingsOf(node: FlowNode, name: string, byId: ReadonlyMap<string, FlowNode>) {
  const settings: { group: string; name: string }[] = [];
  let pin: string | undefined;
  for (let at = byId.get(node.parentId ?? ""), deep = 0; at && deep < 64; at = byId.get(at.parentId ?? ""), deep++) {
    if (!isFrame(at)) continue;
    const own = at.data.mask?.find((m) => m.name === name);
    if (!own) continue;
    settings.push({ group: at.id, name });
    const value = at.data.values?.[name] ?? own.value;
    if (!isRef(value) || !("var" in value)) {
      pin = typeof value === "string" ? value : undefined;
      break;
    }
    name = value.var;
  }
  return { settings, pin };
}

/** The pins the flow's blocks are on, but those of blocks commented out: they aren't in a program. A pin that is set in
 *  a subsystem's settings is held by that setting, so its list there tells it apart from the others. A station's block
 *  holds the pins that its ports say they are. */
export function heldPins(nodes: FlowNode[]): Held[] {
  const byId = new Map(nodes.map((n) => [n.id, n]));
  return nodes.filter(isBlock).flatMap((node) => {
    const { id, data } = node;
    if (data.commented && data.commentMode !== "through") return [];
    const { inputs, outputs } = inForm(data.def, data.params);
    const own = [...inputs, ...outputs]
      .filter((p) => p.pin)
      .map((p) => ({ pin: p.id, block: id, setting: p.id, label: data.def.label }));
    const set = pinParams(data.def, data.params).flatMap((p) => {
      const set = data.params[p.id];
      const from = isRef(set) && "var" in set ? settingsOf(node, set.var, byId) : undefined;
      const at = from?.settings.at(-1);
      const pin = typeof set === "string" ? set : (from?.pin ?? p.default);
      return pin ? [{ pin, block: at?.group ?? id, setting: at?.name ?? p.id, label: data.def.label }] : [];
    });
    return [...own, ...set];
  });
}

/**
 * The blocks on a pin that another block has, each with what is said of it, in the words the engine has for it when the
 * flow is run (engine/core/src/graph.cpp check_pins_once). A station's block has its pins before any pin block, so only
 * the pin block is marked; of two pin blocks, or two station blocks, neither was first and both are.
 */
export function takenPins(nodes: FlowNode[]): ReadonlyMap<string, string> {
  const frames = nodes.filter(isFrame);
  const blocks = nodes
    .filter(isBlock)
    // a pin block holds its pin only where it is in the program; a station's block also when it is bypassed
    .filter((n) => !n.data.commented || (n.data.def.linked && n.data.commentMode === "through"))
    .sort((a, b) => Number(!!b.data.def.linked) - Number(!!a.data.def.linked));
  const used = new Map<string, BlockNode>();
  const taken = new Map<string, string>();
  const mark = (node: BlockNode, pin: string, other: BlockNode) => {
    if (!taken.has(node.id)) taken.set(node.id, `${pin} is already used by ${other.data.def.label}`);
  };
  for (const node of blocks)
    for (const { pin } of heldPins([...frames, node])) {
      const first = used.get(pin);
      if (!first) used.set(pin, node);
      else if (first !== node) {
        mark(node, pin, first);
        if (!first.data.def.linked === !node.data.def.linked) mark(first, pin, node);
      }
    }
  return taken;
}

/** How `groupPins` names a subsystem's setting. */
export const settingKey = (group: string, name: string) => `${group}\n${name}`;

/** The board's list of pins that each subsystem setting takes, by `settingKey`: that of a pin setting inside that reads
 *  it. A setting none reads isn't there. */
export function groupPins(nodes: FlowNode[]): Record<string, PinList> {
  const byId = new Map(nodes.map((n) => [n.id, n]));
  const lists: Record<string, PinList> = {};
  for (const node of nodes.filter(isBlock))
    for (const p of pinParams(node.data.def, node.data.params)) {
      const set = node.data.params[p.id];
      if (isRef(set) && "var" in set)
        for (const s of settingsOf(node, set.var, byId).settings) lists[settingKey(s.group, s.name)] = p.pins;
    }
  return lists;
}

/**
 * The pins a setting's list offers: those of the board's list, and the one it holds where that isn't among them (its
 * note says why). Without a board to go by, only the one it holds.
 */
export function pinOptions(list: PinList, set: string, board?: TargetDef): string[] {
  const offered = board?.pins[list] ?? [];
  return !set || offered.includes(set) ? offered : [...offered, set];
}

/**
 * What is said of `pin` in the list of `setting` on `block`, a setting that takes a pin of the board's list `list`.
 * `types` are the blocks in the flow: some pins are only taken while one of a type is there.
 */
export function pinNote(
  pin: string,
  { block, setting, list }: { block: string; setting: string; list: PinList },
  held: readonly Held[],
  types: ReadonlySet<string>,
  board?: TargetDef,
): PinNote {
  if (board) {
    if (!board.pins[list].includes(pin)) {
      const kind = list === "digital" ? "" : `${list === "pwm" ? "PWM" : list} `;
      return { disabled: true, why: `The ${board.short} has no ${kind}pin ${pin}` };
    }
    const taken = board.pins.taken.find(
      (t) => t.pins.includes(pin) && (!t.of || t.of === list) && (!t.by || types.has(t.by)),
    );
    if (taken) return { disabled: true, why: taken.why };
  }
  const other = held.find((h) => h.pin === pin && !(h.block === block && h.setting === setting));
  if (!other) return {};
  const who = other.block === block ? "this block" : other.label;
  return { meta: who, disabled: true, why: `${who[0].toUpperCase()}${who.slice(1)} uses it` };
}

/** The pins a new `def` block gets on `board`: for each of its pin settings one that nothing else has, its own default
 *  first; the board's first where all are had. Without a board to go by, none. */
export function freePins(def: BlockDef, nodes: FlowNode[], board?: TargetDef): Record<string, string> {
  if (!board) return {};
  const types = new Set([...nodes.filter(isBlock).map((n) => n.data.def.type), def.type]);
  const held = heldPins(nodes);
  const given: Record<string, string> = {};
  for (const p of pinParams(def, {})) {
    const at = { block: "", setting: p.id, list: p.pins };
    const pin =
      [p.default, ...board.pins[p.pins]].find((pin) => pin && !pinNote(pin, at, held, types, board).disabled) ??
      board.pins[p.pins][0];
    if (!pin) continue;
    if (pin !== p.default) given[p.id] = pin;
    held.push({ pin, block: "", setting: p.id, label: def.label });
  }
  return given;
}
