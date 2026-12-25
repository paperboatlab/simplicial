// A block drawn on its own, as on the canvas: `Plate` is its icon alone (the block library, a search row), and
// `BlockDrawing` the plate with its ports by name (the line of help in Ctrl K and quick add).
import { Icon } from "@paperboatlab/ui";
import { BlockIcon, Glyph, captionValue } from "@paperboatlab/ui/canvas";
import { useEffect } from "react";
import type { BlockDef, ParamValue, PortDef } from "../protocol.ts";

const PLATE = { w: 64, h: 56 };

/** The block's plate as the canvas draws it: its icon, else its glyph; a card-only block, its kind's icon. */
export function Plate({ def }: { def: BlockDef }) {
  const defaults = Object.fromEntries(def.params.map((p) => [p.id, p.default])) as Record<string, ParamValue>;
  const v = def.view;
  return v?.icon ? (
    <BlockIcon icon={v.icon} type={def.type} fill={(t) => captionValue(t, defaults)} />
  ) : v?.glyph ? (
    <Glyph name={captionValue(v.glyph, defaults)} />
  ) : (
    <Icon name={def.kind === "monitor" ? "a-board" : "a-flow"} />
  );
}

/** The plate as a search row's icon. */
export function BlockMark({ def }: { def: BlockDef }) {
  return (
    <svg viewBox={`0 0 ${PLATE.w} ${PLATE.h}`} width="22" height="20" aria-hidden="true">
      <Plate def={def} />
    </svg>
  );
}

/** Goes with a block's drawing in quick add: the kit's Search draws the highlighted row's alone, so this says which
 *  block is chosen, for F1. */
export function ChosenPage({ id, onChosen }: { id?: string; onChosen: (id?: string) => void }) {
  useEffect(() => {
    onChosen(id);
    return () => onChosen(undefined);
  }, [id, onChosen]);
  return null;
}

/** The block with its ports by name, as it lands on the canvas. */
export function BlockDrawing({ def }: { def: BlockDef }) {
  const w = PLATE.w * (def.view?.icon?.w ?? 1);
  const port = (p: PortDef, i: number, all: number, out: boolean) => {
    const y = (PLATE.h * (i + 1)) / (all + 1);
    return (
      <g key={`${out}${p.id}`}>
        <path d={out ? `M${w} ${y}h18` : `M-18 ${y}h18`} stroke="var(--line-ink)" />
        <circle cx={out ? w : 0} cy={y} r="3" fill="var(--text)" />
        <text x={out ? w + 22 : -22} y={y + 4} textAnchor={out ? "start" : "end"}>
          {p.id}
        </text>
      </g>
    );
  };
  return (
    <svg className="block-drawing" width={w + 100} height="58" viewBox={`-50 -1 ${w + 100} 58`}>
      <rect width={w} height={PLATE.h} rx="8" />
      <svg width={w} height={PLATE.h}>
        <Plate def={def} />
      </svg>
      {def.inputs.map((p, i) => port(p, i, def.inputs.length, false))}
      {def.outputs.map((p, i) => port(p, i, def.outputs.length, true))}
    </svg>
  );
}
