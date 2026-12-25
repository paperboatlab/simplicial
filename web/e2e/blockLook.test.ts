// End to end: every built-in block as the page draws it, in each of its forms, turned, mirrored and as its card: no
// sign, name or drawing leaves its plate or lies over another, none is empty or faint in either theme, what is written
// stays upright, and the drawing in quick add is whole and the block's own.
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { BlockDef, ParamValue } from "../src/protocol.ts";
import { FORM_WORDS } from "../src/searchWords.ts";
import { BUILD, missing, startApp, tempDir, testEnv } from "./harness.ts";

const PACKAGES = ["base", "math", "signal", "continuous", "discrete", "list", "string", "step", "board", "group"];

/** The catalog of a station that imports every built-in package, as the page gets it. */
function catalog(tmp: string): BlockDef[] {
  const descriptor = path.join(tmp, "every.toml");
  fs.writeFileSync(descriptor, `domain = "every"\nimport = ${JSON.stringify(PACKAGES)}\n`);
  const json = execFileSync(path.join(BUILD, "tools/paperboat-catalog"), [descriptor], { encoding: "utf8" });
  return (JSON.parse(json) as { blocks: BlockDef[] }).blocks;
}

/** A block in one of its forms, its first one placed as it comes. */
type Shown = { key: string; def: BlockDef; form?: string };

const LONG_TEXT = "pendulum_angular_velocity";
/** A value longer than most for each setting. */
function longValue(def: BlockDef, p: BlockDef["params"][number]): ParamValue {
  if (p.id === def.ports_from && p.id === "signs") return "+-+-+-";
  if (p.id === "names") return "position velocity acceleration";
  if (p.id === def.series_from) return "position velocity acceleration";
  if (p.id === "f") return "A*sin(2*pi*t) + B*cos(t) + offset";
  if (p.id === "num" || p.id === "den") return "1 0.25 -12.5 3.75 1.125";
  if (p.id === "template") return "Speed {speed} m/s at {time} s, {state}";
  if (p.id === "inputs" || p.id === "paths") return 6;
  switch (p.type) {
    case "number":
      return -12345.6789;
    case "boolean":
      return false;
    case "enum":
      return p.id === "form" ? p.default : p.options.reduce((a, b) => (b.length > a.length ? b : a));
    case "matrix":
      return "1 0 0 0.25; 0 1 0 -0.5; 0 0 1 0.75; -1.5 2.25 3 4";
    case "key":
      return "ControlRight";
    default:
      return LONG_TEXT;
  }
}

/** What feeds an input of a type, and what takes an output. */
const SOURCES: Record<string, [string, string, object?]> = {
  step: ["start", "next"],
  numbers: ["series", "y"],
  vector: ["series", "y"],
  points: ["points", "points"],
  text: ["constant", "y", { form: "text" }],
};

/** A flow with a row for each block: just placed, turned, mirrored, as its card, wired on every port, and with long
 *  values. */
function flowOf(rows: Shown[]) {
  const nodes: object[] = [],
    edges: object[] = [];
  let y = 0;
  rows.forEach(({ def, form }, i) => {
    const own: Record<string, ParamValue> = form ? { form } : {};
    const long = { ...Object.fromEntries(def.params.map((p) => [p.id, longValue(def, p)])), ...own };
    const { inputs, outputs } = def.forms?.find((f) => f.name === form) ?? def;
    const put = (id: string, type: string, x: number, dy = 0, params: object = {}, more: object = {}) =>
      nodes.push({ id: `r${i}-${id}`, type, pos: [x, y + dy], params, ...more });
    const [ins, outs] = [inputs, outputs].map((ports) => ports.map((p) => p.id));
    put("placed", def.type, 0, 0, own);
    put("turned", def.type, 1700, 0, own, { rotation: 270, ports: { top: ins, bottom: outs } });
    put("mirrored", def.type, 1950, 0, own, { mirror: true, ports: { left: outs, right: ins } });
    put("card", def.type, 2200, 28, own, { unfolded: true });
    put("wired", def.type, 600, 0, own);
    put("long", def.type, 1300, 0, long);
    inputs.forEach((p, n) => {
      const [type, port, params] = SOURCES[p.type] ?? ["constant", "y"];
      put(`feed${n}`, type, 350, 76 * n, params);
      edges.push({ from: [`r${i}-feed${n}`, port], to: [`r${i}-wired`, p.id] });
    });
    outputs.forEach((p, n) => {
      const [type, port] = p.type === "step" ? ["stop", "in"] : ["display", "in"];
      put(`sink${n}`, type, 950, 76 * n);
      edges.push({ from: [`r${i}-wired`, p.id], to: [`r${i}-sink${n}`, port] });
    });
    y += 120 + Math.max(76 * Math.max(inputs.length, outputs.length), 27 * def.params.length);
  });
  return { paperboat: 1, station: { name: "scratchpad" }, flow: { nodes, edges } };
}

test("every built-in block is drawn whole", { skip: missing, timeout: 200_000 }, async () => {
  const tmp = tempDir("look");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  const rows = catalog(tmp)
    .filter((b) => PACKAGES.includes(b.group ?? ""))
    .flatMap((def): Shown[] =>
      (def.forms?.map((f) => f.name) ?? [undefined]).map((form) => ({
        key: `${def.group}/${def.type}${form ? `, ${form}` : ""}`,
        def,
        form,
      })),
    );
  // the canvas draws only the blocks on view: as many rows as fit in one tall window
  const PER = 14;
  const parts = Array.from({ length: Math.ceil(rows.length / PER) }, (_, n) => rows.slice(n * PER, (n + 1) * PER));
  parts.forEach((part, n) => fs.writeFileSync(path.join(folder, `look${n}.psf`), JSON.stringify(flowOf(part))));
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { page } = app;
  const said: string[] = [];
  try {
    for (const [n, part] of parts.entries()) {
      await page.cmd("Emulation.setDeviceMetricsOverride", {
        width: 2600,
        height: 5000,
        deviceScaleFactor: 1,
        mobile: false,
      });
      await page.cmd("Page.navigate", { url: app.url(`look${n}.psf`) });
      await page.until(
        "the blocks",
        `document.querySelectorAll(".react-flow__node[data-id$='-long']").length === ${part.length} &&
         [...document.querySelectorAll(".react-flow__node")].every((e) => e.style.visibility !== "hidden")`,
        40_000,
      );
      // in true size, whatever zoom fits the flow
      await page.run(`document.head.appendChild(Object.assign(document.createElement("style"), {
        textContent: ".react-flow__viewport { transform: none !important; }" }))`);
      await page.settled();
      const keys = JSON.stringify(part.map((s) => s.key));
      said.push(...(await page.run<string[]>(`(${faults.toString()})(${keys})`)));
      for (const theme of ["light", "dark"]) {
        await page.run(`document.documentElement.dataset.theme = "${theme}"`);
        await page.settled();
        said.push(...(await page.run<string[]>(`(${faint.toString()})(${keys}, "${theme}")`)));
      }
    }

    // the block drawn in quick add's line of help
    await page.run(`document.activeElement?.blur()`);
    await page.key("/", "Slash", 191);
    await page.until("quick add", `document.querySelector(".search.at input")`);
    for (const { key, def, form } of rows) {
      // a block has one row, or one for each form people know by a name of its own (Constant's Number, Text, …)
      const named = form && FORM_WORDS[def.type]?.[form];
      if (form && !named && form !== def.forms![0].name) continue;
      const name = named ? form[0].toUpperCase() + form.slice(1) : def.label;
      await page.run(`document.querySelector(".search input").select()`);
      await page.cmd("Input.insertText", { text: name });
      await page.settled();
      // down to the block's own row, where another's comes first
      const own = `(() => { const r = [...document.querySelectorAll(".search-row")].find((r) => r.getAttribute("aria-selected") === "true");
        return !!r?.children[1]?.textContent.startsWith(${JSON.stringify(name)}) && (r.closest("[data-group]")?.dataset.group ?? "${def.group}") === "${def.group}"; })()`;
      for (let i = 0; i < 12 && !(await page.run<boolean>(own)); i++) await page.key("ArrowDown", "ArrowDown", 40);
      if (await page.run<boolean>(own))
        said.push(...(await page.run<string[]>(`(${cutDrawing.toString()})(${JSON.stringify(key)})`)));
      else said.push(`${key}: quick add doesn't find it by "${name}"`);
    }
    assert.deepEqual(page.errors, []);
    assert.deepEqual(said, []);
  } finally {
    await app.stop();
  }
});

/** Run in the page: what is wrong with the plates and the cards, in words. */
function faults(keys: string[]): string[] {
  const out: string[] = [];
  /** Where a plate's words stand to its first one. */
  const words = (plate: Element | null | undefined) => {
    const all = [...(plate?.querySelectorAll(":scope > svg text, :scope > div svg text") ?? [])];
    const [first] = all.map((t) => t.getBoundingClientRect());
    return all
      .map((t) => {
        const b = t.getBoundingClientRect();
        return `${t.textContent} ${Math.round(b.x - first.x)},${Math.round(b.y - first.y)}`;
      })
      .join("; ");
  };
  for (const node of document.querySelectorAll<HTMLElement>(".react-flow__node")) {
    const [, row, state] = /^r(\d+)-(placed|turned|mirrored|card|wired|long)$/.exec(node.dataset.id ?? "") ?? [];
    if (!row) continue;
    const say = (what: string) => out.push(`${keys[Number(row)]}, ${state}: ${what}`);
    const plate = node.querySelector<HTMLElement>(".plate");
    if (!plate) {
      // a card: its sign stands faint between its ports' names
      const body = node.querySelector(".port-rows"),
        sign = body?.querySelector(":scope > .glyph text, :scope > .card-drawing > svg")?.getBoundingClientRect();
      if (!sign && keys[Number(row)].startsWith("step/")) say("no sign on its card");
      if (!sign || !body) continue;
      const room = body.getBoundingClientRect();
      if (sign.top < room.top - 0.5 || sign.bottom > room.bottom + 0.5) say("its sign leaves the ports' rows");
      for (const port of body.querySelectorAll<HTMLElement>(".port")) {
        const name = document.createRange();
        name.selectNodeContents(port);
        const b = name.getBoundingClientRect();
        if (b.left < sign.right && sign.left < b.right && b.top < sign.bottom && sign.top < b.bottom)
          say(`its sign is over the port name "${port.textContent}"`);
      }
      continue;
    }
    if (state === "turned" || state === "mirrored") {
      const upright = words(document.querySelector(`.react-flow__node[data-id="r${row}-placed"] .plate`));
      if (words(plate) !== upright) say(`its words stand at ${words(plate)}, upright they are at ${upright}`);
    }
    const p = plate.getBoundingClientRect();
    const drawn = plate.querySelector<SVGSVGElement>(":scope > svg, :scope > div > svg");
    const parts = drawn ? [...drawn.querySelectorAll<SVGGraphicsElement>("*")] : [];
    if (!parts.some((e) => e.getBoundingClientRect().width + e.getBoundingClientRect().height > 1))
      say("nothing drawn");
    const clip = drawn?.getBoundingClientRect();
    for (const e of parts) {
      const b = e.getBoundingClientRect();
      const word = e.textContent ? `"${e.textContent}"` : e.tagName;
      const over = (r: DOMRect) => Math.max(r.left - b.left, b.right - r.right, r.top - b.top, b.bottom - r.bottom);
      if (over(p) > 0.5) say(`${word} leaves the plate by ${over(p).toFixed(1)} px`);
      else if (clip && e.tagName === "text" && Math.max(clip.left - b.left, b.right - clip.right) > 0.5)
        say(`${word} is cut at the sides by ${Math.max(clip.left - b.left, b.right - clip.right).toFixed(1)} px`);
      for (const sign of plate.querySelectorAll(".plate-sign")) {
        const s = sign.getBoundingClientRect();
        if (e.tagName === "text" && b.left < s.right && s.left < b.right && b.top < s.bottom && s.top < b.bottom)
          say(`${word} is over the port name "${sign.textContent}"`);
      }
    }
    const value = node.querySelector<HTMLElement>(".plate-val");
    const cap = node.querySelector<HTMLElement>(".plate-cap");
    if (cap && cap.getBoundingClientRect().width > 177)
      say(`its caption is ${Math.round(cap.getBoundingClientRect().width)} px wide: "${cap.textContent}"`);
    if (value && /^[\s…·[\]()]*$/.test(value.textContent ?? "")) say(`its value reads "${value.textContent}"`);
  }
  return out;
}

/** Run in the page: words under 4.5:1 and lines under 3:1 on what is behind them, in the theme it has now. */
function faint(keys: string[], theme: string): string[] {
  const out: string[] = [];
  const pixel = document.createElement("canvas").getContext("2d", { willReadFrequently: true })!;
  const rgba = (color: string, under?: number[]) => {
    pixel.clearRect(0, 0, 1, 1);
    if (under) (pixel.fillStyle = `rgb(${under.slice(0, 3).join()})`), pixel.fillRect(0, 0, 1, 1);
    pixel.fillStyle = color;
    pixel.fillRect(0, 0, 1, 1);
    return [...pixel.getImageData(0, 0, 1, 1).data];
  };
  const light = (c: number[]) =>
    c.slice(0, 3).reduce((sum, v, i) => {
      const x = v / 255;
      return sum + [0.2126, 0.7152, 0.0722][i] * (x <= 0.04045 ? x / 12.92 : ((x + 0.055) / 1.055) ** 2.4);
    }, 0);
  const ratio = (a: number[], b: number[]) => {
    const [x, y] = [light(a), light(b)];
    return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05);
  };
  for (const node of document.querySelectorAll<HTMLElement>(".react-flow__node")) {
    const [, row] = /^r(\d+)-placed$/.exec(node.dataset.id ?? "") ?? [];
    const plate = row ? node.querySelector<HTMLElement>(".plate") : null;
    if (!plate) continue;
    const ground = rgba(getComputedStyle(plate).backgroundColor);
    const filled: { box: DOMRect; color: number[] }[] = [];
    let words = 9,
      lines = 0;
    for (const e of plate.querySelectorAll<SVGGraphicsElement>(":scope > svg *, :scope > div svg *")) {
      const [style, b] = [getComputedStyle(e), e.getBoundingClientRect()];
      if (e.tagName === "g" || e.tagName === "svg" || !(b.width + b.height)) continue;
      const [x, y] = [b.x + b.width / 2, b.y + b.height / 2];
      const behind =
        filled.findLast(({ box }) => box.left <= x && x <= box.right && box.top <= y && y <= box.bottom)?.color ??
        ground;
      const seen = (color: string) => ratio(rgba(color, behind), behind);
      if (e.tagName === "text") words = Math.min(words, seen(style.fill));
      // a drawing may have quiet parts (an axis): its strongest line counts
      else lines = Math.max(lines, ...[style.stroke, style.fill].filter((c) => c !== "none").map(seen));
      if (e.tagName !== "text" && style.fill !== "none") filled.push({ box: b, color: rgba(style.fill, behind) });
    }
    if (words < 4.5) out.push(`${keys[Number(row)]}, ${theme}: a word at ${words.toFixed(1)}:1`);
    if (lines && lines < 3) out.push(`${keys[Number(row)]}, ${theme}: its strongest line at ${lines.toFixed(1)}:1`);
  }
  return out;
}

/** Run in the page: what is cut or misplaced in quick add's drawing of the picked block, in words. */
function cutDrawing(key: string): string[] {
  if (key === "base/comment")
    return document.querySelector(".search-help .flow-note")?.textContent ? [] : [`${key}, in quick add: no text`];
  const drawing = document.querySelector<SVGSVGElement>(".search-help .block-drawing");
  if (!drawing) return [`${key}: no drawing in quick add`];
  if (drawing.querySelector(".pb-icon")) return [`${key}, in quick add: no sign of its own`];
  const [all, plate] = [drawing, drawing.querySelector(":scope > rect")!].map((e) => e.getBoundingClientRect());
  const out: string[] = [];
  const past = (r: DOMRect, b: DOMRect) =>
    Math.max(r.left - b.left, b.right - r.right, r.top - b.top, b.bottom - r.bottom);
  for (const t of drawing.querySelectorAll(":scope > g > text"))
    if (past(all, t.getBoundingClientRect()) > 0.5) out.push(`${key}, in quick add: "${t.textContent}" is cut`);
  for (const e of drawing.querySelectorAll<SVGGraphicsElement>(":scope > svg *, :scope > svg")) {
    const by = past(plate, e.getBoundingClientRect());
    if (by > 0.5)
      out.push(
        `${key}, in quick add: ${e.textContent ? `"${e.textContent}"` : e.tagName} leaves the plate by ${by.toFixed(1)} px`,
      );
  }
  const sign = drawing.querySelector(":scope > svg .glyph text, :scope > svg.glyph text");
  if (sign && sign.getBoundingClientRect().height > 30) out.push(`${key}, in quick add: its sign is drawn too large`);
  return out;
}
