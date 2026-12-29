// The pins of a board as blocks' settings name them (a setting's `pins`): who has one, why one can't be had, and a free
// one for a new block. Which pins a board has and which are taken comes from its target file. Pure; web/test/pins.test.ts.
import type { BlockDef, ParamDef, ParamValue, TargetDef } from "../protocol.ts";
import { type FlowNode, isBlock } from "./flowModel.ts";

type PinList = NonNullable<Extract<ParamDef, { pins?: unknown }>["pins"]>;
type PinParam = Extract<ParamDef, { type: "enum" }> & { pins: PinList };

/** What a list says of a pin, beside it: who has it, or why it can't be picked. */
export type PinNote = { meta?: string; disabled?: boolean; why?: string };

/** A pin a block's setting holds. */
export type Held = { pin: string; block: string; setting: string; label: string };

const pinParams = (def: BlockDef, params: Record<string, ParamValue>) =>
  def.params.filter(
    (p): p is PinParam =>
      p.type === "enum" && !!p.pins && (!p.if || !!(params[p.if] ?? def.params.find((q) => q.id === p.if)?.default)),
  );

/** The pins the flow's blocks are on, but those of blocks commented out: they aren't in a program. */
export function heldPins(nodes: FlowNode[]): Held[] {
  return nodes.filter(isBlock).flatMap(({ id, data }) =>
    data.commented && data.commentMode !== "through"
      ? []
      : pinParams(data.def, data.params).map((p) => {
          const set = data.params[p.id];
          return { pin: typeof set === "string" ? set : p.default, block: id, setting: p.id, label: data.def.label };
        }),
  );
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

/** The pin settings of a new `def` block that need another pin than its own default, as nothing else has it. */
export function freePins(def: BlockDef, nodes: FlowNode[], board?: TargetDef): Record<string, string> {
  const types = new Set([...nodes.filter(isBlock).map((n) => n.data.def.type), def.type]);
  const held = heldPins(nodes);
  const moved: Record<string, string> = {};
  for (const p of pinParams(def, {})) {
    const at = { block: "", setting: p.id, list: p.pins };
    const free = [p.default, ...p.options].find((pin) => !pinNote(pin, at, held, types, board).disabled);
    if (free !== undefined && free !== p.default) moved[p.id] = free;
    held.push({ pin: free ?? p.default, block: "", setting: p.id, label: def.label });
  }
  return moved;
}
