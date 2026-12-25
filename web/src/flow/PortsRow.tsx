// The row of a text that decides its block's ports: Sum's signs, Demux's names, a formula's inputs.
import { ParamRow } from "@paperboatlab/ui/canvas";
import { type ComponentProps, useEffect, useLayoutEffect, useRef, useState } from "react";

/** Takes the text when it is finished (Enter, or leaving the field), as each key on the way there could take a port away,
 *  and its wire with it. */
export function PortsRow({ value, onChange, ...row }: ComponentProps<typeof ParamRow>) {
  const [text, setText] = useState<string | null>(null); // null: not typing, show the value
  const typed = useRef<string | null>(null);
  const type = (next: string | null) => {
    typed.current = next;
    setText(next);
  };
  const take = () => {
    const now = typed.current;
    type(null);
    if (now !== null && now !== (value ?? row.def.default)) onChange(now);
  };
  // a floating card closes on Escape or a press outside before the field loses focus, so no blur comes
  const last = useRef(take);
  useLayoutEffect(() => {
    last.current = take;
  });
  useEffect(() => () => last.current(), []);
  return (
    // biome-ignore lint/a11y/noStaticElementInteractions: the field's own keys, on their way up
    <div
      style={{ display: "contents" }}
      onBlur={take}
      onKeyDown={(e) => {
        if (e.key === "Escape") type(null);
        if (e.key === "Enter" || e.key === "Escape") (e.target as HTMLElement).blur();
      }}
    >
      <ParamRow {...row} value={text ?? value} onChange={(v) => type(String(v))} />
    </div>
  );
}
