// The Board's controls as an Upload keeps them (UploadDialog.tsx): what each stands at, for a field of its kind.
import { choiceOptions, number, start } from "../../engine/toolkit/src/board/web/settings.ts";
import { filledIn } from "./flow/flowGraph.ts";
import { isBlock, type FlowNode } from "./flow/flowModel.ts";
import type { ParamValue } from "./protocol.ts";

export type Control = { name: string } & (
  | { kind: "switch"; value?: number }
  | { kind: "choice"; value?: number; options: string[] }
  | { kind: "number"; value?: number; from?: number; to?: number; step?: number; unit: string }
);

type Variables = Parameters<typeof number>[1];

/** A line for each control of `nodes`, in their order; a momentary Switch is on only while held, so it has none.
 *  `shown`: what a run sent for each, which its card shows during and after it; one with none stands where the flow
 *  starts it. A value is absent where the page can't tell (a formula typed into the setting): the flow's own stays. */
export function controlsOf(nodes: FlowNode[], shown: Record<string, unknown>, flow: Variables): Control[] {
  const blocks = filledIn(nodes).filter(isBlock);
  return blocks.flatMap((n): Control[] => {
    if (n.data.commented) return [];
    const param = (id: string): ParamValue | undefined =>
      n.data.params[id] ?? n.data.def.params.find((p) => p.id === id)?.default;
    const of = (id: string) => number(param(id), flow);
    const ran = typeof shown[n.id] === "number" ? (shown[n.id] as number) : undefined;
    const name = n.id;
    switch (n.data.def.instrument) {
      case "switch": {
        if (param("mode") === "momentary") return [];
        const initial = of("initial");
        const value = ran ?? initial;
        return [{ name, kind: "switch", value: value === undefined ? undefined : Number(value > 0.5) }];
      }
      case "choice": {
        const options = choiceOptions(param("options"));
        const at = ran ?? of("initial");
        const value = at === undefined ? undefined : Math.min(Math.max(Math.trunc(at), 0), options.length - 1);
        return options.length ? [{ name, kind: "choice", options, value }] : [];
      }
      case "slider":
      case "knob": {
        const [from, to, step, initial] = [of("from"), of("to"), of("step"), of("initial")];
        const unit = param("unit");
        const at = ran ?? initial;
        return [
          {
            name,
            kind: "number",
            from,
            to,
            step,
            unit: typeof unit === "string" ? unit : "",
            value: at === undefined ? undefined : held(at, from, to, step), // the range may be narrower since the run
          },
        ];
      }
      default:
        return [];
    }
  });
}

/** `v` as the control would stand at it: inside the range and on a step. A range the page can't read is the engine's to
 *  hold. */
export const held = (v: number, from: number | undefined, to: number | undefined, step: number | undefined) =>
  from === undefined || to === undefined ? v : start(v, from, to, step);
