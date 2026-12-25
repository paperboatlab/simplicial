// A block as Simplicial draws it on a flow, as an SVG for a page of the docs: the plate with its icon, its glyph or
// the value it holds, and its caption, or, for a block without a plate, its card (a Note: its text). The kit decides
// what is drawn (the icon's shapes, the ports' places, the caption's words, the colours), so a drawing can't drift from
// the app's. One thing is the page's own: a picture has no hover, so each port's name stands beside its dot. A file for
// each theme, as an <img> can't read the page's stylesheet.
import fs from "node:fs";
import { createRequire } from "node:module";
import {
  blockTag,
  type BlockDef,
  captionValue,
  type IconDef,
  iconNodes,
  iconValid,
  inForm,
  type ParamValue,
  placePorts,
  plateCaption,
  plateSize,
  PlateValue,
  plateValue,
  type PortDef,
  portOffset,
  sideLength,
  signOf,
} from "@paperboatlab/ui/canvas";
import { createElement } from "react";
import { renderToStaticMarkup } from "react-dom/server";
import { NOTE, SAMPLE_VALUE } from "../src/flow/drawn.ts";
import type { CatalogBlock } from "./toolkitDocs.ts";

/** A theme's colours: `value` is a style value with its tokens (`var(--line)`) replaced by what they are in it. */
export type Theme = { name: "light" | "dark"; value: (css: string) => string };

/** Simplicial's two themes, from the kit's stylesheet: `:root`, then `.theme-light` or `.theme-dark`, then the app's
 *  accent in it. A token the kit no longer has fails. */
export function themes(tokens: string): Theme[] {
  const css = tokens.replace(/\/\*[\s\S]*?\*\//g, "");
  const all = new Map<string, string>();
  const read = (into: Map<string, string>, body: string) => {
    for (const m of body.matchAll(/(--[\w-]+)\s*:\s*([^;]+);/g)) into.set(m[1], m[2].trim());
  };
  for (const m of css.matchAll(/(?:^|\n):root\s*\{([^}]*)\}/g)) read(all, m[1]);
  return (["light", "dark"] as const).map((name) => {
    const vars = new Map(all);
    let own = 0;
    for (const m of css.matchAll(/([^{}]+)\{([^{}]*)\}/g))
      for (const s of m[1].split(",").map((x) => x.trim()))
        if (s === `.theme-${name}` || s === `:root[data-app="simplicial"] .theme-${name}`) {
          read(vars, m[2]);
          own++;
        }
    if (own < 2) throw new Error(`the kit's tokens.css has no .theme-${name} with Simplicial's accent`);
    const value = (v: string): string =>
      v.replace(/var\((--[\w-]+)(?:,\s*((?:[^()]|\([^()]*\))*))?\)/g, (_, k: string, or?: string) => {
        const at = vars.get(k) ?? or;
        if (at === undefined) throw new Error(`the kit's tokens.css has no ${k}`);
        return value(at);
      });
    return { name, value };
  });
}

/** The two themes of the installed @paperboatlab/ui. */
export const kitThemes = (): Theme[] =>
  themes(fs.readFileSync(createRequire(import.meta.url).resolve("@paperboatlab/ui/tokens.css"), "utf8"));

const esc = (s: unknown) =>
  String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]!);
const n = (v: number) => String(Math.round(v * 100) / 100);

/** The catalog's block as the kit's definition: what a catalog leaves out, filled in. */
export function defOf(b: CatalogBlock): BlockDef {
  const port = (p: { type?: string }) => ({ ...p, type: p.type ?? "signal" });
  return {
    ...b,
    label: b.label || b.type,
    kind: b.kind ?? "function",
    inputs: (b.inputs ?? []).map(port),
    outputs: (b.outputs ?? []).map(port),
    params: b.params ?? [],
  } as BlockDef;
}

/** A block's params at their defaults. */
export const defaults = (def: BlockDef): Record<string, ParamValue> =>
  Object.fromEntries(def.params.map((p) => [p.id, p.default]));

/** The block with the ports its default params give it. */
export const atDefaults = (b: CatalogBlock) => inForm(defOf(b), defaults(defOf(b)));

// Text sizes, in px, and about how wide a letter is of them: in a picture the page's fonts aren't there, so a little
// more than the kit's own faces need.
const SMALL = 12,
  NAME = 13,
  GLYPH = 17,
  EM = 0.62;
const wide = (s: string, size: number) => [...s].length * size * EM;

type Draw = {
  text: (
    x: number,
    y: number,
    s: string,
    o?: { size?: number; fill?: string; anchor?: string; sans?: boolean; bold?: number },
  ) => string;
  value: (css: string) => string;
};

/** A dot on a block's edge at `x`, and the mark beside it that says which way the signal goes (the kit's canvas.css):
 *  a step's port is a filled square. */
function port(d: Draw, p: PortDef, x: number, y: number, side: "left" | "right"): string {
  const ink = d.value("var(--line-ink)");
  const at = side === "left" ? x - 9.5 : x + 5.5;
  const dot =
    p.type === "step"
      ? `<rect x="${n(x - 4.5)}" y="${n(y - 4.5)}" width="9" height="9" rx="1" fill="${ink}"/>`
      : `<circle cx="${n(x)}" cy="${n(y)}" r="3.25" fill="${d.value("var(--surface-raised)")}" stroke="${ink}" stroke-width="1.5"/>`;
  return `${dot}<path d="M${n(at)},${n(y - 3)}l4,3l-4,3z" fill="${ink}"/>`;
}

/** A value as the kit draws it on the plate that holds it, its styles as values. */
const valueArt = (d: Draw, value: ReturnType<typeof plateValue>) =>
  renderToStaticMarkup(createElement(PlateValue, { value }))
    .replace(/ (?:class|aria-hidden)="[^"]*"/g, "")
    .replace(/="([^"]*var\([^"]*)"/g, (_, v: string) => `="${esc(d.value(v))}"`);

/** The shapes of a block's icon, their colours as values. */
const iconArt = (d: Draw, icon: IconDef, def: BlockDef, params: Record<string, ParamValue>) =>
  iconNodes(icon, def.type, (s) => captionValue(s, { live: SAMPLE_VALUE, ...params }))!
    .map(({ tag, attrs, text }) => {
      const a = Object.entries(attrs)
        .filter(([k, v]) => !(k === "stroke-dasharray" && v === "none"))
        .map(([k, v]) => ` ${k}="${esc(d.value(String(v)))}"`);
      return text === undefined ? `<${tag}${a.join("")}/>` : `<${tag}${a.join("")}>${esc(text)}</${tag}>`;
    })
    .join("");

type Box = { x: number; y: number; w: number; h: number; body: string };

// Room left of a plate, for a port name of three letters: in a column of drawings the plates stand under each other.
const LEFT = 37;

/** The plate: the icon or glyph, the ports with their names, and under it the caption. */
function plate(d: Draw, def: BlockDef, params: Record<string, ParamValue>): Box {
  const icon = iconValid(def.view?.icon) ? def.view?.icon : undefined;
  const { left, right } = placePorts(def, undefined);
  const least = icon ? plateSize(icon) : { w: 64, h: 56 };
  const w = least.w,
    h = sideLength(Math.max(left.length, right.length), least.h - 2) + 2;
  const out = [
    `<rect x="0.5" y="0.5" width="${w - 1}" height="${h - 1}" rx="${parseFloat(d.value("var(--radius-md)"))}" fill="${d.value("var(--surface-raised)")}" stroke="${d.value("var(--line-strong)")}"/>`,
  ];
  // the value the plate holds (Constant's): drawn in the icon's place, and in the caption only what the plate cuts
  const held = def.params.find((p) => p.id === def.view?.shows);
  const face =
    held &&
    plateValue(held, params[held.id], [
      ...(left.length ? (["left"] as const) : []),
      ...(right.length ? (["right"] as const) : []),
    ]);
  const top = (h - least.h) / 2;
  if (face) out.push(`<g transform="translate(${n((w - 64) / 2)} ${n(top)})">${valueArt(d, face)}</g>`);
  else if (icon) {
    const art = iconArt(d, icon, def, params);
    out.push(top ? `<g transform="translate(0 ${n(top)})">${art}</g>` : art);
  } else {
    const glyph = def.view?.glyph ? captionValue(def.view.glyph, params) : "const";
    const size = Math.min(GLYPH, (w - 12) / wide(glyph, 1));
    out.push(d.text(w / 2, h / 2 + size * 0.35, glyph, { size, anchor: "middle", bold: 500 }));
  }
  const room = { left: LEFT, right: 12 };
  for (const [side, list] of [
    ["left", left],
    ["right", right],
  ] as const)
    list.forEach((e, i) => {
      const y = 1 + portOffset(list.length, i, h - 2),
        x = side === "left" ? 0.5 : w - 0.5;
      out.push(port(d, e.port, x, y, side));
      const sign = e.dir === "in" ? signOf(def, params, i) : "";
      if (sign) out.push(d.text(6, y + 4.5, sign, { size: 12.5, bold: 600 }));
      room[side] = Math.max(room[side], wide(e.port.id, SMALL) + 14);
      const o = { fill: "var(--text-muted)", anchor: side === "left" ? "end" : "start" };
      out.push(d.text(side === "left" ? -14 : w + 14, y + 4, e.port.id, o));
    });
  const value = face ? (face.short ? face.text : "") : plateCaption(def, params);
  const cap = wide(def.label, SMALL) + (value ? 5 + wide(value, SMALL) : 0);
  const sans = esc(d.value("var(--font-sans)")),
    mono = esc(d.value("var(--font-mono)"));
  out.push(
    `<text x="${n(w / 2)}" y="${h + 17}" text-anchor="middle" font-size="${SMALL}"><tspan font-family="${sans}" fill="${d.value("var(--text-muted)")}">${esc(def.label)}</tspan>${value ? `<tspan dx="5" font-family="${mono}" fill="${d.value("var(--text)")}">${esc(value)}</tspan>` : ""}</text>`,
  );
  const [l, r] = [room.left, room.right].map((side) => Math.ceil(Math.max(side, (cap - w) / 2)) + 2);
  return { x: -l, y: -1, w: l + w + r, h: h + 24, body: out.join("") };
}

const HEAD = 28,
  ROW = 16,
  WELL = 72,
  SIGN = 38; // the height of its faint sign

/** The card: the head with the name and what kind of block it is, a row for each port with the block's sign faint
 *  between them, a well for each param. */
function card(d: Draw, def: BlockDef, params: Record<string, ParamValue>): Box {
  const step = [...def.inputs, ...def.outputs].some((p) => p.type === "step");
  const tag = blockTag({ kind: def.kind, step });
  const shown = def.params.map((p) => {
    const v = params[p.id];
    const text = typeof v === "boolean" ? (v ? "on" : "off") : String(v).replace(/^-(?=\d)/, "−");
    return { id: p.id, text, unit: "unit" in p ? (p.unit ?? "") : "" };
  });
  const well = Math.max(WELL, ...shown.map((p) => Math.min(150, wide(p.text, SMALL) + 12)));
  const units = Math.max(0, ...shown.map((p) => (p.unit ? wide(p.unit, SMALL) + 6 : 0)));
  const rows = Math.max(def.inputs.length, def.outputs.length);
  const w = Math.ceil(
    Math.max(
      176,
      wide(def.label, NAME) + wide(tag, SMALL) + 30,
      ...shown.map((p) => wide(p.id, SMALL) + well + units + 30),
      ...Array.from({ length: rows }, (_, i) =>
        [def.inputs[i], def.outputs[i]].reduce((a, p) => a + (p ? wide(p.id, SMALL) : 0), 40),
      ),
    ),
  );
  const body = Math.max(54, rows * ROW + 8),
    h = HEAD + body + (shown.length ? shown.length * 24 + 10 : 0);
  const line = d.value(step ? "var(--line-ink)" : "var(--line-strong)"),
    rule = d.value("var(--line)");
  const out = [
    `<rect x="0.5" y="0.5" width="${w - 1}" height="${h - 1}" rx="${parseFloat(d.value("var(--radius-md)"))}" fill="${d.value("var(--surface-raised)")}" stroke="${line}"/>`,
    `<path d="M1,${HEAD - 0.5}H${w - 1}" stroke="${step ? line : rule}"/>`,
    d.text(10, 19, def.label, { size: NAME, sans: true, bold: 600 }),
    d.text(w - 9, 18.5, tag, { fill: "var(--text-muted)", anchor: "end" }),
  ];
  const icon = iconValid(def.view?.icon) ? def.view.icon : undefined;
  if (icon) {
    const names = (ports: PortDef[]) => 10 + Math.max(0, ...ports.map((p) => wide(p.id, SMALL)));
    const middle = (names(def.inputs) + w - names(def.outputs)) / 2;
    const size = plateSize(icon);
    const scale = SIGN / size.h;
    out.push(
      `<g opacity="0.3" transform="translate(${n(middle - (size.w * scale) / 2)} ${n(HEAD + (body - SIGN) / 2)}) scale(${n(scale)})">${iconArt(d, icon, def, params)}</g>`,
    );
  }
  for (const [side, ports] of [
    ["left", def.inputs],
    ["right", def.outputs],
  ] as const)
    ports.forEach((p, i) => {
      const y = HEAD + body / 2 + (i - (rows - 1) / 2) * ROW,
        left = side === "left";
      out.push(port(d, p, left ? 0.5 : w - 0.5, y, side));
      out.push(d.text(left ? 10 : w - 10, y + 4, p.id, { anchor: left ? "start" : "end" }));
    });
  if (shown.length) out.push(`<path d="M1,${HEAD + body + 0.5}H${w - 1}" stroke="${rule}"/>`);
  shown.forEach((p, i) => {
    const y = HEAD + body + 6 + i * 24,
      x = w - 9 - units - well;
    const most = Math.floor((well - 12) / (SMALL * EM));
    const text = p.text.length > most ? `${p.text.slice(0, most - 1)}…` : p.text;
    out.push(
      d.text(10, y + 14, p.id, { fill: "var(--text-muted)", sans: true }),
      `<rect x="${n(x)}" y="${y}" width="${n(well)}" height="20" rx="${parseFloat(d.value("var(--radius-sm)"))}" fill="${d.value("var(--surface-well)")}"/>`,
      d.text(x + well - 6, y + 14, text, { anchor: "end" }),
      p.unit ? d.text(x + well + 6, y + 14, p.unit, { fill: "var(--text-muted)" }) : "",
    );
  });
  return { x: -11, y: -1, w: w + 22, h: h + 2, body: out.join("") };
}

/** A Note: its text on paper (flow/Note.tsx), its first words here. */
function note(d: Draw, def: BlockDef, params: Record<string, ParamValue>): Box {
  const text = String(params[def.params[0]?.id] ?? "");
  const w = Math.max(64, Math.ceil(wide(text, NAME)) + 22),
    h = 37;
  const paper = `<rect x="0.5" y="0.5" width="${w - 1}" height="${h - 1}" rx="${parseFloat(d.value("var(--radius-md)"))}" fill="${d.value("var(--surface-raised)")}" stroke="${d.value("var(--line-strong)")}"/>`;
  return { x: -1, y: -1, w: w + 2, h: h + 2, body: paper + d.text(11, 23, text, { size: NAME, sans: true }) };
}

// drawn a little larger than on the canvas, where a page's text is larger too
const SCALE = 1.25;

/** Whether the app draws the block as a plate (its view asks for one, and no port is a step's), as flow/Block.tsx. */
export const hasPlate = (def: BlockDef) =>
  (!!def.view?.compact || iconValid(def.view?.icon)) && ![...def.inputs, ...def.outputs].some((p) => p.type === "step");

/** The block at its default params, in one theme. */
export function blockSvg(b: CatalogBlock, theme: Theme): string {
  const def = atDefaults(b),
    params = defaults(def);
  const draw: Draw = {
    value: theme.value,
    text: (x, y, s, o = {}) =>
      `<text x="${n(x)}" y="${n(y)}" font-family="${esc(theme.value(o.sans ? "var(--font-sans)" : "var(--font-mono)"))}" font-size="${n(o.size ?? SMALL)}"${o.bold ? ` font-weight="${o.bold}"` : ""}${o.anchor && o.anchor !== "start" ? ` text-anchor="${o.anchor}"` : ""} fill="${theme.value(o.fill ?? "var(--text)")}">${esc(s)}</text>`,
  };
  const face = def.type === NOTE ? note : hasPlate(def) ? plate : card;
  const { x, y, w, h, body } = face(draw, def, params);
  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="${n(x)} ${n(y)} ${n(w)} ${n(h)}" width="${n(w * SCALE)}" height="${n(h * SCALE)}" role="img" aria-label="${esc(`The ${def.label} block`)}">${body}</svg>`;
}
