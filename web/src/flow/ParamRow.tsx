// A param's row on a card: the kit's, whose Escape leaves the param as it was.
import { ParamRow as KitRow } from "@paperboatlab/ui/canvas";
import { type ComponentProps, type RefObject, useEffect, useLayoutEffect, useRef, useState } from "react";

type Row = ComponentProps<typeof KitRow>;

/** Runs `undo` at an Escape in a field of `box`, before anything else hears that key. The kit closes a floating card on
 *  it from `document`, so the field in it never does, and what is typed there would be taken as the field goes. An
 *  Escape that only closes the field's own list isn't one. */
function useEscape(box: RefObject<HTMLElement | null>, undo: () => void) {
  const now = useRef(undo);
  useLayoutEffect(() => {
    now.current = undo;
  });
  const [within, setWithin] = useState(false);
  useEffect(() => {
    if (!within) return;
    const hear = (e: KeyboardEvent) => {
      const field = e.target as Element;
      if (e.key !== "Escape" || e.isComposing || !box.current?.contains(field)) return;
      if (field.getAttribute("aria-expanded") !== "true") now.current();
    };
    window.addEventListener("keydown", hear, true);
    return () => window.removeEventListener("keydown", hear, true);
  }, [within, box]);
  return { onFocus: () => setWithin(true), onBlur: () => setWithin(false) };
}

/** The kit's row. A number or a matrix keeps its text until it is finished: Enter, or leaving the field, which a press
 *  outside a floating card does as well. */
export function ParamRow({ onChange, ...row }: Row) {
  const box = useRef<HTMLDivElement>(null);
  const undone = useRef(false);
  const keeps = !!row.vars && (row.def.type === "number" || row.def.type === "matrix");
  const field = useEscape(box, () => {
    undone.current = keeps;
  });
  return (
    <div
      ref={box}
      style={{ display: "contents" }}
      {...field}
      onFocus={() => {
        undone.current = false;
        field.onFocus();
      }}
    >
      <KitRow {...row} onChange={(v) => undone.current || onChange(v)} />
    </div>
  );
}

/** The row of a text that decides its block's ports: Sum's signs, Demux's names, a formula's inputs. It takes the text
 *  when it is finished, as each key on the way there could take a port away, and its wire with it. */
export function PortsRow({ value, onChange, ...row }: Row) {
  const box = useRef<HTMLDivElement>(null);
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
  // a press outside a floating card closes it before the field loses focus, so no blur comes
  const last = useRef(take);
  useLayoutEffect(() => {
    last.current = take;
  });
  useEffect(() => () => last.current(), []);
  const field = useEscape(box, () => type(null));
  return (
    // biome-ignore lint/a11y/noStaticElementInteractions: the field's own keys, on their way up
    <div
      ref={box}
      style={{ display: "contents" }}
      onFocus={field.onFocus}
      onBlur={() => {
        field.onBlur();
        take();
      }}
      onKeyDown={(e) => {
        if (e.key === "Enter" || e.key === "Escape") (e.target as HTMLElement).blur();
      }}
    >
      <KitRow {...row} value={text ?? value} onChange={(v) => type(String(v))} />
    </div>
  );
}
