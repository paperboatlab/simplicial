// The toolkits' docs (toolkitDocs.ts), made from their catalogs and the texts beside their code.
//
// npm run docs:toolkits -- <out> [options] [<package>...]
//   The toolkits' docs hub, for `malachite hub site <out> <site> --check`. With no package named, every package of the
//   source folder with a toolkit.toml. <out> must be new, empty or a hub this wrote before (which it replaces).
// npm run docs:blocks -- [--check] [options]
//   The blocks' pages of Simplicial's guide, docs/reference/blocks, from the built-in toolkits: every file of that
//   folder is written by this and none by hand. With --check nothing is written: it fails when a page isn't up to date.
//   (Its --guide <dir> is another guide's folder reference/blocks, where the pages' links are right.)
//
//   --engine <paperboat-catalog>      makes each package's catalog
//   --catalog <package>=<file.json>   or takes it from a file (any number)
//   --src <dir>                       the packages' source folders; default engine/toolkit/src. A toolkit of another
//                                     repository may leave texts out (they are listed); a built-in one may not
//   --title <title>                   the hub's title
//
// Fails, writing nothing, when a text and the catalog don't agree.
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { parseArgs } from "node:util";
import { kitThemes } from "./blockDrawing.ts";
import { type Catalog, type Files, GUIDE, guideBlocks, sourceOf, type Toolkit, toolkitHub } from "./toolkitDocs.ts";

const root = path.join(import.meta.dirname, "../..");
const builtin = path.join(root, "engine/toolkit/src");
const { values: o, positionals } = parseArgs({
  allowPositionals: true,
  options: {
    engine: { type: "string" },
    catalog: { type: "string", multiple: true, default: [] },
    src: { type: "string", default: builtin },
    title: { type: "string", default: "Simplicial toolkits" },
    guide: { type: "string" },
    check: { type: "boolean", default: false },
  },
});
const [out, ...named] = o.guide ? [o.guide] : positionals;
if (!out || (o.guide && positionals.length) || (o.check && !o.guide))
  throw new Error(
    "usage: npm run docs:toolkits -- <out> [--engine <paperboat-catalog>] [--catalog <package>=<file>]... [<package>...]\n" +
      "       npm run docs:blocks -- [--check] --engine <paperboat-catalog>",
  );
// it removes what it didn't write there, so never from a folder of other pages
if (o.guide && !path.resolve(o.guide).split(path.sep).join("/").endsWith(`/${GUIDE}`))
  throw new Error(`--guide ${o.guide}: give a guide's folder ${GUIDE}`);

const files = new Map(
  o.catalog.map((c) => {
    const at = c.indexOf("=");
    if (at < 1) throw new Error(`--catalog ${c}: give it as <package>=<file.json>`);
    return [c.slice(0, at), c.slice(at + 1)];
  }),
);
const inSource = fs
  .readdirSync(o.src)
  .filter((d) => fs.existsSync(path.join(o.src, d, "toolkit.toml")))
  .sort();
const packages = named.length ? named : files.size ? [...files.keys()] : inSource;

function catalogOf(name: string): Catalog {
  const file = files.get(name);
  if (file) return JSON.parse(fs.readFileSync(file, "utf8"));
  if (!o.engine) throw new Error(`${name}: no catalog (--catalog ${name}=<file>) and no --engine to make one`);
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "toolkit-docs-"));
  try {
    const descriptor = path.join(dir, "descriptor.toml");
    fs.writeFileSync(descriptor, `domain = "docs"\nimport = [${JSON.stringify(name)}]\n`);
    return JSON.parse(execFileSync(o.engine, [descriptor], { encoding: "utf8", maxBuffer: 64 << 20 }));
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
}

const toolkits: Toolkit[] = packages.map((name) => ({
  name,
  catalog: catalogOf(name),
  source: sourceOf(path.join(o.src, name)),
}));
const missing = new Map<string, string[]>();
const options = {
  themes: kitThemes(),
  strict: path.resolve(o.src) === builtin,
  report: (file: string, what: string) => missing.set(file, [...(missing.get(file) ?? []), what]),
  // the guide has a page of every built-in block
  elsewhere: (type: string) =>
    fs.readdirSync(builtin).find((t) => fs.existsSync(path.join(builtin, t, type, "doc.md"))),
};
const count = (made: Files) => [...made.keys()].filter((p) => p.endsWith(".svg")).length / 2;
const write = (made: Files) => {
  for (const [p, text] of made) {
    fs.mkdirSync(path.dirname(path.join(out, p)), { recursive: true });
    fs.writeFileSync(path.join(out, p), text);
  }
};

if (o.guide) {
  const made = guideBlocks(toolkits, { ...options, index: fs.readFileSync(path.join(o.src, "index.md"), "utf8") });
  const there = (fs.existsSync(out) ? fs.readdirSync(out, { recursive: true, encoding: "utf8" }) : [])
    .filter((f) => fs.statSync(path.join(out, f)).isFile())
    .map((f) => f.split(path.sep).join("/"));
  const old = there.filter((f) => !made.has(f)),
    changed = [...made].filter(
      ([p, text]) => !there.includes(p) || fs.readFileSync(path.join(out, p), "utf8") !== text,
    );
  if (o.check && old.length + changed.length) {
    const files = [...changed.map(([p]) => p), ...old.map((p) => `${p} (goes)`)];
    console.error(
      "The blocks' pages aren't up to date. Remake them, then commit them: " +
        `npm run docs:blocks -- --engine engine/build/tools/paperboat-catalog\n  ${files.join("\n  ")}`,
    );
    process.exit(1);
  }
  if (!o.check) {
    for (const f of old) fs.rmSync(path.join(out, f));
    write(made);
  }
  console.log(`${packages.length} toolkits, ${count(made)} blocks, ${o.check ? "up to date" : "written"} in ${out}`);
  if (old.length) console.log(`gone: ${old.join(", ")}`);
} else {
  const hub = toolkitHub(toolkits, { ...options, title: o.title });
  // <out>: new, empty, or ours (its hub.toml says h_toolkits), emptied first
  const mine = path.join(out, ".paperboat/hub.toml");
  if (fs.existsSync(out) && fs.readdirSync(out).length) {
    if (!fs.existsSync(mine) || !/^id = "h_toolkits"$/m.test(fs.readFileSync(mine, "utf8")))
      throw new Error(`${out}: not empty, and not a toolkits hub this wrote; give a new or empty folder`);
    fs.rmSync(out, { recursive: true });
  }
  write(hub);
  console.log(`${packages.length} toolkits, ${count(hub)} blocks, to ${out}`);
}
if (missing.size)
  console.log(`not complete:${[...missing].map(([file, what]) => `\n  ${file}: ${what.join(", ")}`).join("")}`);
