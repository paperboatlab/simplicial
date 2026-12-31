// A block drawn on its own, as on the canvas: `Plate` is what stands on its plate (the block library), `BlockMark` its
// sign (a search row), and `BlockDrawing` the plate with its ports by name (the line of help in Ctrl K and quick add).
import { Icon } from "@paperboatlab/ui";
import { BlockIcon, Glyph, captionValue, PlateValue, plateValue } from "@paperboatlab/ui/canvas";
import { useEffect } from "react";
import type { BlockDef, ParamValue, PortDef } from "../protocol.ts";
import { NOTE, SAMPLE_VALUE } from "./drawn.ts";
import { inForm } from "./flowModel.ts";

const PLATE = { w: 64, h: 56 };
/** A sign's own box in the plate, as the canvas has it; a kind's icon stands in one too. */
const SIGN = { w: 54, h: 30 };
/** A letter of a port's name, in px, a little more than the widest names need. */
const LETTER = 6.4;

/** A block to draw: its def, and the params it is added with where they aren't its defaults. */
type Drawn = { def: BlockDef; params?: Record<string, ParamValue> };
const valuesOf = (def: BlockDef, params: Record<string, ParamValue> = {}): Record<string, ParamValue> => ({
  ...Object.fromEntries(def.params.map((p) => [p.id, p.default])),
  ...params,
});

/** The block's sign: its icon, else its glyph; a card-only block, its kind's icon. */
function Sign({ def: given, params }: Drawn) {
  const def = inForm(given, params ?? {});
  const v = def.view;
  const fill = (t: string) => captionValue(t, { live: SAMPLE_VALUE, ...valuesOf(def, params) });
  return v?.icon ? (
    <BlockIcon icon={v.icon} type={def.type} fill={fill} />
  ) : v?.glyph ? (
    <Glyph name={fill(v.glyph)} />
  ) : (
    <Icon name={def.kind === "monitor" ? "a-board" : "a-flow"} />
  );
}

/** The value a block shows on its plate itself, if it does. */
function held({ def: given, params }: Drawn) {
  const def = inForm(given, params ?? {});
  const p = def.params.find((x) => x.id === def.view?.shows);
  return p && <PlateValue value={plateValue(p, params?.[p.id], ["right"])} />;
}

/** The block's plate as the canvas draws it. */
export const Plate = (drawn: Drawn) => held(drawn) ?? <Sign {...drawn} />;

/** The block's sign as a search row's icon: a value can't be read that small. */
export function BlockMark(drawn: Drawn) {
  return (
    <svg viewBox={`0 0 ${PLATE.w} ${PLATE.h}`} width="22" height="20" aria-hidden="true">
      <Sign {...drawn} />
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
export function BlockDrawing({ def: given, params }: Drawn) {
  const def = inForm(given, params ?? {});
  if (def.type === NOTE) return <span className="flow-note">{String(valuesOf(def, params).text)}</span>;
  const w = PLATE.w * (def.view?.icon?.w ?? 1);
  // an icon is as large as the plate, a sign has a box of its own in it
  const box = def.view?.icon ? { w, h: PLATE.h } : SIGN;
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
  // as wide as its ports' names on each side, so none is cut
  const side = (ports: PortDef[]) => 26 + Math.ceil(LETTER * Math.max(0, ...ports.map((p) => p.id.length)));
  const [left, right] = [side(def.inputs), side(def.outputs)];
  return (
    <svg className="block-drawing" width={left + w + right} height="58" viewBox={`${-left} -1 ${left + w + right} 58`}>
      <rect width={w} height={PLATE.h} rx="8" />
      {held({ def: given, params }) ?? (
        <svg x={(w - box.w) / 2} y={(PLATE.h - box.h) / 2} width={box.w} height={box.h}>
          <Sign def={given} params={params} />
        </svg>
      )}
      {def.inputs.map((p, i) => port(p, i, def.inputs.length, false))}
      {def.outputs.map((p, i) => port(p, i, def.outputs.length, true))}
    </svg>
  );
}
