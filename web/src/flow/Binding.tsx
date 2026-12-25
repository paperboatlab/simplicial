// A click on a variable's name in a param: what the param is bound to, under the head of its block's card, its
// subsystem's or its station object's. Show leads to the variable, or to the subsystem whose parameter it is; Unbind
// keeps the value it has now, and puts the param's default where there is none to keep.
import { formatNumber, Key, valueText } from "@paperboatlab/ui";
import { isRef } from "@paperboatlab/ui/canvas";
import { useReactFlow } from "@xyflow/react";
import { useContext, useState } from "react";
import type { ParamDef, ParamValue } from "../protocol.ts";
import { boundTo, heldBy, type Round } from "./boundTo.ts";
import { Vars } from "./flowContexts.ts";
import type { FlowNode, Wire } from "./flowModel.ts";
import { isFrame } from "./groups.ts";

/** The groups of the canvas, by id (`useBinding`'s `round`). */
export function useRound() {
  const { getNode } = useReactFlow<FlowNode, Wire>();
  return (group: string): Round | undefined => {
    const n = getNode(group);
    return n && isFrame(n) ? { ...n.data, parent: n.parentId } : undefined;
  };
}

/** `parent`, `round`: the group its block is in, and any group by its id. `lock`: it can't change now (the reason, when
 *  there is one to say). `label`: what a param's row calls it, its id by default. `formulaOf`: the formula that is a
 *  param's default, where it is one (a subsystem's parameter). `final`: a change here can't be undone (the Station
 *  page), so a formula whose value isn't known stays. */
export function useBinding({
  defs,
  valueOf,
  set,
  lock,
  parent,
  round,
  label = (param) => param,
  formulaOf,
  final,
}: {
  defs: ParamDef[];
  valueOf: (param: string) => ParamValue | undefined;
  set: (param: string, value: ParamValue) => void;
  lock: string | boolean;
  parent?: string;
  round?: (group: string) => Round | undefined;
  label?: (param: string) => string;
  formulaOf?: (param: string) => string | undefined;
  final?: boolean;
}) {
  const vars = useContext(Vars);
  const [open, setOpen] = useState<string | null>(null); // the param whose binding is shown
  const now = (v: ParamValue) => boundTo(v, vars, parent, round);
  const def = defs.find((p) => p.id === open);
  const ref = def && valueOf(def.id);
  let binding = null;
  if (def && isRef(ref)) {
    const { value, name, group } = now(ref);
    const kept = heldBy(def, value);
    const gone = !!name && !vars.list.some((v) => v.name === name) && `There's no variable ${name}`;
    const expr = formulaOf?.(def.id);
    const standard = expr !== undefined ? `ƒ ${expr}` : def.default === "" ? "empty" : valueText(def.default);
    const lost = !!final && "expr" in ref && kept === undefined;
    const does = lost
      ? "Its formula would be lost: a change on the Station page can't be undone"
      : kept !== undefined
        ? "Keep its value here, not the variable's"
        : `Puts the default: ${standard}`;
    binding = (
      <div className="binding">
        <span>
          {label(def.id)} = {"var" in ref ? <b>{ref.var}</b> : <b>ƒ {ref.expr}</b>}
          {gone && " (none now)"}
        </span>
        {"var" in ref && (
          <span title={(!group && gone) || undefined}>
            <Key size="sm" kind="quiet" disabled={!group && !!gone} onClick={() => vars.show(ref.var, group)}>
              Show
            </Key>
          </span>
        )}
        <span title={(typeof lock === "string" && lock) || does}>
          <Key
            size="sm"
            kind="quiet"
            disabled={!!lock || lost}
            onClick={() => {
              set(def.id, kept ?? (expr !== undefined ? { expr } : def.default));
              setOpen(null);
            }}
          >
            Unbind
          </Key>
        </span>
      </div>
    );
  }
  return {
    /** The line itself; null while none is open. */
    binding,
    /** The name in `param` was clicked: its binding opens, or closes. */
    onBound: (param: string) => setOpen((was) => (was === param ? null : param)),
    /** What a bound value comes to, as its row shows it. */
    comesTo: (v: ParamValue | undefined) => {
      const value = isRef(v) ? now(v).value : undefined;
      return typeof value === "number" ? formatNumber(value) : value === undefined ? undefined : String(value);
    },
  };
}
