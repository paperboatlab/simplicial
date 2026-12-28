// What a package's picture of a board is given (board/boardPicture.ts): which block has which pin, and what was built and
// run, nothing before; a block picked on it shows on the canvas. With a stand-in board between the page and a real
// station (boardStation.ts), and a stand-in package's web part installed beside a release, as webParts.test.ts has it.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { chromium } from "playwright-core";
import type { BlockDef } from "../src/protocol.ts";
import { standInBoard, UNO } from "./boardStation.ts";
import {
  browser,
  missing,
  port,
  removeTemp,
  ROOT,
  spawnServer,
  spawnStation,
  stopAll,
  tempDir,
  testEnv,
  waitFor,
  waitForServer,
} from "./harness.ts";

// the package's picture: all it was given, as words, and a key that picks its first pin's block
const PICTURE = `import { jsx } from "react/jsx-runtime";
function Picture({ board, onBlock }) {
  if (!board) return jsx("p", { className: "given", children: "no board" });
  const said = [
    board.target.short,
    board.plugged ? "plugged in" : "not plugged in",
    board.pins.map((p) => p.pin + " " + p.label).join(", "),
    board.size ? board.size.flash + " and " + board.size.ram + " bytes" : "not built",
    board.step_us === undefined ? "not run" : board.step_us + " us",
    board.dt + " s",
  ].join(" / ");
  return jsx("button", { type: "button", className: "given", onClick: () => onBlock(board.pins[0].block), children: said });
}
export function register(host) { host.registerInstrument("pin-picture", Picture, { size: "large", order: 0 }); }
`;

const DEFS: BlockDef[] = [
  {
    type: "pin-board",
    label: "The board",
    kind: "monitor",
    instrument: "pin-picture",
    inputs: [],
    outputs: [],
    params: [],
  },
  {
    type: "pin-level",
    label: "Level on a pin",
    kind: "function",
    inputs: [],
    outputs: [],
    params: [{ id: "pin", type: "enum", default: "D3", options: ["D2", "D3"], pins: "pwm" }],
    view: { compact: true },
  },
];

test("a package's picture of a board is given its pins and what was built and run there", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const tmp = tempDir("board-picture");
  const folder = path.join(tmp, "flows"),
    home = path.join(tmp, "home"),
    release = path.join(tmp, "release");
  fs.mkdirSync(path.join(release, "engine/toolkit"), { recursive: true });
  fs.mkdirSync(path.join(release, "lib/cmake/Paperboat"), { recursive: true });
  fs.mkdirSync(path.join(release, "web"));
  fs.copyFileSync(path.join(ROOT, "commands.toml"), path.join(release, "commands.toml"));
  fs.writeFileSync(path.join(release, "lib/cmake/Paperboat/PaperboatConfig.cmake"), "");
  fs.symlinkSync(path.join(ROOT, "web/dist"), path.join(release, "web/dist"));
  const installed = path.join(home, "toolkits", "boards");
  fs.mkdirSync(path.join(installed, "web-dist"), { recursive: true });
  fs.writeFileSync(path.join(installed, "toolkit.toml"), 'name = "boards"\n');
  fs.writeFileSync(path.join(installed, "web-dist", "index.js"), PICTURE);
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "flow.psf"),
    JSON.stringify({
      paperboat: 1,
      station: { name: "scratchpad" },
      run: { on: UNO.id, dt: 0.01 },
      flow: {
        nodes: [
          { id: "picture", type: "pin-board", pos: [0, 0] },
          { id: "level", type: "pin-level", pos: [260, 0] },
        ],
        edges: [],
      },
    }),
  );
  const env = testEnv(tmp, { PAPERBOAT_HOME: home, PAPERBOAT_RUNTIME_DIR: path.join(tmp, "run") });
  const web = await port(),
    station = await port();
  const kids = [spawnServer(web, folder, { ...env, PAPERBOAT_ROOT: release }), spawnStation(station, folder, env)];
  t.after(() => stopAll(kids).then(() => removeTemp(tmp)));
  await Promise.all([
    waitForServer(web),
    waitFor("the station", () => fs.existsSync(path.join(tmp, "run", `station-${station}.json`))),
  ]);
  const [bin, args] = browser()!;
  const chrome = await chromium.launch({ executablePath: bin, args });
  t.after(() => chrome.close());
  const page = await chrome.newPage();
  const errors: string[] = [];
  page.on("pageerror", (e) => errors.push(e.message));
  const board = await standInBoard(page, station, [UNO], DEFS);
  await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${station}&open=:flow.psf`);
  await page.locator(".react-flow__node").first().waitFor();
  await page.keyboard.press("Alt+3");
  const given = page.locator(".pg-board .given");
  await page.getByText("Uno R3 / plugged in / D3 Level on a pin / not built / not run / 0.01 s").waitFor();
  board.now({ size: { flash: 8500, ram: 510 }, step_us: 900 });
  await page.getByText("Uno R3 / plugged in / D3 Level on a pin / 8500 and 510 bytes / 900 us / 0.01 s").waitFor();
  board.now({ plugged: false });
  await page.getByText(/^Uno R3 \/ not plugged in /).waitFor();
  await given.click();
  await page.locator('.react-flow__node[data-id="level"].selected').waitFor();
  assert.deepEqual(errors, []);
});
