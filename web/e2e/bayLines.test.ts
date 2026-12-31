// The lines over the flow (an example's, a file that is gone, what a file needs, a missing board, why a run was refused)
// lie over the Station page: in Navigator that page, the one before the Flow, slides up behind it, above the bay, and
// covered them but for their last 14 px. What lies on top at each line's middle is the line: Playwright counts a covered
// line as visible, and the page above is inert, which elementFromPoint looks past. On the test station of
// engine/tests/replacement-station, which has a Station page.
// SIMPLICIAL_E2E_SHOTS=<folder>: pictures of each, light and dark.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import type { RunSettings, StationFlow } from "../src/protocol.ts";
import { standInBoard } from "./boardStation.ts";
import { waitFor } from "./harness.ts";
import { pairFlow, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";
import { HOST, skip } from "./stationFixture.ts";

const LINES = ".pages.bay :is(.example-banner, .pb-banner, .needs-notice)";

/** A flow of this station's that runs as `run` says; `lift`: with a subsystem file linked into it. */
const flow = (run: RunSettings, lift = false): StationFlow => ({
  ...pairFlow,
  station: { name: "tiny" },
  run,
  flow: {
    ...pairFlow.flow,
    groups: lift
      ? [{ id: "lift", kind: "subsystem", nodes: [], pos: [0, 440], source: { path: "lift-control.pss" } }]
      : [],
  },
});
/** It records two toolkits this computer hasn't. */
const PSS = {
  paperboat: 1,
  kind: "subsystem",
  name: "lift-control",
  toolkits: [
    { name: "control", version: "^0.3.1" },
    { name: "vision", version: "^0.1.0" },
  ],
  flow: { nodes: [{ id: "k", type: "lqr", pos: [0, 0] }], edges: [] },
};

/** What `paperboat package check` answers, asked about anything: it isn't installed, and one package fits. */
const missing = (page: Page) =>
  page.route("**/__paperboat/package/check*", (route) =>
    route.fulfill({
      json: (route.request().postDataJSON() as { kind: string; name: string }[]).map(({ kind, name }) => ({
        kind,
        name,
        range: "",
        state: "missing",
        have: null,
        from: null,
        install: { package: name, version: "1.2.0", update: false },
      })),
    }),
  );

/** The lines that something covers at their middle. The page above is inert, which elementFromPoint looks past: nothing
 *  is inert while it is asked. */
const covered = (p: Page) =>
  p.evaluate((lines) => {
    const inert = [...document.querySelectorAll("[inert]")];
    for (const e of inert) e.removeAttribute("inert");
    const under = [...document.querySelectorAll(lines)].flatMap((line) => {
      const box = line.getBoundingClientRect();
      const top = document.elementFromPoint(box.x + box.width / 2, box.y + box.height / 2);
      if (line.contains(top)) return [];
      return [`"${line.textContent?.slice(0, 50)}" under ${top?.closest("[class]")?.className}`];
    });
    for (const e of inert) e.setAttribute("inert", "");
    return under;
  }, LINES);

/** Every one of the `count` lines there is lies on top, once the pages have slid to their places. */
async function onTop(p: Page, count: number, what: string) {
  await waitFor(`${what}: ${count} lines`, async () => (await p.locator(LINES).count()) === count);
  await p.evaluate(() =>
    Promise.all(
      document
        .getAnimations()
        .filter((a) => a instanceof CSSTransition)
        .map((a) => a.finished.catch(() => {})),
    ),
  );
  const under = await covered(p);
  await pictures(p, what);
  assert.deepEqual(under, [], what);
}

async function pictures(p: Page, what: string) {
  const shots = process.env.SIMPLICIAL_E2E_SHOTS;
  if (!shots) return;
  for (const scheme of ["light", "dark"] as const) {
    await p.emulateMedia({ colorScheme: scheme });
    await p.waitForTimeout(1500); // the theme's cross-fade
    await p.screenshot({ path: path.join(shots, `lines-${what.replaceAll(/[ ,]+/g, "-")}-${scheme}.png`) });
  }
  await p.emulateMedia({ colorScheme: "light" });
  await p.waitForTimeout(1500); // no cross-fade is under way when the next one is asked
}

/** The lines in each layout (Alt M goes on to the next one), wide and narrow. */
async function everywhere(p: Page, count: number, what: string) {
  for (const layout of ["navigator", "commander", "lookout"]) {
    await waitFor(layout, async () => (await p.locator(".win").getAttribute("data-mode")) === layout);
    for (const [wide, width] of [
      ["wide", 1440],
      ["narrow", 800],
    ] as const) {
      await p.setViewportSize({ width, height: 900 });
      await onTop(p, count, `${what} ${layout} ${wide}`);
    }
    await p.keyboard.press("Alt+m");
  }
  await p.setViewportSize({ width: 1440, height: 900 });
}

test("the lines over the flow lie over the Station page, each of them, in every layout", {
  skip,
  timeout: 300_000,
}, async (t) => {
  const w = await windows(t, flow({ duration: 0.1, on: "another-package/board" }, true), {}, HOST);
  fs.writeFileSync(path.join(w.folder, "lift-control.pss"), JSON.stringify(PSS));
  fs.writeFileSync(path.join(w.folder, "rover.psf"), JSON.stringify(flow({ duration: 0.1, on: "rover/mk2" })));
  // a hub of Paperboat's has its file, and with it a trash
  fs.mkdirSync(path.join(w.folder, ".paperboat"), { recursive: true });
  fs.writeFileSync(path.join(w.folder, ".paperboat/hub.toml"), 'schema = 3\nid = "one"\nname = "one"\n');

  // a missing board and what a subsystem needs, then "Moved to the trash" over both
  const { a, b, url, errors } = w;
  await missing(a);
  await a.goto(url);
  await taken(a);
  await onTop(a, 2, "needs and missing board");
  // the Station page is up there, behind them: without this the test would say nothing
  const [page, line] = await a.evaluate(
    (lines) =>
      [".pg-station", lines].map((at) => {
        const { top = 0, bottom = 0 } = document.querySelector(at)?.getBoundingClientRect() ?? {};
        return { top, bottom };
      }),
    LINES,
  );
  assert.ok(page.top < line.top && page.bottom > (line.top + line.bottom) / 2, JSON.stringify([page, line]));
  // the other window trashes the file: the window that did it closes it, this one says so, with Restore and Save as
  await missing(b);
  await b.goto(url);
  await taken(b);
  await b.locator(".ws-well").click();
  await b.waitForFunction(() => document.activeElement?.closest(".hub-fly .files-tree"));
  await b.locator(".hub-fly .file-row").filter({ hasText: "same.psf" }).focus();
  await b.keyboard.press("Delete");
  await a.getByText("Moved to the trash", { exact: true }).waitFor();
  await everywhere(a, 3, "gone, needs and missing board");

  // an example's line, over the same
  await b.goto(`${url.replace("same.psf", "rover.psf")}&example=simplicial/01-furuta&name=Furuta`);
  await b.locator(".example-banner").waitFor();
  await everywhere(b, 2, "example and missing board");

  // why a run on a board was refused
  const c = await w.fresh();
  const board = await standInBoard(c, w.station);
  await c.goto(url.replace("same.psf", "rover.psf"));
  await taken(c);
  await c.keyboard.press(shortcut(".")); // the run controls, which watch the board
  await waitFor("the board watched", () => board.asked.some((m) => m.type === "target.watch" && !!m.on));
  board.now({
    refused: { why: "rights", text: "No right to open /dev/ttyACM0", command: "sudo usermod -aG dialout $USER" },
  });
  await c.getByText("No right to open /dev/ttyACM0").first().waitFor();
  await everywhere(c, 1, "refused");
  assert.deepEqual(errors, []);
});
