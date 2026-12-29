// The Board's blocks against the run whose values their cards show. The page can't work a formula out, so a run says what
// the ones typed into these blocks came to (run.started): a number holds while the formula and its variables are as the
// run had them. What a run left on a control shows while the control is set as the run had it: the newer of the two wins.
import { isRef, namesIn } from "@paperboatlab/ui/canvas";
import { number } from "../../../engine/toolkit/src/board/web/settings.ts";
import { isBlock, type FlowNode } from "../flow/flowModel.ts";
import type { Formulas, ParamValue } from "../protocol.ts";

/** The settings that say where a control stands and starts, or what range a readout draws. */
const SETTINGS = ["from", "to", "step", "initial", "options", "mode", "full_turn"];
const CONTROLS = new Set(["slider", "knob", "switch", "choice"]);

type Variables = Parameters<typeof number>[1];
/** What each of those settings stood at, by block: the blocks with a card on the Board. */
export type Stood = Record<string, Record<string, string>>;

/** A setting as far as the page can tell what it stands at: a variable by its value, a formula by its text and the values
 *  of the variables it names. */
function stands(v: ParamValue | undefined, flow: Variables) {
  if (!isRef(v)) return JSON.stringify(v ?? null);
  if ("var" in v) return JSON.stringify(number(v, flow) ?? v);
  return JSON.stringify([v.expr, ...namesIn(v.expr).map((name) => number({ var: name }, flow) ?? null)]);
}

/** Where the settings of `blocks`' cards stand; a block without a card on the Board isn't noted. */
export function stoodAt(blocks: FlowNode[], flow: Variables): Stood {
  return Object.fromEntries(
    blocks
      .filter(isBlock)
      .filter((n) => n.data.def.instrument)
      .map((n) => [n.id, Object.fromEntries(SETTINGS.map((s) => [s, stands(n.data.params[s], flow)]))]),
  );
}

/** `blocks` (their subsystems' parameters filled in, flowGraph.ts) with the run's numbers where its formulas still hold,
 *  and the controls set otherwise than the run had them, whose values it left no longer show. `stood`: what the run had;
 *  absent where the page can't know it, and then no formula has a number. The blocks given where none has. */
export function asRun(
  blocks: FlowNode[],
  formulas: Formulas,
  stood: Stood | undefined,
  flow: Variables,
  underway: boolean,
): { nodes: FlowNode[]; changed: string[] } {
  const now = stood && stoodAt(blocks, flow);
  const changed: string[] = [];
  let numbered = false;
  const nodes = blocks.map((n) => {
    if (!isBlock(n) || !n.data.def.instrument) return n;
    const was = stood?.[n.id];
    const differs = (setting: string) => !!was && !!now && was[setting] !== now[n.id][setting];
    // while it runs, a control does what the run took, whatever is edited since
    const working = underway && CONTROLS.has(n.data.def.instrument);
    if (!underway && CONTROLS.has(n.data.def.instrument) && SETTINGS.some(differs)) changed.push(n.id);
    const numbers = Object.entries((stood && formulas[n.id]) || {}).filter(([setting]) => {
      const v = n.data.params[setting];
      return isRef(v) && "expr" in v && (working || !differs(setting));
    });
    if (!numbers.length) return n;
    numbered = true;
    return { ...n, data: { ...n.data, params: { ...n.data.params, ...Object.fromEntries(numbers) } } };
  });
  return { nodes: numbered ? nodes : blocks, changed };
}

/** `values` without those of `names`; `values` itself where it has none of them. */
export function leftOut<V>(values: Record<string, V>, names: string[]): Record<string, V> {
  if (!names.some((n) => n in values)) return values;
  return Object.fromEntries(Object.entries(values).filter(([name]) => !names.includes(name)));
}
