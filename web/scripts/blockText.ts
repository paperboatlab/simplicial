// What a person writes about a block, `<toolkit>/<block>/doc.md`: Markdown whose sections toolkitDocs.ts puts in the
// block's page, beside what the catalog knows.
//
//   One line: what the block does. Left out: the catalog's description.
//
//   ## Description            what it does and why, with its equation
//   ## Examples               one `###` title for each; `![[file.psf]]` and `![[file.csv]]` are files beside doc.md
//   ## Inputs                 a line for each port
//   ## Outputs
//   ## Parameters             a line for each param
//   ## Block characteristics  what the catalog can't say (states, sample time, ...), or a word on what it says
//   ## Tips
//   ## See also
//
// A line of a list: "- `name`: text", "- `a`, `b`: text" for several at once, "- `n` (`0` or more): text" with the
// values a number may have, "- `name` in `form`: text" for what it is in one form of the block (or in several).
// A characteristic's name is plain words: "- States: 2 for each element".
// In any text `[[type]]` is a link to that block's page and `[[path|words]]` one to a page of Simplicial's guide.

/** A line of a list: the names it is about, the forms of the block it says this of (left out: every form), the note in
 *  brackets after them, the text. */
export type Line = { names: string[]; forms?: string[]; note?: string; text: string };

export type BlockText = {
  purpose?: string;
  description?: string;
  examples?: string;
  inputs: Line[];
  outputs: Line[];
  parameters: Line[];
  characteristics: Line[];
  tips?: string;
  seeAlso?: string;
};

const PROSE = { Description: "description", Examples: "examples", Tips: "tips", "See also": "seeAlso" } as const;
const LISTS = {
  Inputs: "inputs",
  Outputs: "outputs",
  Parameters: "parameters",
  "Block characteristics": "characteristics",
} as const;

/** The lines of a Markdown text, each with whether it stands in a code block. */
function* linesOf(text: string): Generator<[line: string, code: boolean]> {
  let fence = "";
  for (const line of text.replace(/\r\n/g, "\n").split("\n")) {
    const f = /^\s*(`{3,}|~{3,})/.exec(line)?.[1];
    if (f && !fence) fence = f;
    else if (f && f[0] === fence[0] && f.length >= fence.length) fence = "";
    yield [line, !!fence];
  }
}

/** A Markdown text cut at its headings of `level`: what stands before the first, then each heading with its text.
 *  A code block's lines are never headings. */
export function sections(text: string, level: number): { title: string; body: string }[] {
  const out = [{ title: "", lines: [] as string[] }];
  const mark = `${"#".repeat(level)} `;
  for (const [line, code] of linesOf(text))
    if (!code && line.startsWith(mark)) out.push({ title: line.slice(mark.length).trim(), lines: [] });
    else out.at(-1)!.lines.push(line);
  return out.map((s) => ({ title: s.title, body: s.lines.join("\n").trim() }));
}

/** The lines of a list section. Throws at one that isn't "- `name`: text" (or "- Name: text" with `plain`). */
export function lines(body: string, file: string, plain = false): Line[] {
  const items: string[] = [];
  for (const raw of body.split("\n")) {
    if (!raw.trim()) continue;
    if (raw.startsWith("- ")) items.push(raw.slice(2).trim());
    else if (/^\s+\S/.test(raw) && items.length) items[items.length - 1] += ` ${raw.trim()}`;
    else throw new Error(`${file}: "${raw.trim()}" is no line of a list: write "- ${plain ? "Name" : "`name`"}: text"`);
  }
  const coded = (list: string) => [...list.matchAll(/`([^`]+)`/g)].map((x) => x[1]);
  return items.map((item) => {
    const m = plain
      ? /^([^:`]+?)()()?: (.+)$/.exec(item)
      : /^(`[^`]+`(?:, `[^`]+`)*)(?: in (`[^`]+`(?:, `[^`]+`)*))?(?: \((.+?)\))?: (.+)$/.exec(item);
    if (!m) throw new Error(`${file}: "${item}": write "${plain ? "Name" : "`name`"}: text"`);
    return {
      names: plain ? [m[1].trim()] : coded(m[1]),
      forms: m[2] ? coded(m[2]) : undefined,
      note: m[3] || undefined,
      text: m[4].trim(),
    };
  });
}

/** The text of a block's `doc.md`. A text with none of the sections above is all description (an optional toolkit's
 *  free text), its own headings one level down. */
export function blockText(text: string, file: string): BlockText {
  const parts = sections(text, 2);
  const out: BlockText = { inputs: [], outputs: [], parameters: [], characteristics: [] };
  if (!parts.some((p) => p.title in PROSE || p.title in LISTS)) {
    const down = [...linesOf(text.trim())].map(([line, code]) => (code ? line : line.replace(/^(#{2,5}) /, "#$1 ")));
    out.description = down.join("\n") || undefined;
    return out;
  }
  const [head, ...rest] = parts;
  if (/\n\s*\n/.test(head.body)) throw new Error(`${file}: one line before "## Description", the rest under it`);
  out.purpose = head.body.replace(/\s+/g, " ") || undefined;
  const seen = new Set<string>();
  for (const { title, body } of rest) {
    if (seen.has(title)) throw new Error(`${file}: "## ${title}" twice`);
    seen.add(title);
    if (title in PROSE) out[PROSE[title as keyof typeof PROSE]] = body || undefined;
    else if (title in LISTS)
      out[LISTS[title as keyof typeof LISTS]] = lines(body, file, title === "Block characteristics");
    else
      throw new Error(
        `${file}: no section "## ${title}" in a block's page: ${Object.keys({ ...PROSE, ...LISTS }).join(", ")}`,
      );
  }
  return out;
}
