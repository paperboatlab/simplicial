// What people typed for 19 things to do, before they had seen Simplicial's names (126 words), and the row each must
// find: among the first three for 85 of 100 of them. A word nobody finds goes in here together with its fix.
import assert from "node:assert/strict";
import { readdirSync, readFileSync, statSync } from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { fileMenu } from "@paperboatlab/ui/workspace";
import { indexRows, searchRows } from "@paperboatlab/ui";
import { fileItems, registry, type Do, type View } from "../src/menus.ts";
import { blockItems, searchItems } from "../src/searchItems.ts";
import { BLOCK_WORDS, COMMAND_WORDS, FORM_WORDS } from "../src/searchWords.ts";
import type { BlockDef } from "../src/protocol.ts";

const TYPED: [want: string[], typed: string[]][] = [
  [["Sum"], ["add signals", "sum", "plus block", "combine two inputs", "sumation", "combine two"]],
  [["Gain"], ["multiply by 3", "gain", "scale signal", "times three", "multiply", "amplify", "gian"]],
  [["Integrator"], ["integrator", "integrate", "velocity to position", "1/s", "integral", "int block"]],
  [
    ["Saturation", "Clamp"],
    ["saturation", "limit", "clamp signal", "min max", "limiter", "clamp", "saturaton"],
  ],
  [["Transfer function"], ["transfer function", "tf block", "second order", "laplace", "tf", "num den"]],
  [
    ["Scope", "Graph"],
    ["scope", "plot signal", "show graph", "grahp", "plot", "oscilloscope", "graph signal", "display"],
  ],
  [["Random number"], ["noise", "random signal", "white noise", "disturbance", "random", "noize"]],
  [["Sine"], ["sine wave", "sin", "signal generator", "sinus source", "sin wave", "sinus", "oscillator"]],
  [
    ["Transport delay", "Delay"],
    ["delay", "time delay", "transport delay", "shift signal", "delai", "lag"],
  ],
  [["Run"], ["run", "start simulation", "play", "simulat", "start", "simulate", "go"]],
  [["Cancel"], ["stop", "abort", "stop simulation", "kill run", "halt sim", "kill"]],
  [
    ["Save results…"],
    ["export results", "save data", "to csv", "log to file", "save results", "export data", "to file", "write csv"],
  ],
  [["Run settings…"], ["stop time", "simulation time", "duration", "run 20s", "end time", "sim length"]],
  [
    ["Toolkits…"],
    [
      ...["add blocks", "block library", "install toolbox", "extensions"],
      ...["libraries", "more blocks", "add-ons", "package manager"],
    ],
  ],
  [["New flow"], ["new diagram", "new model", "new file", "blank canvas", "blank page", "new", "clear canvas"]],
  [
    ["Arrange blocks"],
    ["auto arrange", "align blocks", "tidy up", "clean layuot", "align", "arrange", "layout", "auto layout"],
  ],
  [["Theme: Dark"], ["dark mode", "theme", "night mode", "colors"]],
  [["Keyboard shortcuts"], ["shortcuts", "keyboard shortcuts", "hotkeys", "keybindings", "keyboard", "help keys"]],
];

// the engine's own blocks as their sources name them: a folder for each, and the waves in signal/blocks.toml
const TOOLKITS = path.join(import.meta.dirname, "../../engine/toolkit/src");
const dirs = (at: string) => readdirSync(at).filter((n) => statSync(path.join(at, n)).isDirectory());
const TYPES = dirs(TOOLKITS)
  .flatMap((kit) => dirs(path.join(TOOLKITS, kit)).filter((b) => !["docs", "generator", "web"].includes(b)))
  .map((b) => (b === "lamp" ? "enum" : b)) // the Lamp's type
  .concat(readFileSync(path.join(TOOLKITS, "signal/blocks.toml"), "utf8").match(/(?<=^type = ")\w+/gm)!);

// where a block's name isn't its type's
const NAMES: Record<string, string> = {
  comment: "Note",
  enum: "Lamp",
  function: "f(t)",
  multiply: "Matrix multiply",
  scale: "Scale matrix",
  state_space: "State space",
  transfer_fn: "Transfer function",
  view3d: "3D view",
  zoh: "Zero-order hold",
  zpk: "Zero-pole-gain",
};
const label = (type: string) => NAMES[type] ?? type[0].toUpperCase() + type.slice(1).replaceAll("_", " ");

const none = () => {};
const act = new Proxy({} as Do, { get: () => none });
const view: View = {
  mode: "navigator",
  page: "flow",
  flowInView: true,
  station: true,
  hidden: () => false,
  focus: false,
  console: false,
  theme: "system",
  running: false,
  whyNot: "",
  resultsWhy: "",
  restartWhy: "",
  flow: { lock: "", undo: false, redo: false, copy: false, paste: false, arrange: true, picked: false },
  board: false,
  sampleTimes: false,
};
const file = fileItems(
  fileMenu({
    ...{ noun: "flow", workspace: null, file: true, hubs: true, recent: [], onNew: none, onOpenFile: none },
    ...{ onOpenFolder: none, onConnect: none, onSave: none, onSaveAs: none, onCloseFile: none },
    ...{ onCloseWorkspace: none, onSettings: none },
  }),
  false,
);
const commands = [...file, ...registry(view, act)];
const blocks = TYPES.map((type) => ({
  type,
  label: label(type),
  kind: "function",
  inputs: [],
  outputs: [],
  params: [],
  forms: Object.keys(FORM_WORDS[type] ?? {}).map((name) => ({ name, inputs: [], outputs: [] })),
}));
const items = searchItems({
  ...{ commands, blocks: blockItems(blocks as BlockDef[], { place: none }), stations: [], url: "" },
  ...{ openStation: none, variables: [], varValues: {}, showVariables: none },
});
const index = indexRows(items.map((it) => ({ ...it, name: it.label, can: !it.disabled })));

test("what people typed finds its row among the first three, 85 times of 100", () => {
  const names = new Set(items.map((it) => it.label));
  const missed = TYPED.flatMap(([want, typed]) => {
    for (const w of want) assert.ok(names.has(w), `no row is called ${w}`);
    return typed.filter(
      (q) =>
        !searchRows(index, q)
          .slice(0, 3)
          .some((f) => want.includes(f.row.name)),
    );
  });
  const all = TYPED.flatMap(([, typed]) => typed).length;
  assert.ok(missed.length <= all * 0.15, `${missed.length} of ${all} not found: ${missed.join(", ")}`);
});

test("every command says what it does and has other words; so has every block of the engine", () => {
  for (const [id, { description, alias }] of Object.entries(COMMAND_WORDS)) {
    assert.ok((description ?? "").length <= 80, `${id}: ${description?.length} letters`);
    assert.ok(alias.length >= 4 && alias.length <= 8 && alias.every((a) => a.length <= 24), id);
  }
  // the kit has the words of File and Focus mode, and Search… is in no list
  const own = commands.filter((c) => !c.quiet && !c.id.startsWith("file.") && c.id !== "view.focus");
  assert.deepEqual(
    own.filter((c) => !c.description || !c.alias).map((c) => c.id),
    [],
  );
  assert.deepEqual(
    TYPES.filter((t) => !BLOCK_WORDS[t] && !FORM_WORDS[t]),
    [],
  );
  const forms = Object.entries(FORM_WORDS).flatMap(([type, by]) => Object.values(by).map((w) => [type, w] as const));
  for (const [type, { description }] of forms) assert.ok(description, type);
  for (const [type, alias] of [...Object.entries(BLOCK_WORDS), ...forms.map(([t, w]) => [t, w.alias] as const)]) {
    assert.ok(TYPES.includes(type), `no block is of type ${type}`);
    assert.ok(alias.length >= 4 && alias.length <= 8 && alias.every((a) => a.length <= 24), type);
  }
});

test("a name typed whole is the first row", () => {
  for (const it of items) assert.equal(searchRows(index, it.label)[0].row.name, it.label);
});

test("a dial, a potentiometer, a meter and a tank find the Board's controls and dials", () => {
  for (const [typed, want] of [
    ["dial", ["Knob", "Gauge"]],
    ["potentiometer", ["Knob", "Slider"]],
    ["meter", ["Gauge", "Level"]],
    ["tank", ["Level"]],
  ] as const) {
    const found = searchRows(index, typed).slice(0, want.length);
    assert.deepEqual(found.map((f) => f.row.name).sort(), [...want].sort(), typed);
  }
});
