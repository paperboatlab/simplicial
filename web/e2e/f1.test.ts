// End to end: F1 in the page (paperboat-ui docs/export.md), as App has it (docs.ts f1Key, DocsWindow). With the focus in
// a panel or a dialog it opens that one's page and heading in the docs window, from the docs built beside the page
// (web/dist/docs, web/scripts/build.ts); with nothing that has one, it shows the window or closes it. A refusal of
// the engine's (its id in X-Paperboat-Msg) is a toast whose Learn more opens the engine's message's page there. No new
// window opens and nothing is loaded from elsewhere (window.open is a stand-in that writes down where it was sent).
import assert from "node:assert/strict";
import fs from "node:fs";
import http from "node:http";
import path from "node:path";
import { test } from "node:test";
import { chromium } from "playwright-core";
import helpIds from "../../docs/export/help-ids.json" with { type: "json" };
import {
  browser,
  missing,
  port,
  removeTemp,
  ROOT,
  spawnServer,
  startApp,
  stopAll,
  tempDir,
  testEnv,
  waitForServer,
  makeHubs,
} from "./harness.ts";
import { shortcut, shortcutModifier } from "./shortcuts.ts";
import { skip as noSolver, SOLVER } from "./solverStation.ts";

const HELP = path.join(ROOT, "web/dist/docs/reader/help.json");
const CONTENTS = path.join(ROOT, "web/dist/docs/reader/contents.json");
/** Where the docs window stands for a help id: the page and heading the build's export gives it. */
const place = (id: string) => {
  const [page, heading] = (JSON.parse(fs.readFileSync(HELP, "utf8")).help[id] as string).split("#");
  return `/docs/${page}.html${heading ? `#${heading}` : ""}`;
};
/** The docs' first page, where a window opened with nothing focused starts: the docs name it (docs/.paperboat/reader.toml). */
const first = () => `/docs/${JSON.parse(fs.readFileSync(CONTENTS, "utf8")).contents.root.id}.html`;
/** Where the open docs window stands, its page loaded and dressed; "" while it is closed or loading. */
const AT = `(() => { const w = document.querySelector(".pb-docs-window"), f = w?.querySelector(".pb-docs-frame");
  if (!w || w.classList.contains("closed") || !f?.contentDocument?.getElementById("pb-app-look")) return "";
  return f.contentWindow.location.pathname + f.contentWindow.location.hash; })()`;

test("F1: the docs window at the focused panel or dialog's page; Learn more on an engine's refusal", {
  skip: missing || (fs.existsSync(HELP) ? false : "no docs in the page build (npm run build, with a connection)"),
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("f1");
  const folder = path.join(tmp, "flows"),
    home = path.join(tmp, "home");
  fs.mkdirSync(folder);
  fs.mkdirSync(home);
  // the flow it opens, empty (as file.test.ts has it)
  fs.writeFileSync(
    path.join(folder, "loop.psf"),
    `${JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: { nodes: [], edges: [] } }, null, 2)}\n`,
  );
  const env = testEnv(tmp, { HOME: home });
  const app = await startApp(tmp, { folder, env });
  const { page } = app;
  try {
    const { cmd, run, until, settled, key } = page;
    // where the page sends a new window: written down, nothing opened
    await cmd("Page.addScriptToEvaluateOnNewDocument", {
      source: "window.open = (url) => { window.__opened = String(url); return null; };",
    });
    // a flow on its station (as file.test.ts opens one): its panels; then closed (Ctrl W), the station page
    await cmd("Page.navigate", { url: app.url("loop.psf") });
    await until(
      "the flow on its station",
      `!document.querySelector(".pcol")?.hidden && (document.querySelector(".pg-flow .sum")?.textContent ?? "").startsWith("loop.psf")`,
      40000,
    );
    await settled();
    // a close before the page has taken the flow, with the CPU throttled below, can find it changed and ask about it
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);

    const stands = (where: string) => until(`the docs window at ${where}`, `(${AT}) === ${JSON.stringify(where)}`);
    /** F1 with the window's own page focused, where its opening put the keys: closed, and the keys back. */
    const shut = async () => {
      await key("F1", "F1", 112);
      await until("the docs window closed", `document.querySelector(".pb-docs-window").classList.contains("closed")`);
    };
    /** F1 with the focus on `focus` (an expression for an element, or null: nothing focused): the window comes to
     *  `where`, and is closed again. */
    const f1 = async (focus: string, where: string) => {
      const took = await run<boolean>(
        `(() => { document.activeElement?.blur?.(); const e = ${focus}; e?.focus(); return !e || document.activeElement === e; })()`,
      );
      assert.ok(took, `the focus on ${focus}`);
      await key("F1", "F1", 112);
      await stands(where);
      await shut();
    };
    // the first thing in it that takes the focus: not disabled, not in a page Navigator isn't showing (inert), not hidden
    const inside = (
      id: string,
    ) => `([...document.querySelectorAll('[data-help="${id}"] button, [data-help="${id}"] input, [data-help="${id}"] [tabindex]')]
      .find((e) => !e.disabled && !e.closest("[inert]") && e.getClientRects().length > 0) ?? null)`;

    // the Flow page (Alt 2): Navigator shows the Station page first and keeps the others inert
    await key("2", "Digit2", 50, 1);
    await until("the Flow page", `!document.querySelector(".pg-flow")?.inert`);
    // nothing focused: the docs, on their first page the first time
    await f1("null", first());
    for (const id of ["simplicial.panel.flow", "simplicial.panel.variables"]) {
      assert.ok(await run<boolean>(`!!${inside(id)}`), `${id} has something to focus`);
      await f1(inside(id), place(id));
    }
    // closed under a CI runner's speed (simplicial#418): the starter the close loads behind Start settles slowly, and
    // a change after it settled once must not make Start's switch of folder ask about a flow nobody sees
    await cmd("Emulation.setCPUThrottlingRate", { rate: 6 });
    await key("w", "KeyW", 87, 2);
    await until("Start", inside("simplicial.page.start"));
    await f1("null", place("simplicial.panel.variables")); // nothing focused: the window where it was left
    await f1(inside("simplicial.page.start"), place("simplicial.page.start"));
    // Settings (Ctrl ,): a kit dialog, its id from the HelpScope
    await key(",", "Comma", 188, 2);
    await until("Settings", `document.querySelector('[data-help="simplicial.dialog.settings"]')`);
    await f1(inside("simplicial.dialog.settings"), place("simplicial.dialog.settings"));
    await key("Escape", "Escape", 27);
    await until("Settings closed", `!document.querySelector('[data-help="simplicial.dialog.settings"]')`);

    // Open folder… (Ctrl Shift O; a browser has no system dialog, so the path typed): F1 there, then a folder that
    // isn't, which the engine refuses with its message's id
    await key("O", "KeyO", 79, 2 | 8);
    await until("Open folder", `document.querySelector('[data-help="simplicial.dialog.open-folder"] input')`);
    await f1(inside("simplicial.dialog.open-folder"), place("simplicial.dialog.open-folder"));
    // the path typed over what the dialog starts with (the workspace's own folder)
    await run(
      `(() => { const i = document.querySelector('[data-help="simplicial.dialog.open-folder"] input'); i.focus(); i.select(); })()`,
    );
    await cmd("Input.insertText", { text: path.join(tmp, "no such folder") });
    await key("Enter", "Enter", 13);
    // nothing is open on Start: no question about an untitled flow first (simplicial#418), the folder's refusal at once
    const asked = `[...document.querySelectorAll("button")].some((b) => b.textContent.trim() === "Don't save")`;
    await until(
      "the refusal's toast",
      `${asked} || [...document.querySelectorAll(".toast")].some((t) => t.textContent.includes("Can't change the workspace"))`,
      40000,
    );
    assert.equal(await run<boolean>(asked), false, "Start asks nothing about a flow it doesn't show");
    await cmd("Emulation.setCPUThrottlingRate", { rate: 1 });
    await until(
      "the refusal's toast",
      `[...document.querySelectorAll(".toast")].some((t) => t.textContent.includes("Can't change the workspace"))`,
    ).catch(async (e: Error) => {
      // what there is instead: the toasts, a dialog, the station page's opening
      const seen =
        await run<string>(`JSON.stringify({ toasts: [...document.querySelectorAll(".toast")].map((t) => t.textContent),
          dialogs: [...document.querySelectorAll("[role=dialog], dialog")].map((d) => d.textContent?.slice(0, 200)),
          opening: [...document.querySelectorAll(".ws-opening, [role=status]")].map((d) => d.textContent?.slice(0, 200)) })`);
      throw new Error(`${e.message}\n${seen}`);
    });
    const TOAST = `[...document.querySelectorAll(".toast")].find((t) => t.textContent.includes("Can't change the workspace"))`;
    assert.match(await run<string>(`${TOAST}.textContent`), /no such folder/, "the engine's words");
    await page.mouse(`${TOAST}.querySelector("button.toast-more")`);
    await stands(place("simplicial.msg.no-folder")); // Learn more: the engine's message
    assert.equal(await run("window.__opened ?? ''"), "", "no new window");
    const loaded = await run<string[]>(
      `[window, document.querySelector(".pb-docs-frame").contentWindow].flatMap((w) => w.performance.getEntriesByType("resource").map((e) => e.name))`,
    );
    const elsewhere = loaded.filter(
      (u) => !u.startsWith(new URL(app.url("loop.psf")).origin) && !u.startsWith("data:"),
    );
    assert.deepEqual(elsewhere, [], "nothing from elsewhere");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

// F1 on a block (the solver station, whose PD is its own beside the built-in blocks): the block's page when the list the
// app is built from has it (docs/export/help-ids.json), else what F1 opened there before. Never for a station's block.
test("F1 on a block: its page, when the docs of this version have one", {
  skip: noSolver || missing || (fs.existsSync(HELP) ? false : "no docs in the page build"),
  timeout: 180_000,
}, async () => {
  const listed = new Set(helpIds.ids.map((e) => e.id));
  /** The place of `block` (its help id) if the list has it, else of `otherwise`. */
  const docs = (block: string, otherwise: string) => place(listed.has(block) ? block : otherwise);
  const blockId = (type: string) => `simplicial.block.${type.replaceAll("_", "-")}`;

  const tmp = tempDir("f1-block");
  const folder = path.join(tmp, "flows"),
    home = path.join(tmp, "home");
  fs.mkdirSync(folder);
  fs.mkdirSync(home);
  const at = (id: string, type: string, x: number) => ({ id, type, params: {}, pos: [x, 0] });
  fs.writeFileSync(
    path.join(folder, "flow.psf"),
    JSON.stringify({
      paperboat: 1,
      station: { name: "solver-station" },
      flow: { nodes: [at("u", "unit_delay", 0), at("r", "relay", 200), at("p", "pd", 400)], edges: [] },
    }),
  );
  const app = await startApp(tmp, { folder, env: testEnv(tmp, { HOME: home }), station: { bin: SOLVER } });
  const { page } = app;
  try {
    const { cmd, run, until, settled, mouse, click, key } = page;
    await cmd("Page.addScriptToEvaluateOnNewDocument", {
      source: "window.open = (url) => { window.__opened = String(url); return null; };",
    });
    await cmd("Page.navigate", { url: app.url("flow.psf") });
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40000);
    await key("2", "Digit2", 50, 1);
    await until("the Flow page", `!document.querySelector(".pg-flow")?.inert`);
    await settled();

    /** F1 with the focus where it is: the docs window comes to `where`; F1 again, from the window, puts it away and
     *  gives the keys back. */
    const f1 = async (where: string, what: string) => {
      await settled();
      // Re-opening the same page without a #heading makes DocsWindow call location.replace(url), reloading the iframe
      // asynchronously. Mark the previous document so we wait for the new one's onLoad (which attaches the iframe's F1
      // listener) instead of matching the stale document and losing the closing F1 mid-reload.
      const reloads = await run<boolean>(
        `(() => { const f = document.querySelector(".pb-docs-frame"), w = f?.contentWindow;
          if (!w || !f.contentDocument?.getElementById("pb-app-look")) return false;
          const now = w.location.pathname + w.location.hash;
          if (now !== ${JSON.stringify(where)} || now.includes("#")) return false;
          w.__pbOldDocs = true;
          return true; })()`,
      );
      await key("F1", "F1", 112);
      await until(
        `${what}: the docs window at ${where}`,
        `${reloads ? '!document.querySelector(".pb-docs-frame")?.contentWindow?.__pbOldDocs && ' : ""}(${AT}) === ${JSON.stringify(where)}`,
      );
      await key("F1", "F1", 112);
      await until("the docs window closed", `document.querySelector(".pb-docs-window").classList.contains("closed")`);
    };
    const node = (id: string) => `document.querySelector('.pg-flow .react-flow__node[data-id="${id}"]')`;
    const focusIn = (id: string) => `${node(id)}.contains(document.activeElement)`;
    const flowPanel = place("simplicial.panel.flow");
    // the flow is taken before React Flow has drawn its blocks
    await until("the blocks drawn", `${node("u")} && ${node("r")} && ${node("p")}`);
    await settled();

    await mouse(`${node("u")}.querySelector(".plate")`);
    await until("the Unit delay focused", focusIn("u"));
    await f1(docs(blockId("unit_delay"), "simplicial.panel.flow"), "a click on a block");

    // a double-click unfolds the plate into its card; a press outside closes it
    const field = `${node("u")}.querySelector('input[aria-label="initial"]')`;
    await mouse(`${node("u")}.querySelector(".plate")`, 2);
    await until("its card", field);
    await mouse(field);
    await until("the field focused", `document.activeElement === ${field}`);
    await f1(docs(blockId("unit_delay"), "simplicial.panel.flow"), "a field of its card");
    await mouse(`document.querySelector(".pg-flow .sum")`);
    await until("the card closed", `!${field}`);

    await run(`${node("u")}.focus()`);
    for (let i = 0; i < 12 && !(await run<boolean>(focusIn("r"))); i++) await key("Tab", "Tab", 9);
    assert.equal(await run<boolean>(`document.activeElement === ${node("r")}`), true, "Tab reaches the Relay");
    await f1(docs(blockId("relay"), "simplicial.panel.flow"), "Tab to a block");

    await mouse(`${node("p")}.querySelector(".plate, .block")`);
    await until("the PD focused", focusIn("p"));
    await f1(flowPanel, "a station's own block has no page");

    // several blocks, chosen with a box drawn from empty canvas above them
    const { mask, key: name, code, virtualKeyCode } = shortcutModifier();
    const [x, y, r, b] = await run<number[]>(
      `(() => { const all = [${node("u")}, ${node("r")}].map((n) => n.getBoundingClientRect());
        return [Math.min(...all.map((a) => a.x)) - 20, Math.min(...all.map((a) => a.y)) - 20,
          Math.max(...all.map((a) => a.right)) + 5, Math.max(...all.map((a) => a.bottom)) + 20]; })()`,
    );
    const drag = (type: string, px: number, py: number, buttons: number) =>
      cmd("Input.dispatchMouseEvent", { type, x: px, y: py, button: "left", buttons, clickCount: 1, modifiers: mask });
    await cmd("Input.dispatchKeyEvent", {
      type: "keyDown",
      key: name,
      code,
      windowsVirtualKeyCode: virtualKeyCode,
      modifiers: mask,
    });
    await drag("mouseMoved", x, y, 0);
    await drag("mousePressed", x, y, 1);
    for (let i = 1; i <= 8; i++) await drag("mouseMoved", x + ((r - x) * i) / 8, y + ((b - y) * i) / 8, 1);
    await drag("mouseReleased", r, b, 0);
    await cmd("Input.dispatchKeyEvent", { type: "keyUp", key: name, code, windowsVirtualKeyCode: virtualKeyCode });
    await until("both picked", `document.querySelectorAll(".pg-flow .react-flow__node.selected").length === 2`);
    await f1(flowPanel, "several blocks chosen with a box");

    // the library: the focus stays in its search, and F1 goes to the card chosen there
    await click(".pg-flow .key", "Add block");
    const chosenCard = `document.querySelector('.block-library .lib-cards [aria-selected="true"]')`;
    await until("the library", `document.activeElement?.closest(".block-library") && ${chosenCard}`);
    const library = async () => {
      const type = await run<string>(`/\\((\\w+)\\)/.exec(${chosenCard}.title)[1]`);
      await f1(docs(blockId(type), "simplicial.dialog.block-library"), `the library's ${type}`);
      return type;
    };
    const first = await library();
    await key("ArrowDown", "ArrowDown", 40);
    await until("another card", `!${chosenCard}.title.includes("(${first})")`);
    await library();
    await cmd("Input.insertText", { text: "discrete pd" });
    await until("the station's own card", `${chosenCard}?.title.includes("(dpd)")`);
    await f1(place("simplicial.dialog.block-library"), "a station's own card");
    // the first Escape takes the typed words out (the kit's find field), the second closes
    await key("Escape", "Escape", 27);
    await until("the words out", `document.querySelector('.block-library input').value === ""`);
    await key("Escape", "Escape", 27);
    await until("the library closed", `!document.querySelector(".block-library")`);

    // quick add (/): the same, in the kit's search
    await key("/", "Slash", 191);
    const chosenRow = `document.querySelector('.search.at [aria-selected="true"]')`;
    await until("quick add", `document.activeElement?.closest(".search.at") && ${chosenRow}`);
    const quick = async () => {
      const type = await run<string>(`${chosenRow}.id.replace("pb-search-b:", "")`);
      await f1(docs(blockId(type), "simplicial.dialog.search"), `quick add's ${type}`);
      return type;
    };
    const one = await quick();
    await key("ArrowDown", "ArrowDown", 40);
    await until("another row", `${chosenRow}.id !== "pb-search-b:${one}"`);
    await quick();
    await cmd("Input.insertText", { text: "discrete pd" });
    await until("the station's own row", `${chosenRow}?.id === "pb-search-b:dpd"`);
    await f1(place("simplicial.dialog.search"), "a station's own row");
    assert.equal(await run("window.__opened ?? ''"), "", "no new window");
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

// A guest of a shared hub has the page under the share's address, and its docs beside it there: none of them is asked for
// above it. The gateway is a stand-in: it takes the share's address off and says who asks, as Paperboat's does.
test("F1 for a guest of a shared hub: the docs come from under the share's address", {
  skip: missing || (fs.existsSync(HELP) ? false : "no docs in the page build"),
  timeout: 90_000,
}, async () => {
  const tmp = tempDir("f1-guest"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat"),
    base = "/h/one/simplicial",
    token = "x".repeat(48);
  fs.mkdirSync(folder);
  const hubs = JSON.stringify(makeHubs([{ id: "one", name: "Shared hub", path: folder }]));
  fs.writeFileSync(
    cli,
    `#!/bin/sh\ncase "$*" in\n"hub list --json") echo '${hubs}';;\n"settings --json") echo '{}';;\n"app list") echo '[]';;\n*) exit 1;;\nesac\n`,
    { mode: 0o755 },
  );
  const web = await port(),
    shared = await port(),
    env = testEnv(tmp, { PAPERBOAT_BIN: cli, PAPERBOAT_GATEWAY_TOKEN: token });
  const kids = [spawnServer(web, folder, env)];
  const outside: string[] = [],
    refused: string[] = [];
  const share = http.createServer((asked, answer) => {
    const url = asked.url ?? "/";
    if (!url.startsWith(`${base}/`)) {
      outside.push(url);
      return void answer.writeHead(404).end();
    }
    const headers = {
      ...asked.headers,
      "x-paperboat-gateway": token,
      "x-paperboat-base": base,
      "x-paperboat-hub-id": "one",
      "x-paperboat-hub-name": "Shared hub",
      "x-paperboat-session-id": "f1-guest",
      "x-paperboat-person-id": "f1-guest",
      "x-paperboat-person-name": "Test guest",
    };
    const on = http.request(
      { host: "127.0.0.1", port: web, method: asked.method, path: url.slice(base.length), headers },
      (got) => {
        if (url.startsWith(`${base}/docs/`) && got.statusCode !== 200) refused.push(`${got.statusCode} ${url}`);
        answer.writeHead(got.statusCode ?? 502, got.headers);
        got.pipe(answer);
      },
    );
    on.on("error", () => answer.writeHead(502).end());
    asked.pipe(on);
  });
  let chrome: Awaited<ReturnType<typeof chromium.launch>> | undefined;
  try {
    await new Promise<void>((done) => share.listen(shared, "127.0.0.1", done));
    await waitForServer(web);
    const [bin, args] = browser()!;
    chrome = await chromium.launch({ executablePath: bin, args });
    const page = await chrome.newPage({ viewport: { width: 1400, height: 900 } });
    await page.goto(`http://127.0.0.1:${shared}${base}/`);
    await page.locator('html[data-guest="1"] .menubar').waitFor();
    await page.keyboard.press("F1");
    const docs = page.frameLocator(".pb-docs-frame");
    await docs.getByRole("heading", { level: 1 }).waitFor();
    /** Where the docs window stands, from the server's own address. */
    const at = () =>
      page.evaluate(() => {
        const { pathname, hash } = document.querySelector<HTMLIFrameElement>(".pb-docs-frame")!.contentWindow!.location;
        return pathname + hash;
      });
    assert.equal(await at(), `${base}${first()}`);
    // on from there: a link in the page, then a dialog's own page
    await docs.locator('a[href$="tutorials/index.html"]:visible').first().click();
    await docs.getByRole("heading", { level: 1, name: "Tutorials and examples" }).waitFor();
    assert.equal(await at(), `${base}/docs/tutorials/index.html`);
    await docs.locator("#pb-app-look").waitFor({ state: "attached" }); // loaded: its keys are heard
    await page.keyboard.press("F1"); // from the window: closed
    await page.locator(".pb-docs-window.closed").waitFor({ state: "attached" });
    await page.keyboard.press(shortcut(","));
    await page.locator('[data-help="simplicial.dialog.settings"] button:enabled').first().focus();
    await page.keyboard.press("F1");
    const settings = `${base}${place("simplicial.dialog.settings")}`;
    await page.waitForFunction((where) => {
      const now = document.querySelector<HTMLIFrameElement>(".pb-docs-frame")?.contentWindow?.location;
      return now && now.pathname + now.hash === where;
    }, settings);
    assert.deepEqual(refused, [], "every file of the docs is there");
    assert.deepEqual(
      outside.filter((url) => url.includes("/docs/")),
      [],
      "none of the docs is asked for above the share's address",
    );
  } finally {
    await chrome?.close();
    share.closeAllConnections();
    share.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});
