// A Note (base/comment) on the Flow canvas: its text on paper, on as many lines as it has, and nothing else.
// Double-click it, or press Enter on it, and write; Escape leaves the text as it was, Ctrl Enter or a press outside
// keeps it.
import { composing, commandKey } from "@paperboatlab/ui";
import { isRef } from "@paperboatlab/ui/canvas";
import { useReactFlow, type NodeProps } from "@xyflow/react";
import { useContext, useRef, useState } from "react";
import { NOTE } from "./drawn.ts";
import { Lock } from "./flowContexts.ts";
import type { BlockNode, Wire } from "./flowModel.ts";

/** Drawn as its text: a Note the station knows. One whose text a variable gives keeps its card, which shows which. */
export const isNote = ({ def, params, missing }: BlockNode["data"]) =>
  def.type === NOTE && !missing && !isRef(params.text);

export function Note({ id, data, selected }: NodeProps<BlockNode>) {
  const { updateNodeData } = useReactFlow<BlockNode, Wire>();
  const lock = useContext(Lock);
  const paper = useRef<HTMLDivElement>(null);
  const [was, setWas] = useState<string | null>(null); // its text before this writing; null: not writing
  const text = String(data.params.text ?? data.def.params[0]?.default ?? "");
  const write = (text: string) => updateNodeData(id, { params: { ...data.params, text } });
  return (
    <div
      ref={paper}
      className={`flow-note${selected ? " selected" : ""}${data.commented ? " commented" : ""}${was === null ? "" : " writing"}`}
      role={was === null ? "button" : undefined} // a key to write; while written, only paper around the field
      tabIndex={was === null ? 0 : -1}
      title={[data.comment, lock || "Double-click to write in it"].filter(Boolean).join("\n")}
      onDoubleClick={() => !lock && was === null && setWas(text)}
      onKeyDown={(e) => {
        if (e.key !== "Enter" || e.target !== e.currentTarget || lock) return;
        e.preventDefault(); // not a first empty line
        setWas(text);
      }}
    >
      {/* the text gives the paper its size, while it is written too: the field lies over it */}
      <div>{text ? `${text}\u200b` : was === null ? <i>Empty note</i> : "\u200b"}</div>
      {was !== null && (
        <textarea
          className="nodrag nowheel nokey"
          aria-label="Text of the note"
          autoFocus
          readOnly={!!lock}
          value={text}
          onFocus={(e) => e.currentTarget.select()}
          onChange={(e) => write(e.target.value)}
          onBlur={() => setWas(null)}
          onKeyDown={(e) => {
            if (composing(e) || (e.key !== "Escape" && !(e.key === "Enter" && commandKey(e)))) return;
            if (e.key === "Escape" && !lock) write(was);
            paper.current?.focus(); // the field loses the focus, and goes
          }}
        />
      )}
    </div>
  );
}
