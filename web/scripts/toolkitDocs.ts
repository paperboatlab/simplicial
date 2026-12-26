// The toolkits' docs: a page for each block, made from the toolkit's catalog (what `paperboat-catalog` prints for a
// descriptor importing it) and the text beside the block's code (blockText.ts), with the block drawn as the app draws
// it (blockDrawing.ts). What the catalog knows is never typed by hand, so a page can't drift from the code, and a
// block, port or param without a text, or a text about one that isn't there, fails. Two things are made from them:
//
// toolkitHub: the toolkits' docs as a Malachite hub of their own (malachite#358), for the built-in and any other.
//   index.md                      the toolkits, in a toctree
//   <package>/index.md            the toolkit: its docs/index.md (or .rst), its blocks with their drawings
//   <package>/blocks/index.md     every block in one table and a toctree
//   <package>/blocks/<type>.md    the block, with <type>-light.svg, <type>-dark.svg and its example files
//   The paths are the Sphinx site's (`toolkits/<package>/blocks/<type>.html`), so pages keep their addresses.
//
// guideBlocks: the same pages in Simplicial's guide, docs/reference/blocks (docs:blocks), a block's with its help id.
//   index.md, <package>/index.md, <package>/<type>.md with its drawings and example files
//
// Pure but for `sourceOf` and the kit's stylesheet; toolkit-docs.ts writes the files.
import fs from "node:fs";
import path from "node:path";
import { blockHelp } from "../src/docs.ts"; // the app's help ids: it opens a page by its id
import { inForm } from "../src/flow/flowModel.ts"; // the app's, so a page has the ports the app shows
import { blockSvg, defaults, defOf, type Theme } from "./blockDrawing.ts";
import { blockText, type BlockText, type Line, sections } from "./blockText.ts";
import { rstToMarkdown } from "./rst.ts";

export type CatalogPort = {
  id: string;
  type?: string;
  unit?: string;
  dimension?: number;
  components?: { id: string; unit?: string }[];
  /** The parameter that shows the port while it is on. */
  if?: string;
};
export type CatalogParam = {
  id: string;
  type?: string;
  default?: unknown;
  options?: string[];
  unit?: string;
  /** The parameter that shows this one while it is on. */
  if?: string;
};
export type CatalogBlock = {
  type: string;
  label?: string;
  kind?: string;
  group?: string;
  description?: string;
  inputs?: CatalogPort[];
  outputs?: CatalogPort[];
  params?: CatalogParam[];
  ports_from?: string;
  inputs_from?: string;
  outputs_from?: string;
  series_from?: string;
  feedthrough?: boolean;
  elementwise?: boolean;
  flows?: string[];
  /** `params`, `view`: what a form has beside the block's own (Constant's `value`, in each type it holds). */
  forms?: { name: string; inputs: CatalogPort[]; outputs: CatalogPort[]; params?: CatalogParam[]; view?: unknown }[];
  view?: unknown;
};
export type Catalog = { blocks: CatalogBlock[] };

/** What stands beside a toolkit's code: its texts (`docs/index.md`, `<block>/doc.md`) and a block's example files. */
export type Source = {
  text: (file: string) => string | undefined;
  examples?: (block: string) => Map<string, string>;
};

/** A toolkit's source folder: `docs/index.md` or `docs/index.rst`, and each block's `doc.md` or `doc.rst` in the
 *  block's folder, or `docs/blocks/<block>.rst`. The blocks' folders are in the toolkit's own (a built-in one,
 *  engine/toolkit/src/<package>) or in its `src/<package>` (a repository of its own, engine/toolkit/<package>), whose
 *  reStructuredText becomes Markdown. A block's examples are the `.psf` and `.csv` files beside its text. */
export function sourceOf(dir: string): Source {
  const inner = path.join("src", path.basename(dir)),
    blocks = fs.existsSync(path.join(dir, inner)) ? inner : "";
  const read = (rel: string) => {
    const p = path.join(dir, rel);
    return fs.existsSync(p) ? fs.readFileSync(p, "utf8") : undefined;
  };
  const rst = (rel: string, level: number) => {
    const text = read(rel);
    return text === undefined ? undefined : rstToMarkdown(text, { level, file: path.join(dir, rel) });
  };
  return {
    text: (file) => {
      if (file === "docs/index.md") return read(file) ?? rst("docs/index.rst", 1);
      const block = path.dirname(file),
        at = path.join(blocks, block);
      return read(`${at}/doc.md`) ?? rst(`${at}/doc.rst`, 2) ?? rst(`docs/blocks/${block}.rst`, 2);
    },
    examples: (block) => {
      const at = path.join(dir, blocks, block);
      const names = fs.existsSync(at) ? fs.readdirSync(at).filter((f) => /\.(psf|csv)$/.test(f)) : [];
      return new Map(names.sort().map((f) => [f, fs.readFileSync(path.join(at, f), "utf8")]));
    },
  };
}

export type Toolkit = { name: string; catalog: Catalog; source?: Source };

/** Files by their path in the hub (or the folder), and their text. */
export type Files = Map<string, string>;

/** A toolkit's own blocks only: the catalog of a descriptor importing `name` also lists what every flow has (`group`'s
 *  inport and outport), documented with their own toolkit. */
export const blocksOf = (t: Toolkit) => t.catalog.blocks.filter((b) => (b.group ?? t.name) === t.name);
/** By the name people read, which isn't always the type: Zero-pole-gain is `zpk`. */
const byName = (blocks: CatalogBlock[]) =>
  blocks.toSorted((a, b) => (title(a).toLowerCase() < title(b).toLowerCase() ? -1 : 1));

// Markdown text from the catalog: nothing in it reads as markup
const md = (s: unknown) => String(s ?? "").replace(/([\\`*_[\]<>])/g, "\\$1");
// a heading's text as it is (the reader takes a note's title from it, escapes and all), on one line
const line = (s: string) => s.replace(/\s+/g, " ").trim();
const code = (s: string) => `\`${s.replace(/`/g, "'")}\``;
const table = (head: string[], rows: string[][]) =>
  [head, head.map((h) => (h ? "---" : ":---:")), ...rows]
    .map((r) => `| ${r.map((c) => c.replace(/\s*\n\s*/g, " ").replace(/(?<!\\)\|/g, "\\|")).join(" | ")} |`)
    .join("\n");
const toctree = (paths: string[], info = "toctree") =>
  `\`\`\`${info}\n${paths.map((p) => `[[${p}]]`).join("\n")}\n\`\`\``;
// for the guide's contents alone: the page doesn't draw it. The heading above it is its caption there
const hiddenToctree = (paths: string[]) => toctree(paths, "toctree hidden");
const title = (b: CatalogBlock) => line(b.label || b.type);

/** Where the pages are in the hub that is made, and how one of its texts links to a page of the guide. `help`: the help
 *  id of a block's page, by the block's type. */
type Place = {
  blocks: (toolkit: string) => string;
  index: (toolkit: string) => string;
  guide: (page: string, words: string) => string;
  help?: (type: string) => string;
};
const HUB: Place = {
  blocks: (t) => `${t}/blocks`,
  index: (t) => `${t}/index`,
  guide: (page, words) => `[${words}](pb:simplicial/${page})`,
};
/** The guide's folder of block pages, from its hub's root. */
export const GUIDE = "reference/blocks";
const IN_GUIDE: Place = {
  blocks: (t) => `${GUIDE}/${t}`,
  index: (t) => `${GUIDE}/${t}/index`,
  guide: (page, words) => `[[${page}|${words}]]`,
  help: blockHelp,
};

export type Options = {
  themes: Theme[];
  /** Every block has a text with its sections, and a line for each port and param: the built-in toolkits. Else a
   *  missing text is only missing on the page, and `report` hears of it. A text that names what isn't there fails
   *  either way. */
  strict?: boolean;
  report?: (file: string, missing: string) => void;
  /** The built-in toolkit of a block that isn't among those the pages are made for: linked to its page in the guide. */
  elsewhere?: (type: string) => string | undefined;
};

/** A port or a param, and the form of the block it is in, if only that one has it so. */
type Named = { id: string; form?: string };

/** Makes the pages of `toolkits` for one place, collecting what is wrong with their texts. */
class Pages {
  problems: string[] = [];
  private where = new Map<string, { toolkit: string; block: CatalogBlock }>();
  private texts = new Map<string, BlockText>();
  /** The files that aren't there: said once, not again for all that would be in them. */
  private none = new Set<string>();

  readonly toolkits: Toolkit[];
  readonly place: Place;
  readonly o: Options;

  constructor(toolkits: Toolkit[], place: Place, o: Options) {
    this.toolkits = toolkits;
    this.place = place;
    this.o = o;
    for (const t of toolkits) for (const block of blocksOf(t)) this.where.set(block.type, { toolkit: t.name, block });
  }

  missing(file: string, what: string) {
    if (this.none.has(file)) return;
    if (this.o.strict) this.problems.push(`${file}: ${what}`);
    else this.o.report?.(file, what);
  }

  /** A block's text, read once. */
  text(t: Toolkit, b: CatalogBlock): BlockText {
    const key = `${t.name}/${b.type}`;
    let text = this.texts.get(key);
    if (!text) {
      text = { inputs: [], outputs: [], parameters: [], characteristics: [] };
      const file = `${key}/doc.md`;
      const own = t.source?.text(`${b.type}/doc.md`);
      try {
        if (own === undefined) {
          this.missing(file, "the block has no text");
          this.none.add(file);
        } else text = blockText(own, file);
      } catch (e) {
        this.problems.push((e as Error).message);
      }
      this.texts.set(key, text);
    }
    return text;
  }

  purpose(t: Toolkit, b: CatalogBlock): string {
    return this.links(this.text(t, b).purpose ?? "", `${t.name}/${b.type}/doc.md`) || md(line(b.description ?? ""));
  }

  link(type: string, words?: string): string | undefined {
    const at = this.where.get(type);
    if (at) return `[[${this.place.blocks(at.toolkit)}/${type}|${words ?? title(at.block)}]]`;
    const toolkit = this.o.elsewhere?.(type);
    return toolkit && `[${words ?? type}](pb:simplicial/${GUIDE}/${toolkit}/${type})`;
  }

  /** A text with its links and embeds as this place has them: `[[type]]` a block, `[[path|words]]` a page of the
   *  guide, `![[file]]` a file of `files`. Code stays as it is. */
  links(text: string, file: string, files?: { at: string; used: Set<string>; names: Iterable<string> }): string {
    return text
      .split(/(```[\s\S]*?```|`[^`\n]*`)/)
      .map((part, i) =>
        i % 2
          ? part
          : part
              .replace(/!\[\[([^\]|#]+)(#[^\]]*)?\]\]/g, (all, name: string, of = "") => {
                if (!files || ![...files.names].includes(name)) {
                  this.problems.push(`${file}: ${all} is no file beside it`);
                  return all;
                }
                files.used.add(name);
                return `![[${files.at}/${name}${of}]]`;
              })
              .replace(
                /(?<!!)\[\[([^\]|#]+)(#[^\]|]+)?(?:\\?\|([^\]]+))?\]\]/g,
                (all, to: string, of = "", words?: string) => {
                  if (to.includes("/")) {
                    if (!words)
                      this.problems.push(`${file}: ${all}: give a page of the guide its words, [[page|words]]`);
                    return this.place.guide(to + of, words ?? to);
                  }
                  const toolkit = to.match(/^toolkit:(.+)$/)?.[1];
                  if (toolkit && this.toolkits.some((t) => t.name === toolkit))
                    return `[[${this.place.index(toolkit)}|${words ?? toolkit}]]`;
                  const link = this.link(to, words);
                  if (!link) this.problems.push(`${file}: ${all} names no block`);
                  return link ?? all;
                },
              ),
      )
      .join("");
  }

  /** What a list says of a name in a form of the block: the line for that form, else the one for every form. `there`:
   *  the names the block has, each in the form it is in; each has one line. */
  private lines(list: Line[], there: Named[], what: string, file: string): (n: Named) => Line | undefined {
    const by = new Map<string, Line>();
    const words = ({ id, form }: Named) => code(id) + (form === undefined ? "" : ` in ${code(form)}`);
    for (const l of list)
      for (const id of l.names)
        for (const form of l.forms ?? [undefined]) {
          const said = words({ id, form });
          if (!there.some((n) => n.id === id && (form === undefined || n.form === form)))
            this.problems.push(`${file}: ${what} ${said} isn't one of the block's`);
          else if (by.has(said)) this.problems.push(`${file}: ${what} ${said} twice`);
          by.set(said, l);
        }
    const of = (n: Named) => by.get(words(n)) ?? by.get(code(n.id));
    const any = ({ id }: Named) => list.some((l) => l.names.includes(id));
    // one that no line is about is missing once, not again in each form
    for (const n of new Set(there.filter((n) => !of(n)).map((n) => (any(n) ? words(n) : code(n.id)))))
      this.missing(file, `${what} ${n} has no text`);
    return of;
  }

  private ports(b: CatalogBlock, side: "inputs" | "outputs", text: BlockText, file: string): string[] {
    const def = defOf(b),
      forms = b.forms?.length ? b.forms.map((f) => f.name) : [undefined];
    // the ports of every form at the default params, each once with the forms that have it; one that a switch shows too
    const shown = [b, ...(b.forms ?? [])].flatMap((f) => [...(f.inputs ?? []), ...(f.outputs ?? [])]);
    const on = Object.fromEntries(shown.flatMap((p) => (p.if ? [[p.if, true]] : [])));
    const all = forms.flatMap((form) => {
      const at = inForm(def, { ...defaults(def), ...on, ...(form === undefined ? {} : { form }) });
      return (at[side] as CatalogPort[]).map((port) => ({ id: port.id, port, form }));
    });
    const what = side === "inputs" ? "input" : "output";
    const texts = this.lines(text[side], all, what, file);
    const rows: { port: CatalogPort; forms: string[]; line?: Line }[] = [];
    for (const { id, port, form = "" } of all) {
      const l = texts({ id, form });
      const same = rows.find((r) => r.port.id === id && r.port.type === port.type && r.line === l);
      if (same) same.forms.push(form);
      else rows.push({ port, forms: [form], line: l });
    }
    const from =
      side === "inputs"
        ? (b.inputs_from ?? b.ports_from)
        : (b.outputs_from ?? (b.series_from ? b.series_from : undefined));
    if (!rows.length && !from) return [];
    // ports that share a line of the text and are alike in the catalog share a row
    const groups: { ids: string[]; port: CatalogPort; forms: string[]; line?: Line }[] = [];
    const size = (p: CatalogPort) =>
      from && p.dimension ? `one for each of ${code("names")}` : String(p.dimension ?? p.components?.length ?? "");
    const alike = (p: CatalogPort, f: string[]) => [p.type, p.unit, size(p), p.if, f.join()].join("|");
    for (const { line: l, port, forms } of rows) {
      const g = l && groups.find((x) => x.line === l && alike(x.port, x.forms) === alike(port, forms));
      if (g) g.ids.push(port.id);
      else groups.push({ ids: [port.id], port, forms, line: l });
    }
    const vector = (p: CatalogPort) => {
      const named = (p.components ?? []).map((c) => c.id + (c.unit ? ` (${c.unit})` : ""));
      return from || !named.length ? size(p) : `${named.length}: ${named.map(code).join(", ")}`;
    };
    const columns: [string, (g: (typeof groups)[number]) => string][] = [
      ["Port", (g) => g.ids.map(code).join(", ")],
      ["Form", (g) => (b.forms && b.forms.length > 1 ? g.forms.map(code).join(", ") : "")],
      ["Only with", (g) => (g.port.if ? `${code(g.port.if)} on` : "")],
      ["Type", (g) => md(g.port.type ?? "signal")],
      ["Unit", (g) => md(g.port.unit ?? "")],
      ["Size", (g) => vector(g.port)],
      ["Description", (g) => this.links(g.line?.text ?? "", file)],
    ];
    const used = columns.filter(([, of]) => groups.some((g) => of(g)));
    const out = [`### ${side === "inputs" ? "Inputs" : "Outputs"}`];
    if (from) out.push(this.dynamic(b, from, what));
    if (groups.length)
      out.push(
        table(
          used.map((c) => c[0]),
          groups.map((g) => used.map((c) => c[1](g))),
        ),
      );
    return out;
  }

  /** What a param has to do with the ports it makes. */
  private dynamic(b: CatalogBlock, param: string, what: string): string {
    const p = code(param);
    const each =
      param === "signs"
        ? `One ${what} for each sign in ${p}.`
        : param === "template"
          ? `One ${what} for each placeholder in ${p}.`
          : param === "names" || param === "columns"
            ? `One ${what} for each name in ${p}.`
            : param === b.inputs_from
              ? `One ${what} for each name that ${p} uses.`
              : `The parameter ${p} sets how many there are.`;
    // a series' columns are ports of their own only in the form that says so
    const form = param === "columns" ? b.forms?.find((f) => !f.outputs.length)?.name : undefined;
    return `${form ? `In the form ${code(form)}, ${each[0].toLowerCase()}${each.slice(1)}` : each} With its default:`;
  }

  private params(b: CatalogBlock, text: BlockText, file: string): string[] {
    // the block's own, then those of its forms: alike in several forms, they share a row
    const all: (Named & { param: CatalogParam })[] = [
      ...(b.params ?? []).map((param) => ({ id: param.id, param })),
      ...(b.forms ?? []).flatMap((f) => (f.params ?? []).map((param) => ({ id: param.id, param, form: f.name }))),
    ];
    const texts = this.lines(text.parameters, all, "parameter", file);
    if (!all.length) return [];
    const rows: { param: CatalogParam; forms: string[]; line?: Line }[] = [];
    for (const { id, param, form } of all) {
      const l = texts({ id, form });
      const same = rows.find((r) => r.line === l && JSON.stringify(r.param) === JSON.stringify(param));
      if (same && form !== undefined) same.forms.push(form);
      else rows.push({ param, forms: form === undefined ? [] : [form], line: l });
    }
    const values = ({ param: p, line: l }: (typeof rows)[number]) => {
      const note = this.links(l?.note ?? "", file);
      const kind =
        p.type === "enum"
          ? (p.options ?? []).map(code).join(", ")
          : p.type === "boolean"
            ? "on, off"
            : p.type === "key" || p.type === "file" || p.type === "variable"
              ? `a ${p.type}`
              : (p.type ?? "number");
      return note.startsWith("whole") ? note : [kind, note].filter(Boolean).join(", ");
    };
    const byDefault = (p: CatalogParam) =>
      typeof p.default === "boolean"
        ? p.default
          ? "on"
          : "off"
        : p.default === undefined || p.default === ""
          ? "empty"
          : code(String(p.default));
    // a switch is on; a choice counts as on at any option but its first
    const when = (id: string) => {
      const of = all.find((x) => x.id === id)?.param;
      return of?.type === "enum"
        ? `${code(id)} at ${(of.options ?? []).slice(1).map(code).join(" or ")}`
        : `${code(id)} on`;
    };
    const columns: [string, (r: (typeof rows)[number]) => string][] = [
      ["Parameter", (r) => code(r.param.id)],
      ["Form", (r) => r.forms.map(code).join(", ")],
      ["Only with", (r) => (r.param.if ? when(r.param.if) : "")],
      ["Values", values],
      ["Default", (r) => byDefault(r.param)],
      ["Unit", (r) => md(r.param.unit ?? "")],
      ["Description", (r) => this.links(r.line?.text ?? "", file)],
    ];
    const used = columns.filter(([, of]) => rows.some((r) => of(r)));
    return [
      "## Parameters",
      table(
        used.map((c) => c[0]),
        rows.map((r) => used.map((c) => c[1](r))),
      ),
    ];
  }

  private characteristics(b: CatalogBlock, text: BlockText, file: string): string[] {
    const inputs = (b.forms?.length ? b.forms.flatMap((f) => f.inputs) : (b.inputs ?? [])).filter(
      (p) => p.type !== "step",
    );
    const flows = b.flows ?? ["signal", "step"];
    const known: [string, string][] = [
      ["Flows", flows.map((f, i) => `${i ? f : f[0].toUpperCase() + f.slice(1)} flows`).join(" and ")],
    ];
    if (b.elementwise) known.push(["Signals", "Element by element: a vector in gives a vector out"]);
    if (inputs.length || b.inputs_from || b.ports_from)
      known.push([
        "Direct feedthrough",
        b.feedthrough === false ? "No: a feedback loop may pass through the block" : "Yes",
      ]);
    const rest = [...text.characteristics];
    const rows = known.map(([name, value]) => {
      const at = rest.findIndex((l) => l.names[0] === name);
      if (at < 0) return [name, value];
      // a remark that starts small goes on with the sentence: "Yes, except with a `delay` of `0`"
      const more = this.links(rest.splice(at, 1)[0].text, file);
      return [name, `${value}${/^[a-z]/.test(more) ? ", " : ". "}${more}`];
    });
    for (const l of rest) rows.push([md(l.names[0]), this.links(l.text, file)]);
    return ["## Block characteristics", table(["Characteristic", "Value"], rows)];
  }

  /** A block's page, its drawings and its example files, by their names in the block's folder. */
  block(t: Toolkit, b: CatalogBlock): Files {
    const file = `${t.name}/${b.type}/doc.md`,
      text = this.text(t, b),
      out: Files = new Map();
    const examples = t.source?.examples?.(b.type) ?? new Map<string, string>();
    const files = { at: this.place.blocks(t.name), used: new Set<string>(), names: [...examples.keys()] };
    const prose = (s: string | undefined) => (s ? this.links(s, file, files) : "");
    const help = this.place.help?.(b.type);
    const page = [
      help ? `---\nhelp: ["${help}"]\n---` : "",
      `# ${title(b)}`,
      this.purpose(t, b),
      `![The ${title(b).replace(/[[\]\\]/g, "\\$&")} block](${b.type}-light.svg)`,
      `**Toolkit:** [[${this.place.index(t.name)}|${line(t.name)}]] · **Type:** ${code(b.type)}`,
    ];
    const section = (name: string, body: string | undefined, needed: boolean) => {
      if (body) page.push(`## ${name}`, prose(body));
      else if (needed) this.missing(file, `no "## ${name}"`);
    };
    section("Description", text.description, true);
    section("Examples", text.examples, true);
    const ports = [...this.ports(b, "inputs", text, file), ...this.ports(b, "outputs", text, file)];
    if (ports.length) page.push("## Ports", ...ports);
    page.push(...this.params(b, text, file), ...this.characteristics(b, text, file));
    section("Tips", text.tips, false);
    section("See also", text.seeAlso, true);
    if (this.o.strict)
      for (const name of examples.keys())
        if (!files.used.has(name)) this.problems.push(`${file}: ${name} beside it is on no page: embed or remove it`);
    out.set(`${b.type}.md`, `${page.filter(Boolean).join("\n\n")}\n`);
    for (const theme of this.o.themes) out.set(`${b.type}-${theme.name}.svg`, `${blockSvg(b, theme)}\n`);
    for (const [name, body] of examples) if (files.used.has(name)) out.set(name, body);
    return out;
  }

  /** Blocks as a table with their drawings; `at` is the folder of the drawings from the page's own. */
  private table(t: Toolkit, blocks: CatalogBlock[], at: string): string {
    return table(
      ["", "Block", "What it does"],
      blocks.map((b) => [`![${title(b)}](${at}${b.type}-light.svg)`, this.link(b.type)!, this.purpose(t, b)]),
    );
  }

  /** A text whose list lines of names alone, "- `a`, `b`", become what `made` makes of them. Every one of `all` is in
   *  one such line. */
  private expand(body: string, all: string[], file: string, made: (names: string[]) => string): string {
    const seen: string[] = [];
    const out = body.replace(/^- (`[^`\n]+`(?:,\s+`[^`\n]+`)*)$/gm, (_, list: string) => {
      const names = [...list.matchAll(/`([^`]+)`/g)].map((m) => m[1]);
      for (const n of names)
        if (!all.includes(n) || seen.includes(n))
          this.problems.push(`${file}: \`${n}\` ${seen.includes(n) ? "is listed twice" : "isn't there"}`);
      seen.push(...names);
      return made(names.filter((n) => all.includes(n)));
    });
    const left = all.filter((n) => !seen.includes(n));
    if (left.length) this.problems.push(`${file}: in no list: ${left.join(", ")}`);
    return out;
  }

  /** A toolkit's page: its text, and its blocks in tables with their drawings, grouped as the text's "## Blocks" groups
   *  them (a `###` title, then "- `a`, `b`"); without one, all in one table. `above`: what stands above a table. */
  toolkit(t: Toolkit, at: string, above: (blocks: string[]) => string = () => ""): string {
    const file = `${t.name}/docs/index.md`,
      own = t.source?.text("docs/index.md")?.trim(),
      blocks = blocksOf(t),
      types = blocks.map((b) => b.type);
    if (own === undefined) this.missing(file, "the toolkit has no text");
    const [head, ...rest] = sections(own ?? `# ${line(t.name)}\n\nThe ${md(t.name)} toolkit's blocks.`, 2);
    const page = [this.links(head.body, file)];
    const rows = (names: string[]) => {
      const drawn = names.map((n) => blocks.find((b) => b.type === n)!);
      return [above(names), this.table(t, drawn, at)].filter(Boolean).join("\n\n");
    };
    const listed = rest.find((s) => s.title === "Blocks");
    if (!listed) {
      const related = rest.findIndex((s) => s.title === "Related information" || s.title === "See also");
      rest.splice(related < 0 ? rest.length : related, 0, { title: "Blocks", body: "" });
    }
    for (const s of rest)
      page.push(
        `## ${s.title}`,
        s.title !== "Blocks"
          ? this.links(s.body, file)
          : listed
            ? this.expand(this.links(s.body, file), types, file, rows)
            : rows(types),
      );
    return `${page.filter(Boolean).join("\n\n")}\n`;
  }

  /** The page of every toolkit: its text (`index.md` beside the toolkits), where the list of the toolkits' names
   *  becomes a table of blocks for each. */
  index(text: string, file: string): string {
    const by = (name: string) => this.toolkits.find((t) => t.name === name)!;
    const names = this.toolkits.map((t) => t.name);
    const one = (name: string) => {
      const t = by(name),
        own = t.source?.text("docs/index.md") ?? "";
      const [head] = sections(own, 2);
      const [heading, first] = head.body.split(/\n\s*\n/);
      const words = heading?.replace(/^# /, "") || name;
      return [
        `### ${words}`,
        `${first ? `${this.links(line(first), `${name}/docs/index.md`)} ` : ""}See [[${this.place.index(name)}|${words}]].`,
        table(
          ["Block", "What it does"],
          byName(blocksOf(t)).map((b) => [this.link(b.type)!, this.purpose(t, b)]),
        ),
      ];
    };
    const made = (list: string[]) =>
      [hiddenToctree(list.map((n) => this.place.index(n))), ...list.flatMap(one)].join("\n\n");
    return `${this.expand(this.links(text.trim(), file), names, file, made)}\n`;
  }

  done(files: Files): Files {
    if (this.problems.length)
      throw new Error(`the blocks' texts and the catalog don't agree:\n  ${this.problems.join("\n  ")}`);
    return files;
  }
}

/** The docs hub of `toolkits`: every file's path and text. `title` is what its reader's bar says. */
export function toolkitHub(toolkits: Toolkit[], o: Options & { title: string }): Files {
  const pages = new Pages(toolkits, HUB, o),
    hub: Files = new Map();
  // the name isn't the title: a hub whose name starts with an app's is that app's guide for Malachite, which would then
  // look for the links into Simplicial's guide (`pb:simplicial/…`) here
  hub.set(".paperboat/hub.toml", `id = "h_toolkits"\nname = "Toolkits"\nschema = 3\n`);
  hub.set(".paperboat/reader.toml", `title = ${JSON.stringify(o.title)}\n`);
  const list = toolkits.map((t) => [`[${md(t.name)}](${t.name}/index.md)`, String(blocksOf(t).length)]);
  hub.set(
    "index.md",
    `# ${line(o.title)}\n\nEach toolkit's blocks, drawn and listed from its catalog.\n\n${table(["Toolkit", "Blocks"], list)}\n\n${toctree(toolkits.map((t) => `${t.name}/index`))}\n`,
  );
  for (const t of toolkits) {
    const blocks = blocksOf(t),
      at = `${t.name}/blocks`;
    hub.set(`${t.name}/index.md`, `${pages.toolkit(t, "blocks/")}\n${toctree([`${at}/index`])}\n`);
    hub.set(
      `${at}/index.md`,
      `# Blocks\n\nEvery block of the ${md(t.name)} toolkit.\n\n${table(
        ["Block", "Type", "What it does"],
        blocks.map((b) => [pages.link(b.type)!, code(b.type), pages.purpose(t, b)]),
      )}\n\n${toctree(blocks.map((b) => `${at}/${b.type}`))}\n`,
    );
    for (const b of blocks) for (const [name, text] of pages.block(t, b)) hub.set(`${at}/${name}`, text);
  }
  return pages.done(hub);
}

/** The guide's pages, by their path in its `reference/blocks` folder. `index` is the text of its first page. */
export function guideBlocks(toolkits: Toolkit[], o: Options & { index: string }): Files {
  const pages = new Pages(toolkits, IN_GUIDE, o),
    out: Files = new Map();
  out.set("index.md", pages.index(o.index, "index.md"));
  for (const t of toolkits) {
    const contents = (blocks: string[]) => hiddenToctree(blocks.map((type) => `${GUIDE}/${t.name}/${type}`));
    out.set(`${t.name}/index.md`, pages.toolkit(t, "", contents));
    for (const b of blocksOf(t)) for (const [name, text] of pages.block(t, b)) out.set(`${t.name}/${name}`, text);
  }
  return pages.done(out);
}
