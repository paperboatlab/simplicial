// The station page (the window's start area once a station runs): with no hub and the Scratchpad, after a package is
// picked with no hub, with a hub (its flows newest first, Choose a station…, Open .pst…), the package opened again
// while a flow on it is open, Import a flow…, a shared session, and `simplicial <path>.pst` on the command line. The
// station is the test station of engine/tests/replacement-station, named "tiny", run as the host of its package.
import assert from "node:assert/strict";
import { type ChildProcess, spawn } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import { blockOf, endsWithUs, port, removeTemp, ROOT, tempDir } from "./harness.ts";
import {
  HOST,
  hubCli,
  listening,
  packStation,
  portTaker,
  Services,
  sha256,
  skip,
  stop,
  waitFor,
  writeFlow,
} from "./stationFixture.ts";
import { shortcut } from "./shortcuts.ts";

const HUB = "Furuta Lab";
const hubId = "furuta";
const NOW = Math.floor(Date.now() / 1000);

/** A hub with the package at stations/tiny.pst and three flows on it, written 5 d, 1 d and 2 h ago (so that listing
 *  order is not alphabetical or creation order), and one on the scratchpad. */
function makeHub(tmp: string, env: NodeJS.ProcessEnv) {
  const hub = path.join(tmp, "hub");
  // a hub is a folder with .paperboat/hub.toml
  fs.mkdirSync(path.join(hub, ".paperboat"), { recursive: true });
  fs.writeFileSync(path.join(hub, ".paperboat/hub.toml"), `schema = 3\nid = "${hubId}"\nname = "${HUB}"\n`);
  const digest = packStation(tmp, path.join(hub, "stations/tiny.pst"), env);
  const station = { name: "tiny", version: "0.1.0", sha256: digest, path: "../stations/tiny.pst" };
  writeFlow(hub, "flows/load-disturbance.psf", station, NOW - 5 * 86400);
  writeFlow(hub, "flows/speed-loop.psf", station, NOW - 86400);
  writeFlow(hub, "flows/step-response.psf", station, NOW - 7200);
  writeFlow(hub, "flows/sketch.psf", { name: "scratchpad" }, NOW - 600);
  return { hub, digest, station };
}

/** The flow rows of the page's list, top to bottom, by their names. */
const flowNames = async (page: Page) =>
  (await page.locator(".station-page .start-recent .start-group").first().locator(".start-rec b").allInnerTexts()).map(
    (s) => s.trim(),
  );
/** The hub's name (its files), the package's folder, the package: the question, then Switch. */
async function switchToPackageFromFiles(page: Page) {
  await page.locator(".ws-well").click();
  const fly = page.locator(".hub-fly");
  const row = fly.locator(".file-row").filter({ hasText: "tiny.pst" });
  await fly.locator(".file-row").first().waitFor();
  // the tree keeps the folders a person opened (as the browser kept them): open the package's only when it is shut
  if ((await row.count()) === 0)
    await fly
      .locator(".file-row")
      .filter({ hasText: /^stations$/ })
      .first()
      .click();
  await row.click();
  await page.getByRole("dialog", { name: "Another station" }).getByRole("button", { name: "Switch" }).click();
}
/** A window opened on a running station by its address starts on its starter: Close file (Ctrl W) is the station page. */
async function closeToStationPage(page: Page) {
  await page.locator(".pg-flow").waitFor();
  await page.keyboard.press(shortcut("w"));
}
const station = (page: Page, name: string) => page.getByRole("region", { name: `${name}, the station` });
const startRequests = (page: Page) => {
  const starts: string[] = [];
  page.on("request", (r) => {
    if (r.method() === "POST" && r.url().includes("/__paperboat/station/start")) starts.push(r.url());
  });
  return starts;
};

test("with no hub, a window with no station shows the page for Scratchpad", { skip, timeout: 240_000 }, async () => {
  const tmp = tempDir("page-scratchpad");
  const sv = new Services();
  const env = sv.env(tmp);
  try {
    const scratch = await sv.scratchpad(tmp, env);
    const web = await sv.server(undefined, env);
    const page = await (await sv.open(tmp)).newPage();
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await closeToStationPage(page);
    const region = station(page, "Scratchpad");
    await region.getByRole("heading", { name: "Scratchpad", level: 2 }).waitFor();
    await region.getByText("Built in. Flow and Board with the standard and installed toolkits.").waitFor();
    const toolkits = await region.getByRole("list", { name: "Toolkits" }).innerText();
    assert.match(toolkits, /base/);
    assert.match(toolkits, /signal/);
    assert.doesNotMatch(toolkits, /\bgroup\b/, "group is the In and Out blocks every catalog has, no toolkit");
    await region.getByText("Open a folder or a hub to see the flows saved on Scratchpad.").waitFor();
    for (const key of ["New flow", "Choose a station…", "Open .pst…", "Open folder…", "Open file…"])
      await region.getByRole("button", { name: key }).waitFor();
    assert.equal(await region.getByRole("button", { name: "Import a flow…" }).count(), 0, "importing is for a hub");
    assert.equal(await region.getByRole("button", { name: "Connect to a hub…" }).count(), 0, "no hub is known here");
    // New flow: the starter on the Flow page; the page is gone, and the File menu knows a flow is open
    await region.getByRole("button", { name: "New flow" }).click();
    await page.locator(".pg-flow").waitFor();
    await region.waitFor({ state: "detached" });
  } finally {
    await sv.end(undefined, env, tmp);
    removeTemp(tmp);
  }
});

test("with no hub, Open .pst… picks a package in the file browser and the page is its page", {
  skip,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("page-picked");
  const sv = new Services();
  const env = sv.env(tmp);
  const plain = path.join(tmp, "motor-bench");
  fs.mkdirSync(plain, { recursive: true });
  const digest = packStation(tmp, path.join(plain, "tiny.pst"), env);
  writeFlow(plain, "step.psf", { name: "tiny", version: "0.1.0", sha256: digest, path: "tiny.pst" }, NOW - 3600);
  writeFlow(
    plain,
    "other.psf",
    { name: "pendulum", version: "0.2.0", sha256: "f".repeat(64), path: "gone/pendulum.pst" },
    NOW - 60,
  );
  let web = 0;
  try {
    const scratch = await sv.scratchpad(plain, env);
    web = await sv.server(plain, env);
    const page = await (await sv.open(tmp)).newPage();
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await closeToStationPage(page);
    const scratchpad = station(page, "Scratchpad");
    await scratchpad.getByRole("heading", { name: "Scratchpad", level: 2 }).waitFor();
    // the folder is open: the flows saved on the Scratchpad are its flows on the page (none here)
    await scratchpad.getByText("No flow here uses Scratchpad yet.").waitFor();
    // Open .pst… with no hub: no system dialog in a browser, so the typed path
    await scratchpad.getByRole("button", { name: "Open .pst…" }).click();
    const typed = page.getByRole("dialog", { name: "Open a local file" });
    await typed.getByLabel("The file's path").fill(path.join(plain, "tiny.pst"));
    await typed.getByRole("button", { name: "Open", exact: true }).click();
    // the window is on another station: today's question, then the page
    const question = page.getByRole("dialog", { name: "Another station" });
    await question.getByRole("button", { name: "Switch" }).click();
    const region = station(page, "tiny");
    await region.getByRole("heading", { name: /^tiny/ }).waitFor();
    await region.getByText("0.1.0", { exact: true }).waitFor();
    assert.match(await region.locator(".station-where").innerText(), /motor-bench\/tiny\.pst$/);
    // the new station's list: the one before it is there until this station's catalog arrives
    await region.getByRole("list", { name: "Blocks" }).filter({ hasText: "Tiny" }).waitFor();
    // the folder's flows whose reference names this package, and not the one that names another station (the list is
    // read from the folder after the page shows: wait for its row)
    await region.getByRole("button", { name: /^step/ }).waitFor();
    assert.deepEqual(await flowNames(page), ["step"]);
    assert.equal(await region.getByRole("button", { name: "Import a flow…" }).count(), 0, "a folder is no hub");
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("with a hub, the page lists the package's flows newest first, and Choose a station… and Open .pst… are the existing ones", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("page-hub");
  const sv = new Services();
  const cliTmp = tmp;
  const env0 = sv.env(tmp);
  const { hub, digest } = makeHub(tmp, env0);
  const cli = hubCli(cliTmp, [{ id: hubId, name: HUB, path: hub }]);
  const env = sv.env(tmp, cli);
  let web = 0;
  try {
    const scratch = await sv.scratchpad(hub, env);
    web = await sv.server(hub, env);
    const page = await (await sv.open(tmp)).newPage();
    const starts = startRequests(page);
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await closeToStationPage(page);
    const scratchpad = station(page, "Scratchpad");
    // the Scratchpad's flows are the ones whose header names it
    await scratchpad.getByRole("heading", { name: "Scratchpad", level: 2 }).waitFor();
    await scratchpad.getByRole("button", { name: /^sketch/ }).waitFor();
    assert.deepEqual(await flowNames(page), ["sketch"]);
    // the hub's Files: the package, then today's question
    await switchToPackageFromFiles(page);
    const region = station(page, "tiny");
    await region.getByRole("heading", { name: /^tiny/ }).waitFor();
    await region.getByText("0.1.0", { exact: true }).waitFor(); // the package's place is known (its path under the name)
    assert.equal((await region.locator(".station-where").innerText()).trim(), "stations/tiny.pst");
    // newest first: written 2 h, 1 d and 5 d ago
    await page.locator(".station-page .start-rec", { hasText: "step-response" }).waitFor();
    assert.deepEqual(await flowNames(page), ["step-response", "speed-loop", "load-disturbance"]);
    await region.getByRole("button", { name: "Import a flow…" }).waitFor();
    // a heading over each list, and the lists are lists (#659)
    await region.getByRole("heading", { name: /^Flows on tiny/, level: 3 }).waitFor();
    assert.equal(await region.getByRole("list", { name: "Flows on tiny" }).getByRole("listitem").count(), 3);
    assert.equal(starts.length, 1, "one start for the switch");
    // Choose a station…: the existing dialog, unchanged: what runs on this machine, and its Open .pst…
    await region.getByRole("button", { name: "Choose a station…" }).click();
    const choose = page.getByRole("dialog", { name: "Choose a station" });
    await choose.getByRole("button", { name: "Open .pst…" }).click();
    // in a hub, Open .pst… is the hub's picker over its stations
    const picker = page.getByRole("dialog", { name: "Open a station" });
    await picker.locator(".file-row, [role=treeitem]").filter({ hasText: "tiny.pst" }).first().waitFor();
    await picker.getByRole("button", { name: "Close", exact: true }).click();
    await choose.getByRole("button", { name: "Cancel" }).click();
    // and the page's own Open .pst… is the same function
    await region.getByRole("button", { name: "Open .pst…" }).click();
    await page.getByRole("dialog", { name: "Open a station" }).waitFor();
    await page.keyboard.press("Escape");
    assert.equal(sha256(fs.readFileSync(path.join(hub, "stations/tiny.pst"))), digest, "nothing wrote the package");
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("the package opened again shows its page over the open flow, which is first and marked Open", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("page-again");
  const sv = new Services();
  const { hub } = makeHub(tmp, sv.env(tmp));
  const env = sv.env(tmp, hubCli(tmp, [{ id: hubId, name: HUB, path: hub }]));
  let web = 0;
  try {
    const scratch = await sv.scratchpad(hub, env);
    web = await sv.server(hub, env);
    const context = await sv.open(tmp);
    const page = await context.newPage();
    const starts = startRequests(page);
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await switchToPackageFromFiles(page);
    const region = station(page, "tiny");
    await region.getByRole("heading", { name: /^tiny/ }).waitFor();
    assert.equal(starts.length, 1);
    // a flow on the package: the page gives way to it
    await region.getByRole("button", { name: /^speed-loop/ }).click();
    await page.locator(".pg-flow .sum", { hasText: "speed-loop.psf" }).waitFor();
    await region.waitFor({ state: "detached" });
    const navigations: string[] = [];
    page.on("framenavigated", (f) => f === page.mainFrame() && navigations.push(f.url()));
    // the package again (Open file…, the hub's picker): the same host, no second start, the page over the flow
    await page.keyboard.press(shortcut("o"));
    const picker = page.getByRole("dialog", { name: /^Open a flow or a station/ });
    await picker.locator(".file-row, [role=treeitem]").filter({ hasText: "tiny.pst" }).first().click();
    await picker.getByRole("button", { name: "Open", exact: true }).click();
    await region.waitFor();
    // the focus was on the flow, now hidden: the page takes it, and so is read out (#659)
    assert.ok(await region.evaluate((el) => el === document.activeElement), "the page that came up has the focus");
    assert.deepEqual(await flowNames(page), ["speed-loop", "step-response", "load-disturbance"], "the open flow first");
    assert.match(await region.locator(".start-rec", { hasText: "speed-loop" }).innerText(), /Open/);
    assert.equal(starts.length, 1, "the host runs already: nothing starts");
    assert.deepEqual(navigations, [], "and the window stays where it is");
    // the open flow's row: back to the flow, nothing reloaded
    await region.getByRole("button", { name: /^speed-loop/ }).click();
    await region.waitFor({ state: "detached" });
    await page.locator(".pg-flow .sum", { hasText: "speed-loop.psf" }).waitFor();
    assert.deepEqual(navigations, []);
    // unsaved work asks first: another flow, over the page, replaces this one
    await page.locator(".pg-flow").click();
    await page.keyboard.press(shortcut("a"));
    await page.keyboard.press("Delete");
    await page.waitForFunction(() => document.title.startsWith("● "));
    await page.keyboard.press(shortcut("o"));
    const again = page.getByRole("dialog", { name: /^Open a flow or a station/ });
    await again.locator(".file-row, [role=treeitem]").filter({ hasText: "tiny.pst" }).first().click();
    await again.getByRole("button", { name: "Open", exact: true }).click();
    await region.waitFor();
    await region.getByRole("button", { name: "New flow" }).click();
    const unsaved = page.getByRole("dialog", { name: /^Save changes to speed-loop/ });
    await unsaved.waitFor();
    await unsaved.getByRole("button", { name: "Cancel" }).click();
    await region.waitFor();
    assert.deepEqual(navigations, []);
    // a second window on the Scratchpad opens the same package: the running host, not another
    const second = await context.newPage();
    const secondStarts = startRequests(second);
    await second.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await switchToPackageFromFiles(second);
    await station(second, "tiny").getByRole("heading", { name: /^tiny/ }).waitFor();
    assert.equal(secondStarts.length, 1, "the second window asked");
    const portOf = (p: Page) => /:(\d+)/.exec(new URL(p.url()).searchParams.get("station") ?? "")?.[1];
    assert.equal(portOf(second), portOf(page), "and was given the host the first window is on");
    const running = (await (
      await fetch(`http://127.0.0.1:${web}/__paperboat/stations`, { headers: { "X-Paperboat-Page": "1" } })
    ).json()) as { engine: string; port: number }[];
    assert.equal(running.filter((r) => r.engine === "tiny").length, 1, "one host for the package");
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("the window's own package exported again opens without a question; another copy of it is told apart", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("page-exported");
  const sv = new Services();
  const { hub } = makeHub(tmp, sv.env(tmp));
  const env = sv.env(tmp, hubCli(tmp, [{ id: hubId, name: HUB, path: hub }]));
  const pack = (file: string, k: number) => packStation(tmp, path.join(hub, file), sv.env(tmp), k);
  let web = 0;
  try {
    const scratch = await sv.scratchpad(hub, env);
    web = await sv.server(hub, env);
    const page = await (await sv.open(tmp)).newPage();
    const starts = startRequests(page);
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await switchToPackageFromFiles(page);
    const region = station(page, "tiny");
    await region.getByRole("heading", { name: /^tiny/ }).waitFor();
    const portNow = () => /:(\d+)/.exec(new URL(page.url()).searchParams.get("station") ?? "")?.[1];
    const question = page.getByRole("dialog", { name: "Another station" });
    /** Pick a file in the hub's picker. */
    const pick = async (file: string) => {
      await page.keyboard.press(shortcut("o"));
      const picker = page.getByRole("dialog", { name: /^Open a flow or a station/ });
      await picker.locator(`[data-path="${file}"]`).click();
      await picker.getByRole("button", { name: "Open", exact: true }).click();
    };
    const moved = async (from: string | undefined) => {
      await waitFor(
        "the new export's host, or the question",
        async () => (await question.count()) > 0 || (!!portNow() && portNow() !== from),
        60_000,
      );
      assert.equal(await question.count(), 0, "no question: it is the station the window works on");
    };
    // the package again, exported anew: its page, on a host of the new file
    const first = portNow();
    pack("stations/tiny.pst", 2);
    await pick("stations/tiny.pst");
    await moved(first);
    await region.getByRole("heading", { name: /^tiny/ }).waitFor();
    assert.equal(starts.length, 2, "the new file starts");
    // and a flow on it, after one more export
    const second = portNow();
    pack("stations/tiny.pst", 3);
    await pick("flows/speed-loop.psf");
    await moved(second);
    await page.locator(".pg-flow .sum", { hasText: "speed-loop.psf" }).waitFor();
    // the block of the station's object can't be deleted, nor its object on the Station: Delete says only that
    await page.locator(".react-flow__node", { hasText: "tiny-1" }).first().click();
    const why = page.locator(".selection-dialog span", { has: page.getByRole("button", { name: "Delete" }) }).last();
    assert.equal(await why.getAttribute("title"), "Linked blocks come from the station and stay with its objects");
    // another copy of the same version is another station: the question says which is which
    pack("bench/tiny.pst", 4);
    await page.keyboard.press("Escape");
    await pick("bench/tiny.pst");
    await question.waitFor();
    assert.match(
      await question.innerText(),
      /works on tiny 0\.1\.0 \(stations\/tiny\.pst\)\. Switch it to tiny 0\.1\.0 \(bench\/tiny\.pst\) to see its page/,
    );
    await question.getByRole("button", { name: "Cancel" }).click();
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("a new flow saved in a hub with two packages of its station's name says which one it is on (#657)", {
  skip,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("page-twins");
  const sv = new Services();
  const { hub, digest } = makeHub(tmp, sv.env(tmp));
  packStation(tmp, path.join(hub, "bench/tiny.pst"), sv.env(tmp), 2); // the one its name alone finds
  const env = sv.env(tmp, hubCli(tmp, [{ id: hubId, name: HUB, path: hub }]));
  let web = 0;
  try {
    const scratch = await sv.scratchpad(hub, env);
    web = await sv.server(hub, env);
    const page = await (await sv.open(tmp)).newPage();
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await switchToPackageFromFiles(page);
    /** A new flow from the station page, saved as `name` at the hub's top: the station its header names. */
    const newFlow = async (name: string) => {
      await station(page, "tiny").getByRole("button", { name: "New flow" }).click();
      await page.locator(".pg-flow").waitFor();
      await page.keyboard.press(shortcut("s"));
      const save = page.getByRole("dialog", { name: "Save the flow as" });
      await save.getByLabel("File name").fill(name);
      await save.getByRole("button", { name: "Save", exact: true }).click();
      const file = path.join(hub, name);
      await waitFor("the saved flow", async () => fs.existsSync(file), 20_000);
      return JSON.parse(fs.readFileSync(file, "utf8")).station;
    };
    const mine = { name: "tiny", version: "0.1.0", sha256: digest, path: "stations/tiny.pst" };
    assert.deepEqual(await newFlow("fresh.psf"), mine);
    // the package exported again while the window is open: it still runs the first one, and its new file says so
    packStation(tmp, path.join(hub, "stations/tiny.pst"), sv.env(tmp), 3);
    await closeToStationPage(page);
    assert.deepEqual(await newFlow("again.psf"), mine);
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("Import a flow… copies a flow into the hub: a free name, a taken name, a station that is not there, a file that is no flow", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("page-import");
  const sv = new Services();
  const { hub, station: ref } = makeHub(tmp, sv.env(tmp));
  const env = sv.env(tmp, hubCli(tmp, [{ id: hubId, name: HUB, path: hub }]));
  const outside = path.join(tmp, "downloads");
  fs.mkdirSync(outside, { recursive: true });
  // a station that is a folder in the hub (a station.toml), not a .pst
  fs.mkdirSync(path.join(hub, "stations/lathe"), { recursive: true });
  fs.writeFileSync(
    path.join(hub, "stations/lathe/station.toml"),
    '[station]\nformat = 0\nname = "lathe"\nversion = "0.4.0"\nlanguage = "cpp"\nrun = "build/lathe"\n',
  );
  let web = 0;
  try {
    const scratch = await sv.scratchpad(hub, env);
    web = await sv.server(hub, env);
    const page = await (await sv.open(tmp)).newPage();
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await switchToPackageFromFiles(page);
    const region = station(page, "tiny");
    await region.getByRole("heading", { name: /^tiny/ }).waitFor();
    const input = page.locator('input[type="file"][aria-label="Flow file to import"]');
    const importFile = (name: string, body: string) =>
      input.setInputFiles({ name, mimeType: "application/json", buffer: Buffer.from(body) });
    const saveDialog = page.getByRole("dialog", { name: "Save the flow as" });
    const intoFlows = async () => saveDialog.locator('[role="treeitem"][data-path="flows"]').click();

    // a free name: the hub's Save as picker, name filled in, a copy
    const sweep = writeFlow(outside, "gearbox-sweep.psf", ref);
    const original = fs.readFileSync(sweep, "utf8");
    await importFile("gearbox-sweep.psf", original);
    assert.equal(await saveDialog.getByLabel("File name").inputValue(), "gearbox-sweep.psf");
    // it opens in the folder of the station's newest flow (flows/step-response.psf)
    await saveDialog.locator('[role="treeitem"][data-path="flows"][aria-selected="true"]').waitFor();
    await saveDialog.getByRole("button", { name: "Save", exact: true }).click();
    await page.getByText("Imported gearbox-sweep").waitFor();
    assert.equal(
      fs.readFileSync(path.join(hub, "flows/gearbox-sweep.psf"), "utf8"),
      original,
      "the copy is the file as it was",
    );
    assert.equal(fs.readFileSync(sweep, "utf8"), original, "the original stays");
    await page.locator(".station-page .start-rec", { hasText: "gearbox-sweep" }).waitFor();
    assert.equal((await flowNames(page))[0], "gearbox-sweep", "the newest flow is first");

    // a taken name: the picker's Replace, the old one kept in the history (Malachite's: here the new text is the file)
    const taken = writeFlow(outside, "step-response.psf", ref);
    const takenText = `${fs.readFileSync(taken, "utf8").trimEnd()}\n`.replace('"duration": 1', '"duration": 2');
    await importFile("step-response.psf", takenText);
    await intoFlows();
    await saveDialog.getByText("step-response.psf is there: saving replaces it").waitFor();
    await saveDialog.getByRole("button", { name: "Replace" }).click();
    await page.getByText("Imported step-response").waitFor();
    assert.equal(fs.readFileSync(path.join(hub, "flows/step-response.psf"), "utf8"), takenText);

    // a flow that comes in under the name while the picker is open: Save doesn't replace it (#659)
    const meanwhile = path.join(hub, "flows/rotor-check.psf");
    await importFile("rotor-check.psf", original);
    await intoFlows();
    await saveDialog.getByRole("button", { name: "Save", exact: true }).waitFor();
    fs.writeFileSync(meanwhile, takenText);
    await saveDialog.getByRole("button", { name: "Save", exact: true }).click();
    await page.getByText("Can't import rotor-check.psf").waitFor();
    await page.getByText("flows/rotor-check.psf already exists").waitFor();
    assert.equal(fs.readFileSync(meanwhile, "utf8"), takenText, "the other's flow is as it was");
    // again: the picker has it now, and Replace replaces it
    await importFile("rotor-check.psf", original);
    await intoFlows();
    await saveDialog.getByRole("button", { name: "Replace" }).click();
    await page.getByText("Imported rotor-check").waitFor();
    assert.equal(fs.readFileSync(meanwhile, "utf8"), original);

    // a station that is a folder in the hub is in the hub: copied, with no warning
    const lathe = writeFlow(outside, "lathe-run.psf", { name: "lathe", version: "0.4.0" });
    await importFile("lathe-run.psf", fs.readFileSync(lathe, "utf8"));
    await saveDialog.getByRole("button", { name: "Save", exact: true }).click();
    await page.getByText("Imported lathe-run").waitFor();
    assert.ok(fs.existsSync(path.join(hub, "flows/lathe-run.psf")));
    assert.equal(await page.getByText("is not in Furuta Lab", { exact: false }).count(), 0, "its station is there");

    // a station that is not in the hub: copied, with a warning that names it
    const lost = writeFlow(outside, "pendulum-check.psf", { name: "pendulum", version: "0.2.0" });
    await importFile("pendulum-check.psf", fs.readFileSync(lost, "utf8"));
    await saveDialog.getByRole("button", { name: "Save", exact: true }).click();
    const warning = page.getByText("Its station, pendulum 0.2.0, is not in Furuta Lab", { exact: false });
    await warning.waitFor();
    assert.ok(fs.existsSync(path.join(hub, "flows/pendulum-check.psf")), "copied all the same, beside the others");
    assert.equal(
      await flowNames(page).then((n) => n.includes("pendulum-check")),
      false,
      "it is on no station of this page",
    );

    // a file that is no flow: refused with why, nothing written
    await importFile("notes.psf", "not a flow");
    await page.getByText("Can't import notes.psf").waitFor();
    assert.ok(!fs.existsSync(path.join(hub, "notes.psf")));
    // a file that is not a .psf
    await importFile("notes.txt", "{}");
    await page.getByText("Can't import notes.txt").waitFor();
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("Save as in a hub never replaces a flow that came in while its picker was open, unless Replace was chosen", {
  skip,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("page-save-as");
  const sv = new Services();
  const { hub } = makeHub(tmp, sv.env(tmp));
  const env = sv.env(tmp, hubCli(tmp, [{ id: hubId, name: HUB, path: hub }]));
  let web = 0;
  try {
    const scratch = await sv.scratchpad(hub, env);
    web = await sv.server(hub, env);
    const page = await (await sv.open(tmp)).newPage();
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await page.locator(".pg-flow").waitFor();
    const dialog = page.getByRole("dialog", { name: "Save the flow as" });
    const key = (name: string) => dialog.getByRole("button", { name, exact: true });
    const listed = () => dialog.locator('[role="treeitem"][data-path="flows"]').waitFor();
    const refused = async () => {
      await page.getByText("Can't save rotor-check.psf").waitFor();
      await page.getByText("rotor-check.psf already exists").waitFor();
    };
    const file = path.join(hub, "rotor-check.psf");
    const theirs = fs.readFileSync(path.join(hub, "flows/sketch.psf"), "utf8");

    // the picker has listed the hub, then somebody else's flow comes in under the name
    await page.keyboard.press(shortcut("s"));
    await listed();
    await dialog.getByLabel("File name").fill("rotor-check.psf");
    await key("Save").waitFor();
    fs.writeFileSync(file, theirs);
    await key("Save").click();
    await refused();
    assert.equal(fs.readFileSync(file, "utf8"), theirs, "the other's flow is as it was");

    // again: the picker has it now and offers Replace; this flow stayed unsaved, so Save still asks where
    await page.keyboard.press(shortcut("s"));
    await listed();
    await dialog.getByLabel("File name").fill("rotor-check.psf");
    await key("Replace").waitFor();
    await dialog.getByRole("button", { name: "Close", exact: true }).click();

    // a picker that has no list yet says Save: not a word about the flow, so it is not replaced either
    await page.reload();
    await page.locator(".pg-flow").waitFor();
    await page.keyboard.press(shortcut("s"));
    await listed();
    await dialog.getByRole("button", { name: "Close", exact: true }).click();
    let answer = () => {};
    const held = new Promise<void>((done) => (answer = done));
    await page.route("**/__paperboat/hub/files*", async (route) => {
      await held;
      await route.continue();
    });
    await page.keyboard.press(shortcut("s"));
    await dialog.getByLabel("File name").fill("rotor-check.psf");
    await key("Save").click();
    await refused();
    answer(); // from here on a listing is answered at once
    assert.equal(fs.readFileSync(file, "utf8"), theirs, "and is still as it was");

    // Replace replaces it, and from then on Save writes this window's own file with no question
    await page.keyboard.press(shortcut("s"));
    await listed();
    await dialog.getByLabel("File name").fill("rotor-check.psf");
    await key("Replace").click();
    const nodes = () => (JSON.parse(fs.readFileSync(file, "utf8")) as { flow: { nodes: unknown[] } }).flow.nodes.length;
    await waitFor("the flow replaced", async () => fs.readFileSync(file, "utf8") !== theirs, 20_000);
    await page.waitForFunction(() => document.title.includes("rotor-check"));
    const before = nodes();
    assert.ok(before > 0, "the starter has blocks");
    await page.locator(".pg-flow").click();
    await page.keyboard.press(shortcut("a"));
    await page.keyboard.press("Delete");
    await page.waitForFunction(() => document.title.startsWith("● "));
    await page.keyboard.press(shortcut("s"));
    await waitFor("the change saved", async () => nodes() === 0, 20_000);

    // Save as… for a flow of the hub opens in the flow's own folder: a new name goes beside it
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}&open=${hubId}:flows/sketch.psf`);
    await page.waitForFunction(() => document.title.includes("sketch"));
    await page.keyboard.press(shortcut("Shift+s"));
    await dialog.locator('[role="treeitem"][data-path="flows/sketch.psf"]').waitFor();
    await key("Replace").waitFor(); // its own name is the one offered
    await dialog.getByLabel("File name").fill("sketch-2.psf");
    await key("Save").click();
    await waitFor("the copy beside it", async () => fs.existsSync(path.join(hub, "flows/sketch-2.psf")), 20_000);
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("an import never replaces the flow another person saved while its picker was open, unless Replace was chosen", {
  skip,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("page-import-two");
  const sv = new Services();
  const { hub } = makeHub(tmp, sv.env(tmp));
  const env = sv.env(tmp, hubCli(tmp, [{ id: hubId, name: HUB, path: hub }]));
  const gateway = "synthetic-gateway-token";
  const downloads = (who: string) =>
    fs.readFileSync(writeFlow(path.join(tmp, who), "rotor-check.psf", { name: "scratchpad" }), "utf8");
  // each of the two has their own file of that name
  const ownerText = downloads("owner").replace('"duration": 1', '"duration": 2');
  const guestText = downloads("guest").replace('"duration": 1', '"duration": 3');
  const file = path.join(hub, "flows/rotor-check.psf");
  let web = 0;
  try {
    const scratch = await sv.scratchpad(hub, env);
    web = await sv.server(hub, env);
    const shared = await sv.server(hub, { ...env, PAPERBOAT_GATEWAY_TOKEN: gateway });
    const owner = await (await sv.open(tmp)).newPage();
    const guest = await (
      await sv.open(tmp, {
        viewport: { width: 1400, height: 900 },
        extraHTTPHeaders: {
          "X-Paperboat-Gateway": gateway,
          "X-Paperboat-Hub-Id": hubId,
          "X-Paperboat-Hub-Name": HUB,
          "X-Paperboat-Session-Id": "synthetic-session",
          "X-Paperboat-Person-Id": "synthetic-person",
          "X-Paperboat-Person-Name": "Mira",
          "X-Paperboat-Station": String(scratch),
        },
      })
    ).newPage();
    // a guest's socket goes through the share: here it is carried to the station by hand
    await guest.routeWebSocket("**/ws/station/*", (page) => {
      const engine = new WebSocket(`ws://localhost:${scratch}`);
      const early: string[] = [];
      page.onMessage((m) =>
        engine.readyState === WebSocket.OPEN ? engine.send(String(m)) : void early.push(String(m)),
      );
      engine.onopen = () => {
        for (const m of early) engine.send(m);
      };
      engine.onmessage = (e) => page.send(e.data as string);
      engine.onclose = () => void page.close();
      page.onClose(() => engine.close());
    });
    await owner.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await guest.goto(`http://127.0.0.1:${shared}/`);
    for (const page of [owner, guest]) {
      await closeToStationPage(page);
      await station(page, "Scratchpad").getByRole("button", { name: "Import a flow…" }).waitFor();
    }
    /** Import a flow… up to the picker, which has listed the hub. */
    const pick = async (page: Page, text: string) => {
      await page
        .locator('input[type="file"][aria-label="Flow file to import"]')
        .setInputFiles({ name: "rotor-check.psf", mimeType: "application/json", buffer: Buffer.from(text) });
      const dialog = page.getByRole("dialog", { name: "Save the flow as" });
      await dialog.locator('[role="treeitem"][data-path="flows"]').click();
      return dialog;
    };

    // the guest's picker has listed the hub with the name free; then the owner imports a flow under it
    const theirs = await pick(guest, guestText);
    await theirs.getByRole("button", { name: "Save", exact: true }).waitFor();
    await (await pick(owner, ownerText)).getByRole("button", { name: "Save", exact: true }).click();
    await owner.getByText("Imported rotor-check").waitFor();
    await theirs.getByRole("button", { name: "Save", exact: true }).click();
    await guest.getByText("Can't import rotor-check.psf").waitFor();
    await guest.getByText("flows/rotor-check.psf already exists").waitFor();
    assert.equal(fs.readFileSync(file, "utf8"), ownerText, "the owner's flow is as it was");

    // again: the guest's picker has the name now, says so, and Replace replaces it
    const again = await pick(guest, guestText);
    await again.getByText("rotor-check.psf is there: saving replaces it").waitFor();
    await again.getByRole("button", { name: "Replace" }).click();
    await guest.getByText("Imported rotor-check").waitFor();
    assert.equal(fs.readFileSync(file, "utf8"), guestText);
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("a shared session shows the same page: Scratchpad's flows, the hub's package and its flows newest first, Import", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("page-shared");
  const sv = new Services();
  const { hub, digest } = makeHub(tmp, sv.env(tmp));
  writeFlow(hub, "flows/lost.psf", { name: "a-station-nobody-has", version: "12.3.4" }, NOW - 60);
  const cli = hubCli(tmp, [{ id: hubId, name: HUB, path: hub }]);
  const gateway = "synthetic-gateway-token";
  const env = sv.env(tmp, cli, { PAPERBOAT_GATEWAY_TOKEN: gateway });
  const scratch = 51301; // the port the shared page names for the hub's scratchpad; its socket is the test's
  const packagePort = 51302;
  const catalog = [
    {
      type: "constant",
      label: "Constant",
      kind: "source",
      inputs: [],
      outputs: [{ id: "y", type: "signal" }],
      params: [],
      group: "base",
    },
    {
      type: "sine",
      label: "Sine",
      kind: "source",
      inputs: [],
      outputs: [{ id: "y", type: "signal" }],
      params: [],
      group: "signal",
    },
    {
      type: "tiny",
      label: "Tiny",
      kind: "function",
      inputs: [{ id: "u", type: "signal" }],
      outputs: [{ id: "y", type: "signal" }],
      params: [],
      group: "tiny",
      linked: true,
    },
  ];
  let web = 0;
  try {
    web = await sv.server(hub, env);
    const context = await sv.open(tmp, {
      viewport: { width: 1400, height: 900 },
      extraHTTPHeaders: {
        "X-Paperboat-Gateway": gateway,
        "X-Paperboat-Hub-Id": hubId,
        "X-Paperboat-Hub-Name": HUB,
        "X-Paperboat-Session-Id": "synthetic-session",
        "X-Paperboat-Person-Id": "synthetic-person",
        "X-Paperboat-Person-Name": "Mira",
        "X-Paperboat-Station": String(scratch),
      },
    });
    let routedStation = scratch;
    const starts: { hub: string | null; path: string | null; sha256: string | null }[] = [];
    await context.route("**/*", async (route) => {
      const request = route.request();
      const url = new URL(request.url());
      if (request.resourceType() === "document" && url.pathname === "/") {
        const requested = url.searchParams.get("station");
        routedStation = requested ? Number(/\/ws\/station\/(\d+)/.exec(requested)?.[1] ?? 0) || scratch : scratch;
      }
      if (url.pathname.endsWith("/__paperboat/stations"))
        return route.fulfill({
          contentType: "application/json",
          body: JSON.stringify([
            { engine: "scratchpad", port: scratch },
            { engine: "tiny", port: packagePort, path: "stations/tiny.pst", version: "0.1.0", sha256: digest },
          ]),
        });
      if (url.pathname.endsWith("/__paperboat/station/start")) {
        starts.push({
          hub: url.searchParams.get("hub"),
          path: url.searchParams.get("path"),
          sha256: url.searchParams.get("sha256"),
        });
        return route.fulfill({ contentType: "application/json", body: JSON.stringify({ port: packagePort }) });
      }
      await route.continue({ headers: { ...request.headers(), "x-paperboat-station": String(routedStation) } });
    });
    const page = await context.newPage();
    await page.routeWebSocket("**/ws/station/*", (socket) => {
      const at = Number(/\/ws\/station\/(\d+)/.exec(new URL(socket.url()).pathname)?.[1] ?? 0);
      const scratchpad = at === scratch;
      for (const message of [
        {
          type: "hello",
          protocol: "paperboat/0",
          engine: scratchpad ? "scratchpad" : "tiny",
          station: { visible: false },
          workspace: true,
        },
        { type: "catalog", blocks: scratchpad ? catalog.slice(0, 2) : catalog, objects: [], connectors: {} },
        { type: "scene", entities: [] },
        { type: "graph.load", graph: { nodes: [], edges: [] } },
        { type: "variables.load", variables: [] },
      ])
        socket.send(JSON.stringify(message));
    });
    await page.goto(`http://127.0.0.1:${web}/`);
    await closeToStationPage(page);
    const scratchpad = station(page, "Scratchpad");
    await scratchpad.getByRole("heading", { name: "Scratchpad", level: 2 }).waitFor();
    await scratchpad.getByRole("button", { name: /^sketch/ }).waitFor();
    assert.deepEqual(await flowNames(page), ["sketch"], "the flows whose header names it, from the shared listing");
    const toolkits = await scratchpad.getByRole("list", { name: "Toolkits" }).innerText();
    assert.match(toolkits, /base/);
    assert.match(toolkits, /signal/);
    await scratchpad.getByRole("button", { name: "Import a flow…" }).waitFor();
    assert.equal(
      await scratchpad.getByRole("button", { name: "Connect to a hub…" }).count(),
      0,
      "a guest has no other hub",
    );
    // the hub's Files lists a flow saved on the Scratchpad as a desktop does, with no warning; a flow whose station nobody
    // has says so, and its warning leaves the file's name its room
    await page.locator(".ws-well").click();
    const files = page.locator(".hub-fly");
    const fileRow = (name: string) => files.locator(".file-row").filter({ hasText: name });
    await files.locator(".file-row").first().waitFor();
    if ((await fileRow("sketch.psf").count()) === 0)
      await files
        .locator(".file-row")
        .filter({ hasText: /^flows$/ })
        .first()
        .click();
    await fileRow("sketch.psf").waitFor();
    assert.equal(await fileRow("sketch.psf").locator(".file-warn").count(), 0, "the built-in Scratchpad is known");
    await fileRow("lost.psf").locator(".file-warn").waitFor();
    const shown = await fileRow("lost.psf")
      .locator(".nm")
      .evaluate((el) => ({ text: el.textContent?.trim(), width: el.getBoundingClientRect().width }));
    assert.equal(shown.text, "lost.psf", "the name is not cut");
    assert.ok(
      shown.width >= "lost.psf".length * 6,
      `and has the room of its letters (6 px each at least): ${shown.width}`,
    );
    await page.keyboard.press("Escape");
    await files.waitFor({ state: "hidden" });
    // Files, the package, today's question, then the page for the package: its flows newest first
    await switchToPackageFromFiles(page);
    const region = station(page, "tiny");
    await region.getByRole("heading", { name: /^tiny/ }).waitFor();
    assert.deepEqual(starts, [{ hub: hubId, path: "stations/tiny.pst", sha256: digest }]);
    await page.locator(".station-page .start-rec", { hasText: "step-response" }).waitFor();
    assert.deepEqual(await flowNames(page), ["step-response", "speed-loop", "load-disturbance"]);
    // the new station's list: the one before it is there until this station's catalog arrives
    await region.getByRole("list", { name: "Blocks" }).filter({ hasText: "Tiny" }).waitFor();
    const signals = await region.getByRole("list", { name: "Signals" }).innerText();
    assert.match(signals, /y/);
    // import in a shared session: the same picker, within what a guest may write
    const saveDialog = page.getByRole("dialog", { name: "Save the flow as" });
    const sweep = writeFlow(path.join(tmp, "downloads"), "guest-sweep.psf", {
      name: "tiny",
      version: "0.1.0",
      sha256: digest,
      path: "../stations/tiny.pst",
    });
    await page
      .locator('input[type="file"][aria-label="Flow file to import"]')
      .setInputFiles({ name: "guest-sweep.psf", mimeType: "application/json", buffer: fs.readFileSync(sweep) });
    await saveDialog.locator('[role="treeitem"][data-path="flows"]').click();
    await saveDialog.getByRole("button", { name: "Save", exact: true }).click();
    await page.getByText("Imported guest-sweep").waitFor();
    assert.ok(fs.existsSync(path.join(hub, "flows/guest-sweep.psf")));
    await page.locator(".station-page .start-rec", { hasText: "guest-sweep" }).waitFor();
    assert.equal((await flowNames(page))[0], "guest-sweep");
  } finally {
    await sv.end(undefined, env, tmp);
    removeTemp(tmp);
  }
});

test("simplicial <path>.pst on the command line opens the window on that station's page", {
  skip,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("page-command-line");
  const sv = new Services();
  const env = sv.env(tmp);
  const folder = path.join(tmp, "lab bench"); // a folder with a space: nothing may split it
  fs.mkdirSync(folder, { recursive: true });
  const digest = packStation(tmp, path.join(folder, "tiny.pst"), env);
  writeFlow(folder, "step.psf", { name: "tiny", version: "0.1.0", sha256: digest, path: "tiny.pst" }, NOW - 60);
  const web = await port();
  let server: ChildProcess | undefined;
  let base = "";
  try {
    // a name that is not a file says so, and starts nothing
    const missing = spawn(path.join(ROOT, "bin/simplicial"), ["no-such.pst"], {
      cwd: folder,
      env,
      stdio: ["ignore", "ignore", "pipe"],
    });
    let said = "";
    missing.stderr?.on("data", (d) => (said += d));
    const code = await new Promise<number | null>((done) => missing.once("exit", done));
    assert.equal(code, 1);
    assert.match(said, /no-such\.pst is not a file/);
    // from inside the folder, by its bare name (this was `unknown command`)
    server = endsWithUs(
      spawn(path.join(ROOT, "bin/simplicial"), ["tiny.pst", "--port", String(web)], {
        cwd: folder,
        env,
        stdio: "ignore",
      }),
    );
    base = `http://127.0.0.1:${web}`;
    // readiness as a program asks it, by a plain GET of `/` (no Accept for a page): that load is not the window's
    await waitFor(
      "the page server",
      async () => (await fetch(`${base}/`, { redirect: "manual" })).status === 200,
      20_000,
      250,
    );
    const page = await (await sv.open(tmp)).newPage();
    const sent = page.waitForResponse((r) => new URL(r.url()).pathname === "/" && r.status() === 302);
    await page.goto(`${base}/`);
    assert.equal((await sent).headers().location, "/?open=%3Atiny.pst", "the first plain load is sent to the package");
    const region = station(page, "tiny");
    await region.getByRole("heading", { name: /^tiny/ }).waitFor();
    await region.getByRole("button", { name: /^step/ }).waitFor();
    assert.deepEqual(await flowNames(page), ["step"]);
    assert.ok(
      await listening(Number(/:(\d+)/.exec(new URL(page.url()).searchParams.get("station") ?? "")?.[1])),
      "its host is up",
    );
    // once: a window opened or reloaded later is the page's own
    assert.equal((await fetch(`${base}/`, { redirect: "manual", headers: { accept: "text/html" } })).status, 200);
  } finally {
    await sv.end(base || undefined, env, tmp);
    await stop(server);
    removeTemp(tmp);
  }
});

// The page server finds a port free and starts the station on it: a program that takes it in between leaves the start
// with none. The window makes the start again by itself, which takes another port, and the program stays.
test("a station whose port another program took as it started is started again on another", {
  skip,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("page-port-taken");
  const sv = new Services();
  const { host, lost, end } = portTaker(tmp, HOST);
  const env = sv.env(tmp, undefined, { PAPERBOAT_STATION: host });
  const folder = path.join(tmp, "lab");
  fs.mkdirSync(folder, { recursive: true });
  packStation(tmp, path.join(folder, "tiny.pst"), env);
  let web = 0;
  try {
    web = await sv.server(folder, env);
    const page = await (await sv.open(tmp)).newPage();
    const starts = startRequests(page);
    // whether the window ever said the start failed, over every load of it
    await page.addInitScript(() => {
      new MutationObserver(() => {
        if (document.body?.textContent?.includes("didn't start")) sessionStorage.setItem("test.said", "1");
      }).observe(document, { subtree: true, childList: true, characterData: true });
    });
    await page.goto(`http://127.0.0.1:${web}/?open=:tiny.pst`);
    await station(page, "tiny").getByRole("heading", { name: /^tiny/ }).waitFor();
    const at = new URL(page.url()).searchParams.get("station") ?? "";
    assert.notEqual(Number(/:(\d+)/.exec(at)?.[1]), lost(), "on another port than the one taken");
    assert.equal(starts.length, 2, "started once more, by itself");
    assert.equal(await page.evaluate(() => sessionStorage.getItem("test.said")), null, "no failure was said");
    assert.ok(await listening(lost()), "the program that took the port stays");
  } finally {
    end();
    await sv.end(web ? `http://127.0.0.1:${web}` : undefined, env, tmp);
    removeTemp(tmp);
  }
});

// every route a package is opened by ends on its page (the file manager's and the command line's `?open=`)
test("a package opened by its address, in a folder or in a hub, ends on its page", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("page-address");
  const sv = new Services();
  const { hub } = makeHub(tmp, sv.env(tmp));
  const env = sv.env(tmp, hubCli(tmp, [{ id: hubId, name: HUB, path: hub }]));
  const plain = path.join(tmp, "plain");
  fs.mkdirSync(plain, { recursive: true });
  packStation(tmp, path.join(plain, "tiny.pst"), env);
  let hubWeb = 0;
  try {
    hubWeb = await sv.server(hub, env);
    const plainWeb = await sv.server(plain, env);
    const bareWeb = await sv.server(undefined, env);
    const context = await sv.open(tmp);
    for (const [label, url] of [
      ["a folder", `http://127.0.0.1:${plainWeb}/?open=:tiny.pst`],
      ["a hub", `http://127.0.0.1:${hubWeb}/?open=${hubId}:stations/tiny.pst`],
    ] as const) {
      const page = await context.newPage();
      await page.goto(url);
      await station(page, "tiny").getByRole("heading", { name: /^tiny/ }).waitFor();
      assert.equal(await page.getByRole("alert").count(), 0, `${label}: no error`);
      await page.close();
    }
    // a window with no folder open: a bare path cannot be found, and says so; a whole path makes the file's folder the
    // workspace (the server's, so this goes second)
    const bare = await context.newPage();
    await bare.goto(`http://127.0.0.1:${bareWeb}/?open=:other.pst`);
    await bare.getByText("Can't open other.pst").waitFor();
    const whole = await context.newPage();
    await whole.goto(`http://127.0.0.1:${bareWeb}/?open=${encodeURIComponent(`:${path.join(plain, "tiny.pst")}`)}`);
    await station(whole, "tiny").getByRole("heading", { name: /^tiny/ }).waitFor();
  } finally {
    await sv.end(`http://127.0.0.1:${hubWeb}`, env, tmp);
    removeTemp(tmp);
  }
});

// opening a flow changes nothing in it, whether its station is started for it or runs already
test("a flow opened while its station already runs is as it was saved", { skip, timeout: 240_000 }, async () => {
  const tmp = tempDir("page-running");
  const sv = new Services();
  const env = sv.env(tmp);
  const folder = path.join(tmp, "lab");
  fs.mkdirSync(folder, { recursive: true });
  const digest = packStation(tmp, path.join(folder, "tiny.pst"), env);
  const made = { name: "tiny", version: "0.1.0", sha256: digest, path: "../tiny.pst" };
  writeFlow(folder, "flows/step.psf", made, NOW - 60);
  writeFlow(folder, "flows/moved.psf", { ...made, path: "../old/tiny.pst" }, NOW - 60); // where it was before
  let base = "";
  try {
    const web = await sv.server(folder, env);
    base = `http://127.0.0.1:${web}`;
    const context = await sv.open(tmp);
    // the first window starts the station, the others find it running
    for (const flow of ["moved", "step", "moved"]) {
      const page = await context.newPage();
      await page.goto(`${base}/?open=:flows/${flow}.psf`);
      if (flow === "moved") {
        await page.getByText("the flow pointed to ../old/tiny.pst").waitFor();
        await page.waitForFunction(() => document.title.startsWith("●"));
        // on a port of this file's own: another file's page server never starts a station there (harness.ts's port)
        const at = Number(/:(\d+)$/.exec(new URL(page.url()).searchParams.get("station") ?? "")?.[1]);
        assert.equal(blockOf(at), blockOf(web), `the station started on ${at}`);
      } else {
        await page.getByText("Opened step.psf").waitFor();
        assert.doesNotMatch(await page.title(), /●/);
      }
      await page.close();
    }
  } finally {
    await sv.end(base || undefined, env, tmp);
    removeTemp(tmp);
  }
});

// a link is no way to move the folder or hub a window works in (the whole path is the file manager's, for a window with
// none open)
test("a whole path in the address moves no workspace that is open: inside it opens, outside it is refused", {
  skip,
  timeout: 300_000,
}, async () => {
  const tmp = tempDir("page-whole-path");
  const sv = new Services();
  const { hub } = makeHub(tmp, sv.env(tmp));
  const env = sv.env(tmp, hubCli(tmp, [{ id: hubId, name: HUB, path: hub }]));
  const mine = path.join(tmp, "mine");
  fs.mkdirSync(mine, { recursive: true });
  packStation(tmp, path.join(mine, "tiny.pst"), env);
  const elsewhere = path.join(hub, "stations", "tiny.pst"); // a real package, in another folder
  let web = 0;
  try {
    web = await sv.server(mine, env);
    const base = `http://127.0.0.1:${web}`;
    const served = async () =>
      ((await (await fetch(`${base}/__paperboat/workspace`)).json()) as { workspace: { root: string } | null })
        .workspace?.root;
    const running = async () =>
      (
        (await (await fetch(`${base}/__paperboat/stations`, { headers: { "X-Paperboat-Page": "1" } })).json()) as {
          engine: string;
        }[]
      ).map((r) => r.engine);
    const root = await served();
    assert.equal(root && fs.realpathSync(root), fs.realpathSync(mine));
    const context = await sv.open(tmp);
    const address = (file: string) => `${base}/?open=${encodeURIComponent(`:${file}`)}`;
    // outside the folder this window has open: refused with the usual message, and nothing changes: the workspace is
    // the same, no package started
    const outside = await context.newPage();
    await outside.goto(address(elsewhere));
    await outside.getByText(`Can't open ${elsewhere}`).waitFor();
    assert.equal(await served(), root, "the folder stays");
    assert.deepEqual(
      (await running()).filter((e) => e === "tiny"),
      [],
      "and the package is not started",
    );
    // climbing out of it by `..` is outside too
    const climbing = await context.newPage();
    const up = path.join(mine, "..", path.basename(hub), "stations", "tiny.pst");
    await climbing.goto(address(up));
    await climbing.getByText(`Can't open ${up}`).waitFor();
    assert.equal(await served(), root);
    // inside it: its path there, the same page as by the bare path; also through a link to the folder
    fs.symlinkSync(mine, path.join(tmp, "link"), "dir");
    for (const folder of [mine, path.join(tmp, "link")]) {
      const inside = await context.newPage();
      await inside.goto(address(path.join(folder, "tiny.pst")));
      await station(inside, "tiny").getByRole("heading", { name: /^tiny/ }).waitFor();
      assert.equal(await served(), root);
      await inside.close();
    }
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});
