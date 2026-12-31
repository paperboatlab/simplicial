// What the faces of the Board's blocks, and the Upload dialog, read of their settings.
import type { InstrumentProps, ParamValue } from "@paperboat/host";

/** The flow's variables as the page has them: each one's own value, and what the engine made of them. */
type Variables = {
  variables: readonly { name: string; value?: unknown }[];
  varValues: Readonly<Record<string, unknown>>;
};

/** A number setting: as it stands, or the value of the variable it is bound to. A text setting's number too (`step`,
 *  `red_from`). Undefined when it holds none, and for a formula typed into the setting, which only the engine reads. */
export function number(value: ParamValue | undefined, flow?: Variables): number | undefined {
  let v: unknown = value;
  if (typeof v === "object" && v !== null && "var" in v) {
    const name = String(v.var);
    v = flow?.varValues[name] ?? flow?.variables.find((x) => x.name === name)?.value;
  }
  if (typeof v === "string") v = v.trim() === "" ? undefined : Number(v);
  if (typeof v === "boolean") v = Number(v);
  return typeof v === "number" && Number.isFinite(v) ? v : undefined;
}

/** A setting whose number the page doesn't have: a formula no run has said (the app fills the others in, board/asRun.ts),
 *  or a variable the station hasn't said yet. A card shows no range or start then, rather than a default. */
export const unworked = (value: ParamValue | undefined, flow?: Variables) =>
  typeof value === "object" && number(value, flow) === undefined;

/** Where a Slider or a Knob stands before a run, as the engine starts one (board/dial.hpp): `initial` inside the range
 *  and on a step counted from `from`. */
export function start(initial: number, from: number, to: number, step: number | undefined): number {
  const inside = Math.min(to, Math.max(from, initial));
  if (!step || step < 0) return inside;
  const last = Math.floor((to - from) / step + 1e-9);
  const onStep = Math.min(from + Math.min(last, Math.max(0, Math.round((inside - from) / step))) * step, to);
  return Math.abs(inside - onStep) <= step * 1e-9 ? inside : onStep;
}

/** Whether a control can be worked: a run goes, and it is this person's own. The station takes nothing from one who
 *  watches another's run in a shared hub. */
export function works(
  { run, person }: Pick<InstrumentProps["state"], "run" | "person">,
  send: InstrumentProps["send"],
) {
  return !!send && run?.status === "running" && (!run.by || run.by.person === person);
}

/** The options of a Choice, as its block reads them. */
export const choiceOptions = (text: unknown) =>
  (typeof text === "string" ? text : "")
    .split(/[,;\n]/)
    .map((o) => o.trim())
    .filter(Boolean);
