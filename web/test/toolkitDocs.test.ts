// The toolkits' docs (web/scripts/toolkitDocs.ts, blockText.ts, blockDrawing.ts, malachite#358): a fixture toolkit's
// generated hub against its kept copy (web/test/fixtures/toolkit/hub; PB_UPDATE=1 writes it again, then read the
// diff), every block with its page and a light and dark drawing whose ports are its catalog's, the themes from the
// kit's stylesheet, a text that doesn't agree with its catalog, the pages of the guide, and the commands' folder rules.
// CI's engine job runs both commands on every block of the built-in toolkits: the guide's pages must be the committed
// ones (`docs:blocks -- --check`), the hub is exported and checked with `malachite hub site --check`.
import "./ownFolders.ts";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { test } from "node:test";
import { blockSvg, kitThemes, themes } from "../scripts/blockDrawing.ts";
import { blockText } from "../scripts/blockText.ts";
import { blocksOf, type Catalog, guideBlocks, type Source, sourceOf, toolkitHub } from "../scripts/toolkitDocs.ts";

const root = path.join(import.meta.dirname, "../..");
const fixture = path.join(import.meta.dirname, "fixtures/toolkit");
const catalog: Catalog = JSON.parse(fs.readFileSync(path.join(fixture, "rig.json"), "utf8"));
const rig = { name: "rig", catalog, source: sourceOf(path.join(fixture, "src/rig")) };
const missing: string[] = [];
const hub = toolkitHub([rig], {
  title: "Simplicial rig toolkits",
  themes: kitThemes(),
  report: (file, what) => missing.push(`${file}: ${what}`),
  elsewhere: (type) => (type === "pid" ? "continuous" : undefined),
});

test("a fixture toolkit's hub is its kept copy, file for file", () => {
  const kept = path.join(fixture, "hub");
  if (process.env.PB_UPDATE) {
    fs.rmSync(kept, { recursive: true, force: true });
    for (const [p, text] of hub) {
      fs.mkdirSync(path.dirname(path.join(kept, p)), { recursive: true });
      fs.writeFileSync(path.join(kept, p), text);
    }
  }
  const files = fs
    .readdirSync(kept, { recursive: true, encoding: "utf8" })
    .filter((f) => fs.statSync(path.join(kept, f)).isFile())
    .map((f) => f.split(path.sep).join("/"))
    .sort();
  assert.deepEqual(files, [...hub.keys()].sort(), "PB_UPDATE=1 writes it again, then read the diff");
  for (const f of files) assert.equal(hub.get(f), fs.readFileSync(path.join(kept, f), "utf8"), f);
});

test("the hub is no app's guide by its name, so Malachite takes `pb:simplicial/…` for a link to Simplicial's", () => {
  assert.match(hub.get(".paperboat/hub.toml")!, /^name = "Toolkits"$/m);
  assert.match(hub.get(".paperboat/reader.toml")!, /^title = "Simplicial rig toolkits"$/m);
});

test("every block of its own has a page and a light and dark drawing with its catalog's ports", () => {
  const own = blocksOf(rig).map((b) => b.type);
  assert.deepEqual(own, ["pump", "tank_level", "valves", "start"], "the inport every catalog lists is group's");
  assert.ok(![...hub.keys()].some((p) => p.includes("inport")));
  for (const b of blocksOf(rig)) {
    assert.ok(hub.get(`rig/blocks/${b.type}.md`)!.includes(`](${b.type}-light.svg)`), `${b.type}: its page shows it`);
    const ports = [...(b.inputs ?? []), ...(b.outputs ?? [])];
    for (const theme of ["light", "dark"]) {
      const svg = hub.get(`rig/blocks/${b.type}-${theme}.svg`)!;
      assert.equal(svg.match(/l4,3l-4,3z/g)?.length, ports.length, `${b.type} ${theme}: a mark for each port`);
      for (const p of ports) assert.ok(svg.includes(`>${p.id}</text>`), `${b.type} ${theme}: ${p.id}`);
      assert.doesNotMatch(svg, /var\(|class=/, "values, as an <img> reads no stylesheet of the page's");
    }
  }
  assert.notEqual(hub.get("rig/blocks/pump-light.svg"), hub.get("rig/blocks/pump-dark.svg"));
  // a block with no port still draws; the catalog's text can't make markup or break a table
  assert.doesNotMatch(blockSvg({ type: "comment", label: "Note" }, kitThemes()[0]), /l4,3l-4,3z/);
  const tank = hub.get("rig/blocks/tank_level.md")!;
  assert.match(tank, /^# Tank level \| gauge$/m, "a heading as it is: the reader takes the title from it");
  assert.match(tank, /The level of a \\<tank\\>, from its \\\*inflow\\\* and outflow\./);
  assert.ok(!/<svg|<tank>/.test(tank));
});

test("the themes: Simplicial's in the kit's stylesheet, every token resolved", () => {
  const [light, dark] = kitThemes();
  for (const token of ["var(--text)", "var(--surface-raised)", "var(--accent)"]) {
    assert.doesNotMatch(light.value(token), /var\(/);
    assert.notEqual(light.value(token), dark.value(token), token);
  }
  const app = ':root[data-app="simplicial"]';
  const tokens = `:root { --grey: #eee; --ink: var(--grey); }
.theme-light { --line: var(--ink); }
${app} .theme-light { --accent: #00f; }
.theme-dark { --line: #111; }
`;
  assert.throws(() => themes(tokens), /no \.theme-dark with Simplicial's accent/);
  const both = themes(`${tokens}${app} .theme-dark { --accent: #88f; }`);
  assert.deepEqual(
    both.map((t) => t.value("1px var(--line) var(--accent)")),
    ["1px #eee #00f", "1px #111 #88f"],
  );
  assert.throws(() => both[0].value("var(--gone)"), /has no --gone/);
});

// one block and its text, for what must agree
const HOSE = `Carries water.

## Description

Longer than its \`length\` it can't be. See [[hose]] and [[guides/water|Water]]; \`[[code]]\` stays.

## Examples

![[fill.csv]]

## Inputs

- \`in\`: what comes in.

## Outputs

- \`out\`: what goes out.

## Parameters

- \`length\` (above \`0\`): how long it is.

## Block characteristics

- States: none

## See also

[[toolkit:garden]]
`;
const garden = (doc: string | undefined, index = "# Garden\n\nWater outside.") => ({
  name: "garden",
  catalog: {
    blocks: [
      {
        type: "hose",
        label: "Hose",
        inputs: [{ id: "in" }],
        outputs: [{ id: "out" }],
        params: [{ id: "length", type: "number", default: 3, unit: "m" }],
      },
    ],
  },
  source: {
    text: (file) => (file === "docs/index.md" ? index : doc),
    examples: () => new Map([["fill.csv", "t,out\n0,0\n"]]),
  } satisfies Source,
});
const guide = (toolkit: ReturnType<typeof garden>, strict = true, report?: (file: string, what: string) => void) =>
  guideBlocks([toolkit], { themes: kitThemes(), index: "# Blocks\n\n- `garden`\n", strict, report });

test("the guide's pages: links from its root, the contents, the example files beside the page", () => {
  const made = guide(garden(HOSE));
  assert.deepEqual([...made.keys()].sort(), [
    "garden/fill.csv",
    "garden/hose-dark.svg",
    "garden/hose-light.svg",
    "garden/hose.md",
    "garden/index.md",
    "index.md",
  ]);
  const page = made.get("garden/hose.md")!;
  assert.match(
    page,
    /See \[\[reference\/blocks\/garden\/hose\|Hose\]\] and \[\[guides\/water\|Water\]\]; `\[\[code\]\]`/,
  );
  assert.match(page, /^!\[\[reference\/blocks\/garden\/fill\.csv\]\]$/m);
  assert.match(page, /^\[\[reference\/blocks\/garden\/index\|garden\]\]$/m);
  assert.match(page, /^\| `length` \| number, above `0` \| `3` \| m \| how long it is\. \|$/m);
  // the sidebar's rows, which the page doesn't draw: under the heading that is their caption, above the table
  assert.match(
    made.get("garden/index.md")!,
    /^## Blocks\n\n```toctree hidden\n\[\[reference\/blocks\/garden\/hose\]\]\n```\n\n\| {2}\| Block \|/m,
  );
  assert.match(made.get("index.md")!, /```toctree hidden\n\[\[reference\/blocks\/garden\/index\]\]\n```\n\n### Garden/);
  for (const page of made.values()) assert.doesNotMatch(String(page), /^#+ Contents$|^```toctree$/m);
  assert.match(
    made.get("index.md")!,
    /### Garden\n\nWater outside\. See \[\[reference\/blocks\/garden\/index\|Garden\]\]/,
  );
});

test("a block's page in the guide has the block's help id, which has no underscore; the toolkits' own docs have none", () => {
  const made = guideBlocks([rig], {
    themes: kitThemes(),
    index: "# Blocks\n\n- `rig`\n",
    elsewhere: () => "continuous",
  });
  assert.match(made.get("rig/tank_level.md")!, /^---\nhelp: \["simplicial\.block\.tank-level"\]\n---\n\n# Tank level/);
  assert.match(made.get("rig/pump.md")!, /^---\nhelp: \["simplicial\.block\.pump"\]\n---\n\n# /);
  assert.match(made.get("rig/index.md")!, /^# /, "a toolkit's page is no block's");
  for (const [file, text] of hub) assert.doesNotMatch(String(text), /^help:/m, file);
});

test("a page has the ports the app shows: the one a path comes in by stays beside those a parameter counts", () => {
  const toolkit = garden(
    HOSE.replace("what comes in.", "what comes in.\n- `a`, `b`: what it adds.").replace(
      "- `length`",
      "- `inputs`: how many.\n- `length`",
    ),
  );
  const [hose] = toolkit.catalog.blocks;
  const out = hose.outputs,
    values = [
      { id: "a", type: "signal" },
      { id: "b", type: "signal" },
    ];
  Object.assign(hose, {
    inputs: values,
    ports_from: "inputs",
    params: [{ id: "inputs", type: "number", default: 2 }, ...hose.params],
    forms: [
      { name: "signal", inputs: values, outputs: out },
      { name: "step", inputs: [{ id: "in", type: "step" }, ...values], outputs: out },
    ],
  });
  const page = guide(toolkit).get("garden/hose.md")!;
  assert.match(page, /^\| `a`, `b` \| `signal`, `step` \| signal \| what it adds\. \|$/m);
  assert.match(page, /^\| `in` \| `step` \| step \| what comes in\. \|$/m);
});

test("a form's own parameters are on the page with it, and the plate shows the value it holds", () => {
  const LINES = "- `value` in `number`: how long.\n- `value` in `text`, `note` (short): what it says.";
  const pipe = (lines: string) => {
    const toolkit = garden(
      HOSE.replace("## Inputs\n\n- `in`: what comes in.\n\n", "")
        .replace("its `length`", "its end")
        .replace("- `length` (above `0`): how long it is.", lines),
    );
    const [hose] = toolkit.catalog.blocks;
    const value = (type: string, init: unknown) => [{ id: "value", type, default: init }];
    const form = (name: string, params: object[]) => ({ name, inputs: [], outputs: hose.outputs, params });
    Object.assign(hose, {
      inputs: [],
      params: [{ id: "form", type: "enum", options: ["number", "text", "note"], default: "number" }],
      view: { shows: "value" },
      forms: [
        form("number", value("number", 4.2)),
        form("text", value("text", "wet")),
        form("note", value("text", "wet")),
      ],
    });
    return toolkit;
  };
  const made = guide(pipe(`- \`form\`: its type.\n${LINES}`));
  const page = made.get("garden/hose.md")!;
  assert.match(page, /^\| `value` \| `number` \| number \| `4\.2` \| how long\. \|$/m);
  assert.match(page, /^\| `value` \| `text`, `note` \| text, short \| `wet` \| what it says\. \|$/m, "alike: one row");
  for (const theme of ["light", "dark"]) {
    const svg = made.get(`garden/hose-${theme}.svg`)!;
    assert.match(svg, />4\.2</, "the value stands on the plate");
    assert.doesNotMatch(svg, /var\(|class=/);
  }
  for (const [lines, why] of [
    [LINES.replace("`text`, ", ""), /parameter `value` in `text` has no text/],
    [LINES.replace("`text`", "`word`"), /`value` in `word` isn't one of the block's\n.*`value` in `text` has no text/],
    [LINES.replace("`text`", "`number`"), /`value` in `number` twice/],
  ] as const)
    assert.throws(() => guide(pipe(`- \`form\`: its type.\n${lines}`)), why);
});

test("a port or a parameter behind a switch is on the page with it, though a block just placed doesn't show it", () => {
  const toolkit = garden(
    HOSE.replace("what comes in.", "what comes in.\n- `bend`: how it bends.").replace(
      "- `length`",
      "- `bendable`: whether it bends.\n- `least`: its smallest bend.\n- `length`",
    ),
  );
  const [hose] = toolkit.catalog.blocks;
  Object.assign(hose, {
    inputs: [...hose.inputs, { id: "bend", type: "signal", if: "bendable" }],
    params: [
      ...hose.params,
      { id: "bendable", type: "boolean", default: false },
      { id: "least", type: "number", default: 1, if: "bendable" },
    ],
  });
  const made = guide(toolkit);
  assert.match(made.get("garden/hose.md")!, /^\| `bend` \| `bendable` on \| signal \| how it bends\. \|$/m);
  assert.match(made.get("garden/hose.md")!, /^\| `in` \| {2}\| \w+ \| what comes in\. \|$/m);
  assert.match(
    made.get("garden/hose.md")!,
    /^\| `least` \| `bendable` on \| number \| `1` \| .*its smallest bend\. \|$/m,
  );
  assert.match(made.get("garden/hose.md")!, /^\| `bendable` \| {2}\| on, off \| off \| .*whether it bends\. \|$/m);
  assert.doesNotMatch(made.get("garden/hose-light.svg")!, />bend<\/text>/);
});

test("a built-in block's text and its catalog agree, or nothing is made", () => {
  const fails = (toolkit: ReturnType<typeof garden>, why: RegExp) => assert.throws(() => guide(toolkit), why);
  fails(garden(undefined), /garden\/hose\/doc\.md: the block has no text/);
  for (const [was, is, why] of [
    ["- `in`: what comes in.", "", /garden\/hose\/doc\.md: input `in` has no text/],
    ["- `out`: what goes out.", "", /output `out` has no text/],
    ["`length` (above", "`lenght` (above", /`lenght` isn't one of the block's\n.*parameter `length` has no text/],
    ["- `out`: what", "- `out`, `out`: what", /output `out` twice/],
    ["## Description\n\nLonger than its `length` it can't be. See", "See", /one line before "## Description"/],
    ["## See also\n\n[[toolkit:garden]]", "", /no "## See also"/],
    ["## See also", "## Notes", /no section "## Notes" in a block's page/],
    ["- `in`: what", "`in`: what", /"`in`: what comes in\." is no line of a list/],
    ["- `in`: what", "- in: what", /write "`name`: text"/],
    ["[[hose]]", "[[pipe]]", /\[\[pipe\]\] names no block/],
    ["[[guides/water|Water]]", "[[guides/water]]", /give a page of the guide its words/],
    ["![[fill.csv]]", "![[full.csv]]", /!\[\[full\.csv\]\] is no file beside it\n.*fill\.csv beside it is on no page/],
  ] as const) {
    assert.ok(HOSE.includes(was), was);
    fails(garden(HOSE.replace(was, is)), why);
  }
  fails(garden(HOSE, "# Garden\n\n## Blocks\n\n- `hoze`\n"), /`hoze` isn't there\n.*in no list: hose/);
});

test("a toolkit of another repository may leave texts out, which are named; a wrong one fails there too", () => {
  assert.deepEqual(missing, [
    "rig/tank_level/doc.md: the block has no text",
    'rig/valves/doc.md: no "## Examples"',
    "rig/valves/doc.md: input `u` has no text",
    "rig/valves/doc.md: input `in` has no text",
    "rig/valves/doc.md: output `a` has no text",
    "rig/valves/doc.md: output `b` has no text",
    "rig/valves/doc.md: parameter `form` has no text",
    "rig/valves/doc.md: parameter `names` has no text",
    'rig/valves/doc.md: no "## See also"',
    'rig/start/doc.md: no "## Examples"',
    "rig/start/doc.md: output `next` has no text",
    'rig/start/doc.md: no "## See also"',
  ]);
  const heard: string[] = [];
  const made = guide(garden("Free text on `out`.\n\n## Kinds\n\nTwo."), false, (_, what) => heard.push(what));
  assert.match(made.get("garden/hose.md")!, /^\| Port \| Type \|$/m, "no empty column");
  assert.ok(!made.has("garden/fill.csv"), "a file beside the code that isn't the text's");
  assert.ok(heard.includes("input `in` has no text"));
  assert.throws(() => guide(garden(HOSE.replace("`in`:", "`inn`:")), false), /input `inn` isn't one of the block's/);
});

test("a text without the page's sections is all description, its headings a level down", () => {
  const free = blockText("Free text.\n\n## Kinds\n\n```sh\n## no heading\n```\n", "x");
  assert.equal(free.description, "Free text.\n\n### Kinds\n\n```sh\n## no heading\n```");
  assert.equal(free.purpose, undefined);
});

const run = (...args: string[]) =>
  execFileSync(
    process.execPath,
    [
      "--import",
      "./web/scripts/kit.ts",
      "web/scripts/toolkit-docs.ts",
      ...args,
      "--catalog",
      `rig=${path.join(fixture, "rig.json")}`,
      "--src",
      path.join(fixture, "src"),
    ],
    { cwd: root, encoding: "utf8", stdio: "pipe" },
  );

test("docs:toolkits writes the hub to a new folder, replaces its own, and refuses any other", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "toolkit-docs-test-"));
  try {
    const out = path.join(dir, "hub");
    assert.match(run(out, "--title", "Rig toolkits"), /^1 toolkits, 4 blocks, to /);
    assert.equal(fs.readFileSync(path.join(out, "rig/blocks/pump.md"), "utf8"), hub.get("rig/blocks/pump.md"));
    fs.writeFileSync(path.join(out, "rig/blocks/gone.md"), "# Gone\n");
    run(out);
    assert.ok(!fs.existsSync(path.join(out, "rig/blocks/gone.md")), "its own folder replaced");
    const other = path.join(dir, "other");
    fs.mkdirSync(other);
    fs.writeFileSync(path.join(other, "mine.md"), "# Mine\n");
    assert.throws(() => run(other), /not empty, and not a toolkits hub this wrote/);
    assert.throws(() => run("--guide", other), /give a guide's folder reference\/blocks/);
    assert.ok(fs.existsSync(path.join(other, "mine.md")));
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
});

test("docs:blocks writes the guide's folder; --check writes nothing and names what isn't up to date", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "toolkit-docs-test-"));
  try {
    const out = path.join(dir, "reference/blocks"),
      page = path.join(out, "rig/pump.md"),
      extra = path.join(out, "rig/by-hand.md");
    assert.match(run("--guide", out), /^1 toolkits, 4 blocks, written in /);
    assert.match(run("--guide", out, "--check"), /^1 toolkits, 4 blocks, up to date in /);
    const right = fs.readFileSync(page, "utf8");
    fs.writeFileSync(page, `${right}\nMore.\n`);
    fs.writeFileSync(extra, "# By hand\n");
    assert.throws(
      () => run("--guide", out, "--check"),
      /aren't up to date.*\n {2}rig\/pump\.md\n {2}rig\/by-hand\.md \(goes\)/,
    );
    assert.ok(fs.existsSync(extra));
    assert.match(run("--guide", out), /\ngone: rig\/by-hand\.md\n/);
    assert.equal(fs.readFileSync(page, "utf8"), right);
    assert.ok(!fs.existsSync(extra));
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
});
