// End to end: the run controls of a flow on a board (protocol/README.md "Boards"). The real engine, station and page,
// with a stand-in between them for the board (boardStation.ts), which plays the states and refusals.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test, type TestContext } from "node:test";
import { chromium, type Page } from "playwright-core";
import { ON_BOARD, TO_BOARD } from "../src/locks.ts";
import type { ClientMsg, StationFlow, TargetDef } from "../src/protocol.ts";
import { PLUGGED, standInBoard, ROVER } from "./boardStation.ts";
import {
  browser,
  missing,
  port,
  removeTemp,
  spawnServer,
  stopAll,
  tempDir,
  testEnv,
  waitFor,
  waitForServer,
} from "./harness.ts";
import { node, pairFlow, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

const onBoard: StationFlow = { ...pairFlow, run: { on: ROVER.id } };
const well = (p: Page) => p.locator(".notch-content .pb-notch-well");
const says = (p: Page) => well(p).locator(".pb-notch-well-says");
const key = (p: Page, name: string) => p.locator(".notch-content").getByRole("button", { name, exact: true });

/** The run controls, open and still. */
async function controls(p: Page) {
  if (!(await p.locator(".notch[data-open]").count())) await p.keyboard.press(shortcut("."));
  await well(p).waitFor();
  await p.waitForTimeout(600);
}

/** How wide the run controls are now. */
const width = (p: Page) =>
  p.locator(".notch-content").evaluate(async (e) => {
    await new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok)));
    return e.getBoundingClientRect().width;
  });

async function opened(t: TestContext, seed = onBoard, targets?: TargetDef[]) {
  const w = await windows(t, seed);
  const board = await standInBoard(w.a, w.station, targets);
  await w.a.goto(w.url);
  await taken(w.a);
  return { ...w, board };
}

test("Run, Upload and End it on a board, the well saying how it stands, at one width", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a, url, board, errors } = await opened(t);
  const asked = (type: string) => board.asked.filter((m) => m.type === type);
  await controls(a);
  await says(a).getByText("Ready").waitFor();
  assert.equal(await well(a).locator(".pb-notch-well-name").textContent(), "Mk2");
  // the board stands where the replay, the time and the speed do
  assert.equal(await a.locator(".notch-content .run-time, .notch-content .run-speed").count(), 0);
  const wide = await width(a);
  const same = async (what: string) => {
    const now = await width(a);
    assert.ok(Math.abs(now - wide) < 1, `as wide while ${what}: ${now} and ${wide}`);
  };

  // Run: the program is written, built and sent, then the station follows the board
  await key(a, "Run").click();
  await waitFor("the page to send the flow", () => asked("target.run").length === 1);
  const run = asked("target.run")[0];
  assert.ok(run.type === "target.run");
  assert.equal(run.settings?.on, ROVER.id);
  assert.equal(run.settings?.solver, "rk4", "a board is sent a solver with fixed steps");
  for (const [state, word] of [
    ["writing", "Writing"],
    ["building", "Building"],
    ["sending", "Sending"],
  ] as const) {
    board.now({ state });
    await says(a).getByText(word).waitFor();
    await well(a).locator(".pb-notch-well-line").waitFor();
    assert.ok(await key(a, "Upload").isDisabled());
    await key(a, "Stop").waitFor();
    await same(word.toLowerCase());
  }
  // a sender that says how far it is takes the line on from there: half of the send is 79 of the line's 100
  board.now({ state: "sending", sent: 0.5 });
  await waitFor("the line halfway through the send", async () =>
    /width: 79(\.\d+)?%/.test((await well(a).locator(".pb-notch-well-line > i").getAttribute("style")) ?? ""),
  );
  board.send({ type: "run.started", run: "board-1", duration: 5 });
  board.now({ state: "running" });
  await says(a).locator(".notch-time").waitFor();
  assert.ok(await key(a, "Upload").isEnabled(), "a run can be left on the board");
  await same("running");
  await key(a, "Stop").click();
  await waitFor("the page to stop it", () => asked("run.cancel").length === 1);
  board.send({ type: "run.finished", run: "board-1", status: "cancelled" });
  board.now({ state: "ready" });
  await says(a).getByText("Ready").waitFor();

  // Upload: the board keeps it and runs it alone; End it while it is this flow that runs there
  await key(a, "Upload").click();
  await waitFor("the page to upload", () => asked("target.upload").length === 1);
  board.now({ state: "sending" });
  await says(a).getByText("Sending").waitFor();
  board.now({ state: "ready", uploaded: new Date(2026, 11, 28, 20, 31).getTime() / 1000 });
  await says(a).getByText("Uploaded 20:31").waitFor();
  await key(a, "End it").waitFor();
  await same("it runs alone");

  // the window remembers it when the flow is opened again, and offers Upload once the flow is another
  await a.goto(url);
  await taken(a);
  await controls(a);
  await key(a, "End it").waitFor();
  await node(a, "u").click();
  await a.keyboard.press("Delete");
  await node(a, "u").waitFor({ state: "detached" });
  await controls(a);
  await key(a, "Upload").waitFor();
  await says(a).getByText("Uploaded 20:31").waitFor();
  await a.keyboard.press(shortcut("z"));
  await node(a, "u").waitFor();
  await controls(a);
  await key(a, "End it").click();
  await waitFor("the page to end it", () => asked("target.end").length === 1);
  assert.deepEqual(asked("target.end")[0], { type: "target.end", on: ROVER.id });
  board.now({ uploaded: undefined });
  await says(a).getByText("Ready").waitFor();
  await same("ready again");

  // pulled out: greyed, with the reason
  board.now({ plugged: false });
  await says(a).getByText("Not plugged in").waitFor();
  assert.ok((await key(a, "Run").isDisabled()) && (await key(a, "Upload").isDisabled()));
  assert.equal(await key(a, "Run").getAttribute("title"), "Run: No Mk2 is plugged in");
  await same("not plugged in");
  assert.deepEqual(errors, []);
});

test("with no board plugged in, a greyed Run offers the board's emulator", {
  skip: missing,
  timeout: 90_000,
}, async (t) => {
  const { a, board, errors } = await opened(t, onBoard, [{ ...ROVER, emulator: true }]);
  await controls(a);
  await says(a).getByText("Ready").waitFor();
  const cable = "No Mk2 is plugged in; check the cable, many only charge";
  board.now({ plugged: false, ports: [], refused: { why: "unplugged", text: cable } });
  await says(a).getByText("Not plugged in").waitFor();
  assert.ok(await key(a, "Run").isDisabled());
  assert.equal(
    await key(a, "Run").getAttribute("title"),
    "Run: Plug in the Mk2, or choose Emulated Mk2 in Run settings",
  );
  // an emulator keeps no program: Upload says what it did
  assert.equal(await key(a, "Upload").getAttribute("title"), `Upload: ${cable}`);
  assert.deepEqual(errors, []);
});

test("a refusal is one sentence over the flow, and one about a block picks it", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, board, errors } = await opened(t);
  await controls(a);
  await says(a).getByText("Ready").waitFor();
  const text = "The Mk2 has no screen: Display works on this computer only";
  board.now({ refused: { why: "block", text, node: "u" } });
  const banner = a.locator(".pb-banner").filter({ hasText: text });
  await banner.waitFor();
  await a.locator('.pg-flow .react-flow__node.selected[data-id="u"]').waitFor();
  await banner.getByRole("button", { name: "Take it out" }).click();
  await node(a, "u").waitFor({ state: "detached" });
  await banner.waitFor({ state: "detached" });

  // a busy port is what the last press met: its sentence stands, with no key, and the next press tries again
  board.now({ refused: { why: "busy", text: "Another program holds /dev/ttyACM0" } });
  const held = a.locator(".pb-banner").filter({ hasText: "Another program holds" });
  await held.waitFor();
  assert.equal(await held.getByRole("button").count(), 0);
  await controls(a);
  await says(a).getByText("Port busy").waitFor();
  assert.ok(await key(a, "Upload").isEnabled());
  await key(a, "Run").click();
  await waitFor("the page to send the flow", () => board.asked.some((m) => m.type === "target.run"));
  board.now({ state: "writing", refused: undefined });
  await held.waitFor({ state: "detached" });
  await says(a).getByText("Writing").waitFor();
  assert.deepEqual(errors, []);
});

test("while the board runs, its program's numbers go to it as they are set; the rest waits for a new Run", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, board, errors } = await opened(t);
  const asked = (type: string) => board.asked.filter((m) => m.type === type);
  const add = a.locator(".pg-flow").getByRole("button", { name: "Add block" });
  const why = () => add.locator("..").getAttribute("title");
  const value = async (id: string) => {
    await node(a, id).locator(".plate").dblclick();
    return node(a, id).locator('[aria-label="value"]');
  };
  await controls(a);
  await says(a).getByText("Ready").waitFor();
  await key(a, "Run").click();
  await waitFor("the page to send the flow", () => asked("target.run").length === 1);
  board.now({ state: "building" });
  await says(a).getByText("Building").waitFor();
  assert.ok(await add.isDisabled());
  assert.equal(await why(), TO_BOARD);

  board.send({ type: "run.started", run: "board-1", duration: 5 });
  board.now({ state: "running", live: [{ node: "x", setting: "value" }] });
  await says(a).locator(".notch-time").waitFor();
  assert.ok(await add.isDisabled());
  assert.equal(await why(), ON_BOARD);
  const live = await value("x");
  assert.ok(await live.isEnabled());
  await live.fill("40");
  assert.equal(asked("target.set").length, 0, "nothing goes while it is being typed");
  await live.press("Enter");
  await waitFor("the page to send the number", () => asked("target.set").length === 1);
  assert.deepEqual(asked("target.set")[0], { type: "target.set", node: "x", setting: "value", value: 40 });
  await a.keyboard.press("Escape");
  assert.ok(await (await value("y")).isDisabled(), "a setting the program can't take now");
  await a.keyboard.press("Escape");

  board.send({ type: "run.finished", run: "board-1", status: "cancelled" });
  board.now({ state: "ready", live: undefined });
  await add.and(a.locator(":enabled")).waitFor();
  assert.equal(await (await value("x")).inputValue(), "40", "the flow has the number too");
  assert.equal(asked("target.set").length, 1);
  assert.deepEqual(errors, []);
});

test("a port this account may not use: said at the board and at Port, with the command to copy, until it works", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, board, errors } = await opened(t);
  await a.context().grantPermissions(["clipboard-read", "clipboard-write"]);
  await controls(a);
  await says(a).getByText("Ready").waitFor();
  const text = "Your account may not use /dev/ttyACM0",
    command = "sudo sh /usr/share/paperboat/allow-board.sh 1209 0001";
  board.now({ refused: { why: "rights", text, command } });
  await says(a).getByText("No access").waitFor();
  assert.equal(await key(a, "Run").getAttribute("title"), `Run: ${text}`);
  assert.ok((await key(a, "Run").isDisabled()) && (await key(a, "Upload").isDisabled()));
  const banner = a.locator(".pb-banner").filter({ hasText: text });
  await banner.locator("code").getByText(command).waitFor();
  await banner.getByRole("button", { name: "Copy" }).click();
  await waitFor(
    "the command on the clipboard",
    async () => (await a.evaluate(() => navigator.clipboard.readText())) === command,
  );

  await a.locator(".menubar .menu-title").filter({ hasText: /^Run$/ }).click();
  await a.locator(".menu .menu-item").filter({ hasText: "Run settings" }).click();
  const port = a.locator(".run-settings .set-row").filter({ has: a.locator(".sl").getByText("Port", { exact: true }) });
  await port.getByText(text).waitFor();
  await port.locator("code").getByText(command).waitFor();
  await port.getByRole("button", { name: "Copy" }).waitFor();
  await a.keyboard.press("Escape");

  // the cable out: said at the board and at Port, with no line over the flow to stand there for good
  const cable = "No Mk2 is plugged in; check the cable, many only charge";
  board.now({ plugged: false, ports: [], refused: { why: "unplugged", text: cable } });
  await says(a).getByText("Not plugged in").waitFor();
  assert.equal(await key(a, "Run").getAttribute("title"), `Run: ${cable}`);
  assert.equal(await a.locator(".pb-banner").count(), 0);

  // it works now: the station says so by itself
  board.now({ plugged: true, ports: PLUGGED.ports, refused: undefined });
  await banner.waitFor({ state: "detached" });
  await controls(a);
  await says(a).getByText("Ready").waitFor();
  assert.ok(await key(a, "Run").isEnabled());
  assert.deepEqual(errors, []);
});

test("on a board the run controls fit a narrow window, 960×600 at 125 %, in every view", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a, board, errors } = await opened(t);
  await a.setViewportSize({ width: 768, height: 480 });
  const fits = () =>
    a.locator(".notch-content").evaluate(async (c) => {
      await new Promise((ok) => requestAnimationFrame(() => requestAnimationFrame(ok)));
      const room = (c.parentElement as Element).getBoundingClientRect(),
        box = c.getBoundingClientRect();
      return c.scrollWidth <= c.clientWidth + 1 && box.left >= room.left - 0.5 && box.right <= room.right + 0.5;
    });
  // the keys are pictures at this width: each says which it is, in its name and in its title, greyed or not
  await controls(a);
  const titled = (name: string, begins: string) =>
    waitFor(`${name}'s title`, async () =>
      (await key(a, name).getAttribute("title"))!.startsWith(`${name}: ${begins}`),
    );
  for (const name of ["Run", "Upload"]) {
    assert.equal(await key(a, name).innerText(), "");
    await titled(name, "sends the flow to the Mk2");
  }
  await a.getByRole("button", { name: /^Rover Mk2 on .*Opens the target in Run settings$/ }).waitFor();
  board.now({ plugged: false });
  for (const name of ["Run", "Upload"]) await titled(name, "No Mk2 is plugged in");
  const views = a.locator(".modes [role=radio]");
  for (let view = 0; view < (await views.count()); view++) {
    await views.nth(view).click();
    // in Navigator each page in turn; the other views show both
    for (const page of view ? [""] : ["Alt+2", "Alt+3"]) {
      if (page) await a.keyboard.press(page);
      for (const [state, more] of [
        ["ready", { plugged: true, uploaded: undefined }],
        ["not plugged in", { plugged: false, uploaded: undefined }],
        ["uploaded", { plugged: true, uploaded: new Date(2026, 11, 28, 20, 31).getTime() / 1000 }],
      ] as const) {
        board.now(more);
        await a.mouse.move(2, 2);
        await controls(a);
        assert.ok(await fits(), `${state}, view ${view} ${page}`);
      }
    }
  }
  assert.deepEqual(errors, []);
});

// a shared hub: the gateway's headers and the station are fixtures, as in guestStation.test.ts
test("in a shared hub a guest sees the board, and only the host can run a flow on it", {
  skip: missing,
  timeout: 90_000,
}, async () => {
  const tmp = tempDir("guest-board"),
    folder = path.join(tmp, "hub"),
    cli = path.join(tmp, "paperboat");
  fs.mkdirSync(folder, { recursive: true });
  const hubs = JSON.stringify([{ id: "one", name: "Shared hub", path: folder }]);
  fs.writeFileSync(
    cli,
    `#!/bin/sh
case "$*" in
  "hub list --json") echo '${hubs}';;
  "settings --json") echo '{}';;
  "app list") echo '[]';;
  *) exit 1;;
esac
`,
    { mode: 0o755 },
  );
  const web = await port(),
    stationPort = await port(),
    token = "x".repeat(48);
  const kids = [spawnServer(web, folder, { ...testEnv(tmp, { PAPERBOAT_BIN: cli }), PAPERBOAT_GATEWAY_TOKEN: token })];
  let chrome: Awaited<ReturnType<typeof chromium.launch>> | undefined;
  try {
    await waitForServer(web);
    const [bin, args] = browser() ?? [];
    chrome = await chromium.launch({ executablePath: bin, args });
    const context = await chrome.newContext({
      extraHTTPHeaders: {
        "X-Paperboat-Gateway": token,
        "X-Paperboat-Hub-Id": "one",
        "X-Paperboat-Hub-Name": "Shared hub",
        "X-Paperboat-Session-Id": "guest-board-test",
        "X-Paperboat-Person-Id": "guest-board-test",
        "X-Paperboat-Person-Name": "Test guest",
        "X-Paperboat-Station": String(stationPort),
      },
      viewport: { width: 1400, height: 900 },
    });
    const a = await context.newPage();
    const asked: string[] = [];
    let stands = (_more: object) => {};
    await a.routeWebSocket("**/ws/station/*", (socket) => {
      socket.onMessage((data) => {
        const message = JSON.parse(String(data)) as ClientMsg;
        asked.push(message.type);
        if (message.type !== "target.watch") return;
        stands = (more) => socket.send(JSON.stringify({ type: "target.state", on: message.on, ...PLUGGED, ...more }));
        stands({});
      });
      for (const message of [
        {
          type: "hello",
          protocol: "paperboat/0",
          engine: "scratchpad",
          station: { visible: false },
          run: { duration: 10 },
        },
        { type: "catalog", blocks: [], objects: [], connectors: {}, targets: [ROVER] },
        { type: "scene", entities: [] },
        { type: "graph.load", graph: { nodes: [], edges: [] } },
        { type: "variables.load", variables: [] },
      ])
        socket.send(JSON.stringify(message));
    });
    await a.goto(`http://127.0.0.1:${web}/`);
    await a.waitForFunction(() => document.title.includes("scratchpad"));
    await a.locator(".menubar .menu-title").filter({ hasText: /^Run$/ }).click();
    await a.locator(".menu .menu-item").filter({ hasText: "Run settings" }).click();
    await a.locator('.run-settings button.select[aria-label="Runs on"]').click();
    await a.locator(".select-menu .menu-item").filter({ hasText: ROVER.name }).click();
    await a.locator(".select-menu").waitFor({ state: "detached" });
    await a.keyboard.press("Escape");
    await a.locator(".run-settings").waitFor({ state: "detached" });

    await controls(a);
    await says(a).getByText("Ready").waitFor();
    for (const name of ["Run", "Upload"]) {
      assert.ok(await key(a, name).isDisabled(), name);
      assert.equal(
        await key(a, name).getAttribute("title"),
        `${name}: The board is plugged into the host's computer: only the host can run a flow on it.`,
      );
    }
    assert.deepEqual(
      asked.filter((type) => /^(target\.(run|upload|end|set))$/.test(type)),
      [],
    );

    // the host's computer stands in the way: the guest reads why, and gets no command to type on their own
    const text = "Your account may not use /dev/ttyACM0";
    stands({ refused: { why: "rights", text, command: "sudo true" } });
    await says(a).getByText("No access").waitFor();
    const banner = a.locator(".pb-banner").filter({ hasText: text });
    await banner.waitFor();
    assert.equal(await banner.locator("code").count(), 0);
    assert.equal(await banner.getByRole("button", { name: "Copy" }).count(), 0);
    await a.locator(".menubar .menu-title").filter({ hasText: /^Run$/ }).click();
    await a.locator(".menu .menu-item").filter({ hasText: "Run settings" }).click();
    await a.locator(".run-settings").getByText(text).waitFor();
    assert.equal(await a.locator(".run-settings .pb-command").count(), 0);
    await context.close();
  } finally {
    await chrome?.close();
    await stopAll(kids);
    removeTemp(tmp);
  }
});

const worked: StationFlow = {
  ...onBoard,
  flow: {
    nodes: [
      { id: "speed", type: "slider", params: { step: "0.5", initial: 2, unit: "rad/s" }, pos: [0, 0] },
      { id: "valve", type: "switch", params: { initial: false }, pos: [0, 180] },
      { id: "horn", type: "switch", params: { mode: "momentary" }, pos: [0, 360] },
      { id: "gear", type: "choice", params: { options: "slow, normal, fast", initial: 1 }, pos: [0, 540] },
      { id: "u", type: "display", pos: [360, 0] },
    ],
    edges: [{ from: ["speed", "y"], to: ["u", "in"] }],
  },
};

test("Upload confirms what each control of the Board keeps, and Cancel changes nothing", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { a, board, errors } = await opened(t, worked);
  const sent = () => board.asked.flatMap((m) => (m.type === "target.upload" ? [m] : []));
  const dialog = a.getByRole("dialog", { name: "Upload" });
  const speed = dialog.getByRole("textbox", { name: "speed" });
  const open = async () => {
    await controls(a);
    await key(a, "Upload").click();
    await dialog.waitFor();
  };
  await controls(a);
  await says(a).getByText("Ready").waitFor();

  // a line for each control, at where the flow starts it: a momentary switch is off, and has none
  await open();
  await dialog.getByText("These stay on the board until the next Upload.").waitFor();
  assert.deepEqual(await dialog.locator(".set-row b").allTextContents(), ["speed", "valve", "gear"]);
  assert.equal(await speed.inputValue(), "2");
  assert.equal(await dialog.getByRole("switch", { name: "valve" }).getAttribute("aria-checked"), "false");
  await dialog.getByText("normal").waitFor();
  if (process.env.SIMPLICIAL_E2E_SHOTS)
    for (const theme of ["light", "dark"]) {
      await a.evaluate((name) => (document.documentElement.dataset.theme = name), theme);
      await a.waitForTimeout(400);
      await a.screenshot({ path: path.join(process.env.SIMPLICIAL_E2E_SHOTS, `upload-dialog-${theme}.png`) });
    }
  await dialog.getByRole("button", { name: "Cancel" }).click();
  await dialog.waitFor({ state: "detached" });
  assert.equal(sent().length, 0);

  // a value changed here goes with this Upload, held to the slider's step, and Enter uploads
  await open();
  await speed.fill("7.3");
  await dialog.getByRole("switch", { name: "valve" }).click();
  await speed.press("Enter");
  await dialog.waitFor({ state: "detached" });
  await waitFor("the page to upload", () => sent().length === 1);
  assert.deepEqual(sent()[0].controls, { speed: 7.5, valve: 1, gear: 1 });

  // and the flow is as it was
  await open();
  assert.equal(await speed.inputValue(), "2");
  await a.keyboard.press("Escape");
  await dialog.waitFor({ state: "detached" });

  // during a run on the board: the values it stands at now, and Cancel leaves the run going
  board.send({ type: "run.started", run: "board-1", duration: 0 });
  board.now({ state: "running" });
  await says(a).locator(".notch-time").waitFor();
  board.send({ type: "signal", node: "speed", t: 0.1, v: 9 });
  board.send({ type: "signal", node: "gear", t: 0.1, v: 2 });
  await a.waitForTimeout(300);
  await open();
  assert.equal(await speed.inputValue(), "9");
  await dialog.getByText("fast").waitFor();
  await dialog.getByRole("button", { name: "Cancel" }).click();
  await dialog.waitFor({ state: "detached" });
  assert.equal(board.asked.filter((m) => m.type === "run.cancel").length, 0);
  assert.equal(sent().length, 1);
  // the focused key: Upload, so Enter alone sends what stands there
  await open();
  await a.keyboard.press("Enter");
  await waitFor("the page to upload again", () => sent().length === 2);
  assert.deepEqual(sent()[1].controls, { speed: 9, valve: 0, gear: 2 });

  // turned until it does, stopped, then Upload: the question starts from where the run left them
  board.send({ type: "signal", node: "speed", t: 0.2, v: 6.5 });
  board.send({ type: "signal", node: "valve", t: 0.2, v: 1 });
  board.send({ type: "run.finished", run: "board-1", status: "cancelled" });
  board.now({ state: "ready" });
  await says(a).getByText("Ready").waitFor();
  await open();
  assert.equal(await speed.inputValue(), "6.5");
  assert.equal(await dialog.getByRole("switch", { name: "valve" }).getAttribute("aria-checked"), "true");
  await dialog.getByText("fast").waitFor();
  await a.keyboard.press("Enter");
  await waitFor("the page to upload after the run", () => sent().length === 3);
  assert.deepEqual(sent()[2].controls, { speed: 6.5, valve: 1, gear: 2 });
  assert.deepEqual(errors, []);
});
