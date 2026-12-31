// End to end: a flow has one run, and everybody who shows it watches it. Two people of a shared hub, each behind a
// gateway that says who they are to the station, and one person's two windows. The real engine, station and page,
// driven by Playwright. With SIMPLICIAL_E2E_SHOTS=<folder>, pictures of each moment.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test, type TestContext } from "node:test";
import { chromium, type Page } from "playwright-core";
import {
  browser,
  gateway,
  GATEWAY_TOKEN,
  missing,
  port,
  removeTemp,
  spawnServer,
  spawnStation,
  stopAll,
  tempDir,
  testEnv,
  waitFor,
  waitForServer,
  makeHubs,
} from "./harness.ts";
import { shortcut } from "./shortcuts.ts";

const SHOTS = process.env.SIMPLICIAL_E2E_SHOTS;

/** A step into an integrator, on a Scope and a Display, for a minute of real time. */
const flow = {
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration: 60, speed: 1 },
  flow: {
    nodes: [
      { id: "disturbance", type: "step", pos: [0, 0], params: { at: 0.5, value: 1 } },
      { id: "arm", type: "integrator", pos: [200, 0], params: {} },
      { id: "scope", type: "scope", pos: [440, 0], params: { inputs: 1 } },
      { id: "display", type: "display", pos: [440, 140], params: {} },
    ],
    edges: [
      { from: ["disturbance", "y"], to: ["arm", "u"] },
      { from: ["arm", "y"], to: ["scope", "a"] },
      { from: ["arm", "y"], to: ["display", "in"] },
    ],
  },
};

/** A matrix that turns singular after a second, into its inverse: a run of it fails there. */
const failing = {
  ...flow,
  flow: {
    nodes: [
      { id: "inertia", type: "constant", pos: [0, 0], params: { form: "matrix", value: "2 1; 1 2" } },
      { id: "push", type: "step", pos: [0, 140], params: { at: 1, value: -1.5 } },
      { id: "sum", type: "sum", pos: [220, 0], params: { signs: "++" } },
      { id: "inverse", type: "inverse", pos: [440, 0], params: {} },
    ],
    edges: [
      { from: ["inertia", "y"], to: ["sum", "a"] },
      { from: ["push", "y"], to: ["sum", "b"] },
      { from: ["sum", "y"], to: ["inverse", "a"] },
    ],
  },
};

/** The W key, on a Display, and a Switch. */
const driven = {
  ...flow,
  flow: {
    nodes: [
      { id: "forward", type: "key", pos: [0, 0], params: { key: "KeyW" } },
      { id: "display", type: "display", pos: [220, 0], params: {} },
      { id: "lights", type: "switch", pos: [0, 140], params: { initial: 0 } },
    ],
    edges: [{ from: ["forward", "pressed"], to: ["display", "in"] }],
  },
};

/** A Knob that starts at a variable's value, and a Gauge that ends at a formula. */
const dials = {
  ...flow,
  variables: [
    { name: "home", type: "number", value: 30 },
    { name: "rated", type: "number", value: 1500 },
  ],
  flow: {
    nodes: [
      { id: "heading", type: "knob", pos: [0, 0], params: { from: -180, to: 180, initial: { var: "home" } } },
      { id: "measured", type: "gauge", pos: [220, 0], params: { from: 0, to: { expr: "2 * rated" } } },
    ],
    edges: [{ from: ["heading", "y"], to: ["measured", "in"] }],
  },
};

/** A hub "lab" with its flows, its station and page server, and a browser. */
async function lab(t: TestContext, shared: boolean) {
  const tmp = tempDir("shared-run");
  const hub = path.join(tmp, "lab"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(hub);
  for (const [name, doc] of Object.entries({
    "swing.psf": flow,
    "balance.psf": flow,
    "inertia.psf": failing,
    "drive.psf": driven,
    "dials.psf": dials,
  }))
    fs.writeFileSync(path.join(hub, name), JSON.stringify(doc));
  fs.writeFileSync(
    cli,
    `#!/bin/sh\n[ "$*" = "hub list --json" ] || exit 1\necho '${JSON.stringify(makeHubs([{ id: "lab", name: "Lab", path: hub }]))}'\n`,
    { mode: 0o755 },
  );
  const env = testEnv(tmp, { PAPERBOAT_BIN: cli });
  const [web, station] = [await port(), await port()];
  const kids = [
    spawnServer(web, hub, env),
    spawnStation(station, hub, shared ? { ...env, PAPERBOAT_STATION_TOKEN: GATEWAY_TOKEN } : env),
  ];
  t.after(() => stopAll(kids).then(() => removeTemp(tmp)));
  await waitForServer(web);
  const [bin, args] = browser()!;
  const chrome = await chromium.launch({ executablePath: bin, args });
  t.after(() => chrome.close());
  const errors: string[] = [];
  /** A window on `file`, reaching the station at `via`. */
  const window = async (via: number, file = "swing.psf", width = 1280) => {
    const page = await (await chrome.newContext({ viewport: { width, height: 900 } })).newPage();
    page.setDefaultTimeout(30_000);
    page.on("pageerror", (e) => errors.push(e.message));
    const frames: string[] = [];
    (page as unknown as { frames_: string[] }).frames_ = frames;
    page.on("websocket", (ws) => {
      const keep = (way: string) => (f: { payload: string | Buffer }) => {
        const text = String(f.payload);
        if (/"type":"(run\.(queued|started|finished|starter|cancel)|graph\.run|flow\.watch|hello)"/.test(text))
          frames.push(`${way} ${text.slice(0, 160)}`);
      };
      ws.on("framesent", keep(">"));
      ws.on("framereceived", keep("<"));
    });
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${via}&open=lab:${file}`);
    await page.locator(".pg-flow .sum").filter({ hasText: file }).waitFor({ state: "attached" });
    await page.keyboard.press("Alt+3"); // the Board
    return page;
  };
  return { station, window, errors };
}

const dock = (page: Page) =>
  page.evaluate(() => {
    const state = document.querySelector<HTMLElement>(".run-state");
    const rest = document.querySelector<HTMLElement>(".notch-peek");
    const disc = rest?.querySelector<HTMLElement>(".pb-person");
    return {
      status: state?.dataset.status ?? "",
      words: rest?.querySelector(".notch-text")?.textContent ?? "",
      disc: disc?.getAttribute("aria-label") ?? "",
      lost: !!disc?.classList.contains("lost"),
      value: Number.parseFloat(document.querySelector('.pg-board [data-card="display"] output')?.textContent ?? ""),
    };
  });
type Dock = Awaited<ReturnType<typeof dock>>;
const until = async (what: string, page: Page, check: (d: Dock) => boolean) => {
  let seen: Dock | undefined;
  await waitFor(what, async () => check((seen = await dock(page))), 40_000, 200).catch((e) => {
    throw new Error(`${e.message}: ${JSON.stringify(seen)}`);
  });
};
const running = (d: Dock) => d.status === "running";
/** Esc for the run: an open run notch (a window's own run opens it) takes the first one. */
const esc = async (page: Page) => {
  if (await page.locator(".notch[data-open]").count()) await page.keyboard.press("Escape");
  await page.keyboard.press("Escape");
};
const toast = (page: Page, text: string) => page.locator(".toast").filter({ hasText: text }).waitFor();
/** The window in a view mode, nothing focused and the pointer over nothing. */
const view = async (page: Page, mode: string) => {
  await page.getByText(mode, { exact: true }).click();
  await page.mouse.move(4, 4);
  await page.evaluate(() => (document.activeElement as HTMLElement | null)?.blur());
};
/** Back on the Board's page, where the dock is read. */
const board = async (page: Page) => {
  await view(page, "Navigator");
  await page.keyboard.press("Alt+3");
};
/** With SIMPLICIAL_E2E_SHOTS, the moment as the person at `page` has it: light and dark, wide and at 900, with the run
 *  notch at rest and open. */
async function shot(page: Page, name: string) {
  if (!SHOTS) return;
  const was = await page.evaluate(() => document.documentElement.dataset.theme);
  const asking = (await page.locator(".dialog").count()) > 0;
  if (!asking) await view(page, "Commander"); // the pictures show the flow too, with the Board under it
  const all = async (end: string) => {
    for (const width of [1280, 900]) {
      await page.setViewportSize({ width, height: 900 });
      for (const theme of ["light", "dark"]) {
        await page.evaluate((t) => (document.documentElement.dataset.theme = t), theme);
        await page.waitForTimeout(500);
        await page.screenshot({ path: path.join(SHOTS, `${name}-${theme}-${width}${end}.png`) });
      }
    }
    await page.setViewportSize({ width: 1280, height: 900 });
  };
  await all("");
  if (!asking) {
    await page.keyboard.press(shortcut(".")); // the notch, open
    await all("-open");
    await page.keyboard.press(shortcut("."));
    // the focus is on the notch's key now, which opens it again as it comes back from a dialog: let it go
    await page.evaluate(() => (document.activeElement as HTMLElement | null)?.blur());
  }
  if (!asking) await board(page);
  await page.evaluate((t) => {
    if (t) document.documentElement.dataset.theme = t;
    else delete document.documentElement.dataset.theme;
  }, was);
}

test("two people of a shared hub: one run of a flow, watched by both, stopped after asking", {
  skip: missing,
  timeout: 420_000,
}, async (t) => {
  const { station, window, errors } = await lab(t, true);
  const [viaAda, viaBo] = [await gateway(t, station, "ada", "Ada", 1), await gateway(t, station, "bo", "Bo", 2)];
  const ada = await window(viaAda),
    bo = await window(viaBo);

  await ada.keyboard.press(shortcut("r"));
  await until("Ada's run on her page", ada, running);
  await until("Ada's run on Bo's page, by name", bo, (d) => running(d) && d.disc === "Ada's run" && d.value > 0);
  assert.equal((await dock(ada)).disc, ""); // her own, from this window
  await shot(bo, "watching");

  // another person's run is stopped only after asking, and Cancel has the focus
  const question = bo.locator(".dialog").filter({ hasText: "Ada is running swing.psf. Stop it?" });
  await esc(bo);
  await question.waitFor();
  assert.match((await bo.evaluate(() => document.activeElement?.textContent)) ?? "", /^Cancel/);
  await shot(bo, "asking");
  await bo.keyboard.press("Enter");
  await question.waitFor({ state: "detached" });
  assert.ok(running(await dock(bo)));

  // over the flow too: Esc clears a selection first, and only then is it the run's
  await view(bo, "Commander");
  await bo.locator('.pg-flow .react-flow__node[data-id="arm"]').click();
  await bo.locator(".pg-flow .react-flow__node.selected").waitFor();
  await esc(bo);
  await bo.locator(".pg-flow .react-flow__node.selected").waitFor({ state: "detached" });
  assert.equal(await bo.locator(".dialog").count(), 0);
  await esc(bo);
  await question.waitFor();
  await bo.keyboard.press("Enter");
  await question.waitFor({ state: "detached" });
  await board(bo);

  // Bo's flow of another file waits for Ada's, and says so
  const other = await window(viaBo, "balance.psf");
  await other.keyboard.press(shortcut("r"));
  await until("Bo's run waits after Ada's", other, (d) => d.words.startsWith("after") && d.disc === "Ada's run");
  await shot(other, "waiting");
  await esc(other);
  await until("his own queued run is cancelled without asking", other, (d) => d.status === "cancelled");
  await other.close();

  await esc(bo);
  await question.getByRole("button", { name: "Stop", exact: true }).click();
  await until("stopped, for Ada", ada, (d) => d.status === "cancelled");
  await until("and for Bo, Ada's disc staying", bo, (d) => d.status === "cancelled" && d.disc === "Ada's run");
  await toast(ada, "Bo stopped your run");
  await shot(ada, "stopped-by");
  await shot(bo, "ended");

  // Ada goes while her run goes: Bo's dock counts down; she is back and holds it
  await ada.keyboard.press(shortcut("r"));
  await until("the next run", bo, running);
  // a change of his own while it goes is for the next run, and says so
  await bo.getByRole("button", { name: "Variable", exact: true }).click();
  await toast(bo, "Counts for the next run");
  await shot(bo, "next-run");
  await ada.context().close();
  await until("the countdown", bo, (d) => /^in \d+ s$/.test(d.words) && d.lost);
  await shot(bo, "lost");
  const back = await window(viaAda);
  await until("held again", bo, (d) => running(d) && !d.lost && !d.words.startsWith("in "));
  await until(
    "the run so far, from another window",
    back,
    (d) => d.disc === "Your run in another window" && d.value > 0,
  );
  await shot(back, "own-other-window");
  await esc(back); // hers: no question
  await until("she stops it", bo, (d) => d.status === "cancelled");
  assert.equal(await back.locator(".dialog").count(), 0);

  // she goes and nobody of hers comes: her run is stopped, and Bo is told why
  await until("and she sees it", back, (d) => d.status === "cancelled");
  await back.keyboard.press(shortcut("r"));
  await until("a run again", bo, running).catch((e) => {
    const of = (p: Page) => (p as unknown as { frames_: string[] }).frames_.slice(-10).join("\n");
    throw new Error(`${e.message}\nBACK\n${of(back)}\nBO\n${of(bo)}`);
  });
  await back.context().close();
  await until("stopped, she gone", bo, (d) => d.status === "cancelled" && d.disc === "Ada's run" && d.lost);
  await toast(bo, "Ada disconnected");
  await shot(bo, "disconnected");

  // a run that fails is said to both, with whose it was
  const [fails, sees] = [await window(viaAda, "inertia.psf"), await window(viaBo, "inertia.psf")];
  await fails.keyboard.press(shortcut("r"));
  await until("failed, for Bo", sees, (d) => d.status === "failed" && d.disc === "Ada's run");
  await toast(sees, "Ada's run failed");
  await shot(sees, "failed");
  // it is news to who was there when it ended: a window that opens the flow afterwards, the starter's own person's
  // too, is shown it, not told
  for (const via of [viaBo, viaAda]) {
    const late = await window(via, "inertia.psf");
    await until("failed, for one who comes later", late, (d) => d.status === "failed");
    await late.waitForTimeout(1000); // nothing marks that no toast will come
    assert.equal(await late.locator(".toast").filter({ hasText: "run failed" }).count(), 0);
  }
  assert.deepEqual(errors, []);
});

test("one person's two windows: the second watches the first's run and stops it without a question", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { station, window, errors } = await lab(t, false);
  const first = await window(station),
    second = await window(station);
  await first.keyboard.press(shortcut("r"));
  await until("the run in the first", first, running);
  await until("in the second", second, (d) => running(d) && d.disc === "Your run in another window" && d.value > 0);
  assert.equal((await dock(first)).disc, "");
  await view(second, "Commander"); // over the flow with nothing selected, Esc is the run's
  await esc(second);
  await until("stopped from the second", first, (d) => d.status === "cancelled");
  assert.equal(await second.locator(".dialog").count(), 0);
  assert.deepEqual(errors, []);
});

test("after another window's run, what is changed here since wins over what that run left and worked out", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { station, window, errors } = await lab(t, false);
  const first = await window(station, "dials.psf"),
    second = await window(station, "dials.psf");
  /** The Knob's number, and the Gauge's end or what its card says instead. */
  const cards = async (when: string, page: Page, knob: string, end: string) => {
    let seen: unknown;
    const check = async () => {
      const now = await page.evaluate(() => {
        const card = (id: string) => document.querySelector(`.pg-board [data-card="${id}"]`);
        return [
          card("heading")?.querySelector("output")?.textContent?.trim(),
          card("measured")?.querySelector('[role="meter"]')?.getAttribute("aria-valuemax") ??
            card("measured")?.querySelector(".instrument-hint")?.textContent,
        ];
      });
      seen = now;
      return now[0] === knob && now[1] === end;
    };
    await waitFor(when, check).catch((e) => {
      throw new Error(`${e.message}: ${JSON.stringify(seen)}`);
    });
  };
  const unworked = "Run to work out its formula";
  await cards("before a run", second, "30", unworked);

  await first.keyboard.press(shortcut("r"));
  await cards("the run, in the second window", second, "30", "3000");
  const knob = first.locator('.pg-board [data-card="heading"] .dial-control');
  await waitFor("the Knob to work", async () => (await knob.getAttribute("inert")) === null);
  await knob.press("End");
  await cards("turned in the first window", second, "180", "3000");
  await esc(first);
  await until("stopped", second, (d) => d.status === "cancelled");
  await cards("after the run", second, "180", "3000");

  const set = async (name: string, text: string) => {
    await second.locator(".var-row-head").filter({ hasText: name }).click();
    const value = second.locator(".vedit label").filter({ hasText: "value" }).locator("input");
    await value.fill(text);
    await value.press("Enter");
  };
  await set("rated", "1000");
  await cards("the formula's variable changed", second, "180", unworked);
  await set("home", "60");
  await cards("the start changed", second, "60", unworked);

  // a window that comes after the run has what it left, and nothing to tell whether its formulas' numbers still hold
  const late = await window(station, "dials.psf");
  await until("the ended run, for one who comes later", late, (d) => d.status === "cancelled");
  await late.waitForTimeout(1000); // nothing marks that no number will come
  await cards("after the run had ended", late, "180", unworked);
  assert.deepEqual(errors, []);
});

test("in a shared hub a person's keys go to their own run, not to another's they watch", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { station, window, errors } = await lab(t, true);
  const ada = await window(await gateway(t, station, "ada", "Ada", 1), "drive.psf"),
    bo = await window(await gateway(t, station, "bo", "Bo", 2), "drive.psf");
  await ada.keyboard.press(shortcut("r"));
  await until("Ada's run", ada, (d) => running(d) && d.value === 0);
  await until("Ada's run on Bo's page", bo, (d) => running(d) && d.value === 0);
  // her controls on the Board are hers to work: on Bo's page they are as they are without a run of his
  const stands = (page: Page) => page.locator('.pg-board [data-card="lights"] .switch-face').getAttribute("inert");
  await waitFor("the Switch to work for Ada", async () => (await stands(ada)) === null);
  assert.equal(await stands(bo), "", "Bo can't work the Switch of Ada's run");
  await ada.keyboard.down("w");
  await until("her key, for Ada", ada, (d) => d.value === 1);
  await until("her key, for Bo", bo, (d) => d.value === 1);
  await ada.keyboard.up("w");
  await until("let go", bo, (d) => d.value === 0);
  await bo.keyboard.down("w");
  await bo.waitForTimeout(500); // nothing marks that nothing will come
  assert.equal((await dock(bo)).value, 0);
  await bo.keyboard.up("w");
  assert.deepEqual(errors, []);
});

test("one person's second window, and theirs after a reload, work the run's keys and its Switch", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { station, window, errors } = await lab(t, false);
  const first = await window(station, "drive.psf"),
    second = await window(station, "drive.psf");
  await first.keyboard.press(shortcut("r"));
  await until("the run in the first", first, (d) => running(d) && d.value === 0);
  const lights = (page: Page) => page.locator('.pg-board [data-card="lights"]').getByRole("switch");
  const works = async (page: Page, on: boolean) => {
    await until("the run in this window", page, (d) => running(d) && d.value === 0);
    await page.keyboard.down("w");
    await until("the key", page, (d) => d.value === 1);
    await page.keyboard.up("w");
    await until("let go", page, (d) => d.value === 0);
    await lights(page).click();
    for (const p of [first, second])
      await waitFor("the Switch, in both", async () => (await lights(p).getAttribute("aria-checked")) === `${on}`);
  };
  await works(second, true);
  // a reload keeps the station and not the flow, which the person opens again
  await first.goto(`${first.url()}&open=lab:drive.psf`);
  await first.locator(".pg-flow .sum").filter({ hasText: "drive.psf" }).waitFor({ state: "attached" });
  await first.keyboard.press("Alt+3");
  await works(first, false);
  assert.deepEqual(errors, []);
});
