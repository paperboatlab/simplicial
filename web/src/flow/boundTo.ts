// What a param bound to a variable has now: the parameter of a subsystem round its block, or a variable of the flow, the
// station or Julix, and its value. As a run fills them in (pss.ts resolveMasks); a formula's value is the station's to say.
import { isRef, matrixLiteral } from "@paperboatlab/ui/canvas";
import type { ParamDef, ParamValue, Variables } from "../protocol.ts";
import type { GroupData } from "./groups.ts";

export type Known = { list: Variables; values: Readonly<Record<string, unknown>> };
/** A subsystem as its blocks see it: its parameters, their values, and the group it is in. */
export type Round = Pick<GroupData, "mask" | "values"> & { parent?: string };

/** The one name a reference is; "" for a formula of more. */
const nameIn = (v: ParamValue) => {
  if (!isRef(v)) return "";
  const text = "var" in v ? v.var : v.expr.trim();
  return /^[A-Za-z_]\w*$/.test(text) ? text : "";
};

/** What `ref` stands for, in the group `parent`. `value`: what it has now, undefined when that isn't known. `name`: the
 *  variable it comes from, "" for a formula or a subsystem's own value. `group`: the subsystem whose parameter `ref` is. */
export function boundTo(
  ref: ParamValue,
  { list, values }: Known,
  parent?: string,
  round: (group: string) => Round | undefined = () => undefined,
): { value?: unknown; name: string; group?: string } {
  let name = nameIn(ref);
  let group: string | undefined;
  let own = ""; // a parameter given its own name (kp = kp) is the one outside
  for (let at = name ? parent : undefined, turns = 0; at && turns < 256; turns++) {
    const g = round(at);
    const p = name === own ? undefined : g?.mask?.find((m) => m.name === name);
    const given = p && (g?.values?.[name] ?? (p.expr !== undefined ? { expr: p.expr } : p.value));
    if (given === undefined) {
      own = "";
      at = g?.parent;
      continue;
    }
    group ??= at;
    if (!isRef(given)) return { value: given, name: "", group };
    own = name;
    name = nameIn(given);
    if (!name) break;
  }
  const v = list.find((x) => x.name === name);
  return { value: v && (values[name] ?? v.value), name, group };
}

/** `value` as the setting `def` holds it; undefined when it can't. */
export function heldBy(def: ParamDef, value: unknown): ParamValue | undefined {
  if (def.type === "number")
    return typeof value === "boolean" ? Number(value) : typeof value === "number" ? value : undefined;
  if (def.type === "boolean")
    return typeof value === "number" ? value !== 0 : typeof value === "boolean" ? value : undefined;
  if (def.type === "matrix" && Array.isArray(value)) return matrixLiteral(value);
  if (typeof value !== "string" || (def.type === "enum" && !def.options.includes(value))) return undefined;
  return value;
}
