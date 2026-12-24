// End to end: the keys pressed in the window reach the run that goes (Key, Key Hold, a Switch's `key`), and only then: not
// while someone types, behind a dialog or the search; a held one is let go when the window loses the focus. The real
// engine, station and page.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, sleep, startApp, tempDir, testEnv } from "./harness.ts";

const CTRL = 2;
const CODES = { w: ["KeyW", 87], d: ["KeyD", 68], f: ["KeyF", 70], " ": ["Space", 32] } as const;
type Letter = keyof typeof CODES;

test("Key, Key Hold and a Switch's key react to the keyboard while the run goes", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("run-keys");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  const blocks = [
    ["space", { type: "key", params: {} }, "pressed"],
    ["w", { type: "key", params: { key: "w" } }, "pressed"],
    ["d", { type: "key_hold", params: { key: "KeyD" } }, "held"],
    ["f", { type: "switch", params: { key: "F", initial: 0 } }, "y"],
  ] as const;
  fs.writeFileSync(
    path.join(folder, "drive.psf"),
    JSON.stringify({
      paperboat: 1,
      station: { name: "scratchpad" },
      run: { duration: 120, speed: 1 },
      flow: {
        nodes: blocks.flatMap(([id, block], i) => [
          { id, ...block, pos: [0, 140 * i] },
          { id: `${id}-is`, type: "display", pos: [300, 140 * i], params: {} },
        ]),
        edges: blocks.map(([id, , port]) => ({ from: [id, port], to: [`${id}-is`, "in"] })),
      },
    }),
  );
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { page } = app;
  try {
    const { cmd, run, until, settled, key, mouse } = page;
    const turn = (type: "keyDown" | "keyUp", k: Letter) =>
      cmd("Input.dispatchKeyEvent", { type, key: k, code: CODES[k][0], windowsVirtualKeyCode: CODES[k][1] });
    const [down, up] = [(k: Letter) => turn("keyDown", k), (k: Letter) => turn("keyUp", k)];
    const value = (id: string) =>
      `Number.parseFloat(document.querySelector('.pg-board [data-card="${id}-is"] output')?.textContent)`;
    const shows = (id: string, n: number, when: string) => until(`${id} = ${n} ${when}`, `${value(id)} === ${n}`);
    /** Long enough for a key that got through to be seen on its card. */
    const stays = async (id: string, n: number, when: string) => {
      await sleep(400);
      assert.equal(await run<number>(value(id)), n, `${id} ${when}`);
    };
    const status = () => run<string>(`document.querySelector(".run-state").dataset.status`);
    const dialog = `document.querySelector('[role="dialog"][aria-modal="true"]')`;

    await cmd("Page.navigate", { url: app.url("drive.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("drive.psf")`, 40000);
    await key("3", "Digit3", 51, 1); // Alt 3: the Board
    await until("the Board", `document.querySelector('.pg-board [data-card="f-is"]')`);
    await settled();

    // Run with the mouse: it is Stop from then on and has the focus, and Space, a Key's own default, is the run's
    if (!(await run<boolean>(`!!document.querySelector(".notch[data-open]")`))) await key(".", "Period", 190, CTRL);
    await until("the run notch", `document.querySelector(".notch[data-open]")`);
    await settled();
    await mouse(`document.querySelector('.run-player button[aria-label="Run"]')`);
    await shows("space", 0, "at the start");
    await down(" ");
    await shows("space", 1, "while it is held");
    await up(" ");
    await shows("space", 0, "let go");
    assert.equal(await status(), "running", "Space pressed Stop");

    await down("w");
    await shows("w", 1, "while it is held");
    await down("d");
    await shows("d", 1, "with another key held");
    await up("w");
    await shows("w", 0, "let go");
    await shows("d", 1, "still held");
    await up("d");
    await shows("d", 0, "let go");
    await down("f");
    await up("f");
    await shows("f", 1, "flipped by its key");

    // what is typed, and a key behind a dialog with the focus on nothing, are not the run's
    await key("k", "KeyK", 75, CTRL);
    await until("the search", `document.querySelector(".search input") === document.activeElement`);
    await down("w");
    await stays("w", 0, "while someone types");
    await up("w");
    await key("Escape", "Escape", 27);
    await until("the search closed", `!document.querySelector(".search")`);
    await key(",", "Comma", 188, CTRL);
    await until("Settings", dialog);
    await run(`document.activeElement.blur()`);
    await down("w");
    await stays("w", 0, "behind a dialog");
    await up("w");
    await key("Escape", "Escape", 27);
    await until("Settings closed", `!${dialog}`);

    // held as the window loses the focus, or as the search opens over it
    await down("w");
    await shows("w", 1, "held again");
    await run(`dispatchEvent(new Event("blur"))`);
    await shows("w", 0, "once the window lost the focus");
    await up("w");
    await down("w");
    await shows("w", 1, "held under the search");
    await key("k", "KeyK", 75, CTRL);
    await until("the search", `document.querySelector(".search input")`);
    await up("w");
    await shows("w", 0, "let go in the search");
    await key("Escape", "Escape", 27);
    await until("the search closed", `!document.querySelector(".search")`);

    // the page's own keys stay as they are: Esc stops the run (an open notch takes the first one)
    if (await run<boolean>(`!!document.querySelector(".notch[data-open]")`)) await key("Escape", "Escape", 27);
    await key("Escape", "Escape", 27);
    await until("the run stopped", `document.querySelector(".run-state").dataset.status === "cancelled"`);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
