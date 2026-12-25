// End to end: F1 in the page (paperboat-ui docs/export.md), as App has it (docs.ts f1Key, DocsWindow). With the focus in
// a panel or a dialog it opens that one's page and heading in the docs window, from the docs built beside the page
// (web/dist/docs, web/scripts/docs-site.ts); with nothing that has one, it shows the window or closes it. A refusal of
// the engine's (its id in X-Paperboat-Msg) is a toast whose Learn more opens the engine's message's page there. No new
// window opens and nothing is loaded from elsewhere (window.open is a stand-in that writes down where it was sent).
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, ROOT, startApp, tempDir, testEnv } from "./harness.ts";

const HELP = path.join(ROOT, "web/dist/docs/reader/help.json");
/** Where the docs window stands for a help id: the page and heading the build's export gives it. */
const place = (id: string) => {
  const [page, heading] = (JSON.parse(fs.readFileSync(HELP, "utf8")).help[id] as string).split("#");
  return `/docs/${page}.html${heading ? `#${heading}` : ""}`;
};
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
    await f1("null", "/docs/index.html");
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
