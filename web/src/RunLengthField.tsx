// A run's length: seconds, and ∞ for a run until cancelled. In the run notch's ⋯ and in Run settings, the same.
import { useRef, useState } from "react";
import { composing, Key } from "@paperboatlab/ui";
import { lengthText, parseLength } from "./runLength.ts";

/** The length changes as it is typed, whenever the text is one. Left (or Enter) with a text that isn't, 0 too, it is
 *  the last one again and `onRefused(true)` says so: the caller shows LENGTH_ASKED until the next try. */
export function RunLengthField({
  duration,
  whenFinite,
  className,
  onChange,
  onRefused,
}: {
  /** s, 0 until cancelled. */
  duration: number;
  /** What ∞ goes back to when no length was set here yet, s. */
  whenFinite?: number;
  className?: string;
  onChange: (duration: number) => void;
  onRefused: (refused: boolean) => void;
}) {
  const [text, setText] = useState<string | null>(null); // null: not editing, show the length
  const finite = useRef(duration || whenFinite || 10);
  if (duration > 0) finite.current = duration;
  const settle = () => {
    if (text !== null) onRefused(parseLength(text) === undefined);
    setText(null);
  };
  return (
    <>
      <input
        className={className}
        aria-label="Run length, s (∞: until cancelled)"
        value={text ?? lengthText(duration)}
        size={4}
        onChange={(e) => {
          setText(e.target.value);
          onRefused(false);
          const d = parseLength(e.target.value);
          if (d !== undefined && d !== duration) onChange(d);
        }}
        onBlur={settle}
        onKeyDown={(e) => e.key === "Enter" && !composing(e) && settle()}
      />
      <span className="unit">s</span>
      <Key
        size="sm"
        kind="quiet"
        className="run-forever"
        aria-pressed={duration === 0}
        aria-label="Run until cancelled"
        title={duration === 0 ? `Back to ${finite.current} s` : "Run until cancelled (∞)"}
        onClick={() => {
          onRefused(false);
          onChange(duration === 0 ? finite.current : 0);
        }}
      >
        ∞
      </Key>
    </>
  );
}
