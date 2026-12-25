// A block's form changed on its card: Constant's Type. The form's own settings go with it, and a value stays where the
// new one can read it.
import { fits, inForm, isRef, matrixLiteral, parseMatrixCells } from "@paperboatlab/ui/canvas";
import type { BlockDef, ParamDef, ParamValue, Variables } from "../protocol.ts";

/** Whether a block's forms have settings of their own (the kinds of value a Constant holds). */
export const hasOwnParams = (def: BlockDef) => !!def.forms?.some((f) => f.params?.length);

/** What a matrix setting's card says of a row that isn't as long as the first, its rows counted from 1 as a run counts
 *  them ("row 2 has 1 column, expected 2"); "" for any other value. */
export function raggedRow(value: ParamValue | undefined): string {
  if (typeof value !== "string") return "";
  const m = parseMatrixCells(matrixLiteral(value));
  // the kit counts them from 0
  const at = "error" in m && /^row (\d+) has (\d+) columns, expected (\d+)$/.exec(m.error);
  return at ? `row ${Number(at[1]) + 1} has ${at[2]} ${at[2] === "1" ? "column" : "columns"}, expected ${at[3]}` : "";
}

/** `value`, set for `was`, as the setting `now` reads it; else `now`'s default. A bound one stays bound to a variable of
 *  the new type. */
export function readAs(value: ParamValue | undefined, was: ParamDef, now: ParamDef, variables: Variables): ParamValue {
  if (value === undefined) return now.default;
  if (was.type === now.type) return value;
  if (isRef(value)) {
    const v = "var" in value ? variables.find((x) => x.name === value.var) : undefined;
    return v && fits(v, now) ? value : now.default;
  }
  if (now.type === "text") return was.type === "boolean" ? (value ? "on" : "off") : String(value);
  if (now.type === "boolean" && /^(on|off|true|false)$/i.test(String(value))) return /^(on|true)$/i.test(String(value));
  const m = parseMatrixCells(matrixLiteral(value === true ? 1 : value === false ? 0 : value));
  if ("error" in m || !m.rows) return now.default;
  if (now.type === "matrix") return typeof value === "string" ? value : String(m.cells[0][0]);
  if (m.rows * m.cols !== 1) return now.default;
  const number = m.cells[0][0];
  return now.type === "number" ? number : now.type === "boolean" ? number !== 0 : now.default;
}

/** `params` once the block is in `form`: the settings every form has as they are, the old form's own gone, the new one's
 *  at the value the old one had under the same name, or at their defaults. */
export function toForm(
  def: BlockDef,
  params: Record<string, ParamValue>,
  form: string,
  variables: Variables,
): Record<string, ParamValue> {
  const own = (p: Record<string, ParamValue>) => inForm(def, p).params.slice(def.params.length);
  const before = own(params);
  const kept = Object.entries(params).filter(([id]) => !before.some((p) => p.id === id));
  const next = own({ ...params, form }).map((p) => {
    const was = before.find((x) => x.id === p.id);
    return [p.id, was ? readAs(params[p.id], was, p, variables) : p.default] as const;
  });
  return { ...Object.fromEntries(kept), form, ...Object.fromEntries(next) };
}
