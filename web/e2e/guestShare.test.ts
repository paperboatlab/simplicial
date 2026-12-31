// What guests do in a real `paperboat share` of a hub, and what the host's own window sees of it. The set-up is
// shareFixture.ts.
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import { running, sleep, waitFor } from "./harness.ts";
import { button, live, move, node, setValue, subsystem } from "./liveFixture.ts";
import { drop, holding, inFile, lab, renameFlow, shows, skip, together, typing } from "./shareFixture.ts";
import { shortcut } from "./shortcuts.ts";
import { HOST, packStation, writeFlow } from "./stationFixture.ts";

test("host and two guests draw in one flow at once: every window and the file end the same, with everybody's pointer", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share("--run-code");
  const host = await w.host();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  const all = [host, ada, bo];
  await Promise.all(all.map((p) => live(p, 3)));
  await Promise.all([setValue(host, "a", "101"), setValue(ada, "b", "202"), setValue(bo, "c", "303")]);
  await move(bo, "d", 0, 120);
  await inFile(() => w.values(), { a: 101, b: 202, c: 303 });
  await waitFor("the moved block in the file", () => w.disk().flow.nodes.find((n) => n.id === "d")!.pos![1] > 0);
  for (const p of all) {
    await shows(p, "a", 101);
    await shows(p, "b", 202);
    await shows(p, "c", 303);
    await live(p, 3);
  }
  // (the window that moved it keeps its fraction of a pixel; the file and the others have it whole)
  const height = (p: Page) => node(p, "d").evaluate((n) => Math.round(new DOMMatrix(getComputedStyle(n).transform).f));
  await waitFor("every window to have the block in one place", async () => {
    const at = await Promise.all(all.map(height));
    return at[0]! > 0 && new Set(at).size === 1;
  });
  for (const p of all) await p.mouse.move(900, 500);
  const pointers = (p: Page) => p.locator(".flow-peer-pointer").allTextContents();
  for (const p of all) await waitFor("the two others' pointers", async () => (await pointers(p)).length === 2);
  const names = await Promise.all(all.map(pointers));
  assert.deepEqual(names[0]!.sort(), ["Ada", "Bo"]);
  assert.ok(names[1]!.includes("Bo") && !names[1]!.includes("Ada"), `Ada sees ${names[1]!.join(", ")}`);
  assert.ok(names[2]!.includes("Ada") && !names[2]!.includes("Bo"), `Bo sees ${names[2]!.join(", ")}`);
});

// as after an update of Paperboat, or `systemctl --user restart paperboat-share` (#976)
test("a guest's page goes on when the share starts again at its address, with what was changed meanwhile", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const end = await w.share();
  const ada = await w.guest("Ada");
  await live(ada, 1);
  await setValue(ada, "a", "101");
  await inFile(() => w.values(), { a: 101, b: 2, c: 3 });
  await end("SIGTERM");
  await ada.getByText("Live · saved", { exact: true }).waitFor({ state: "detached" });
  await setValue(ada, "b", "202");
  await w.share();
  await inFile(() => w.values(), { a: 101, b: 202, c: 3 });
  await live(ada, 1);
  await setValue(ada, "c", "303");
  await inFile(() => w.values(), { a: 101, b: 202, c: 303 });
  assert.equal(await ada.getByRole("dialog", { name: "Simplicial stopped" }).count(), 0);
});

test("a guest's Files lists what another program writes in the hub, and drops what goes, with nobody touching it", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const ada = await w.guest("Ada");
  await ada.locator(".ws-well").click();
  const row = (name: string) => ada.locator(".hub-fly .file-row").filter({ hasText: name });
  await row("flow.psf").waitFor();
  fs.writeFileSync(path.join(w.root, "run.csv"), "0\n");
  await row("run.csv").waitFor();
  fs.rmSync(path.join(w.root, "run.csv"));
  await row("run.csv").waitFor({ state: "detached" });
});

test("a guest's block library has the hub's subsystems, and places one as a link", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "part.pss"), subsystem);
  await w.share();
  const ada = await w.guest("Ada");
  await live(ada, 1);
  await ada.locator(".pg-flow .key").filter({ hasText: "Add block" }).click();
  await ada.locator('.lib-nav .tk-row[data-toolkit="This hub"]').click();
  await ada.locator(".lib-cards .tk-block", { hasText: "part" }).click();
  await waitFor("the link in the file", () => w.disk().flow.groups?.[0]?.source?.path === "part.pss");
});

test("the host renames the open file: a guest's next word is in the renamed one", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const host = await w.host();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await Promise.all([host, ada, bo].map((p) => live(p, 3)));
  await setValue(host, "a", "101");
  await shows(ada, "a", 101);
  await shows(bo, "a", 101);
  renameFlow(w.root, "renamed.psf");
  await setValue(ada, "b", "202");
  await inFile(() => w.values("renamed.psf"), { a: 101, b: 202, c: 3 });
  assert.equal(fs.existsSync(path.join(w.root, "flow.psf")), false, "no file came back under the old name");
  await shows(host, "b", 202);
  await shows(bo, "b", 202);
  await setValue(host, "c", "303");
  await shows(ada, "c", 303);
  await shows(bo, "c", 303);
  await inFile(() => w.values("renamed.psf"), { a: 101, b: 202, c: 303 });
  await Promise.all([host, ada, bo].map((p) => live(p, 3)));
  for (const p of [host, ada, bo]) await waitFor("the new name", () => p.url().includes("renamed.psf"));
});

test("a rename keeps what a guest is typing", { skip, timeout: 120_000 }, async (t) => {
  const w = await lab(t);
  const { host, ada } = await together(w);
  // the guest's page hears of the rename by its presence before its live flow does
  const release = await holding(ada, () => true);
  const enter = await typing(ada, "b", "202");
  renameFlow(w.root, "renamed.psf");
  await ada.waitForTimeout(2500);
  release();
  await enter();
  await inFile(() => w.values("renamed.psf"), { a: 1, b: 202, c: 3 });
  assert.equal(fs.existsSync(path.join(w.root, "flow.psf")), false, "no file came back under the old name");
  await shows(host, "b", 202);
});

test("somebody the host takes out is told so, and takes along what they had typed", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const ada = await w.guest("Ada");
  await live(ada, 1);
  // typed and not yet entered
  await typing(ada, "b", "7");
  await w.takeOut("Ada");
  const told = ada.getByRole("dialog", { name: "Taken out of this hub" });
  await told.waitFor();
  assert.match(
    await told.innerText(),
    /Host has taken you out of this hub\.\s+To come back, ask for a new invitation\./,
  );
  await waitFor("no more trying", async () => (await ada.getByText("Lost the station").count()) === 0);
  // (the kit's own list of people asks once more, and then once a minute)
  const asked: string[] = [];
  ada.on("request", (r) => r.url().includes("__paperboat") && asked.push(r.url()));
  ada.on("websocket", (socket) => asked.push(socket.url()));
  await new Promise((done) => setTimeout(done, 2500));
  assert.deepEqual(asked, [], "the host's computer is asked nothing more");
  assert.equal(await told.getByRole("button", { name: /^Sign in/ }).count(), 0, "signing in brings nobody back");
  const [file] = await Promise.all([
    ada.waitForEvent("download"),
    told.getByRole("button", { name: "Download draft" }).click(),
  ]);
  const kept = JSON.parse(fs.readFileSync(await file.path(), "utf8")) as { flow: StationFlow["flow"] };
  assert.deepEqual(kept.flow.nodes.find((n) => n.id === "b")?.params, { value: 7 });
  assert.equal(w.values().b, 2, "the file is as it was");
  // closed, the flow is there to read, and takes no change
  await ada.keyboard.press("Escape");
  await told.waitFor({ state: "detached" });
  await drop(ada, "a");
  await new Promise((done) => setTimeout(done, 1000));
  assert.equal(await node(ada, "a").count(), 1);
  await button(ada, "Taken out").click();
  await told.waitFor();
  // looking round the hub asks it nothing either
  await ada.keyboard.press("Escape");
  await told.waitFor({ state: "detached" });
  await ada.locator(".ws-well").click();
  await ada.locator(".hub-fly").waitFor();
  await new Promise((done) => setTimeout(done, 1500));
  assert.deepEqual(asked, [], "the host's computer is asked nothing more");
});

test("a guest whose sign-in ended while the share was down is told so, and takes along what they had typed", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const end = await w.share();
  const ada = await w.guest("Ada");
  await live(ada, 1);
  await end("SIGKILL");
  await ada.getByText("Lost the station").waitFor();
  // typed and not yet entered, with nothing to hear it
  await typing(ada, "b", "7");
  w.forget("Ada");
  await w.share();
  const told = ada.getByRole("dialog", { name: "Access ended" });
  await told.waitFor();
  // F1 on it opens the page on a shared hub's access, not the one on Simplicial stopped
  assert.equal(await told.getAttribute("data-help"), "simplicial.dialog.access-ended");
  const help = JSON.parse(fs.readFileSync(new URL("../dist/docs/reader/help.json", import.meta.url), "utf8")).help;
  assert.equal(help["simplicial.dialog.access-ended"], "guides/share/work-in-a-shared-hub#troubleshooting");
  assert.match(await told.innerText(), /Your sign-in to this hub has ended\./);
  await told.getByRole("button", { name: "Sign in, in a new tab" }).waitFor();
  await waitFor("no more trying", async () => (await ada.getByText("Lost the station").count()) === 0);
  const [file] = await Promise.all([
    ada.waitForEvent("download"),
    told.getByRole("button", { name: "Download draft" }).click(),
  ]);
  const kept = JSON.parse(fs.readFileSync(await file.path(), "utf8")) as { flow: StationFlow["flow"] };
  assert.deepEqual(kept.flow.nodes.find((n) => n.id === "b")?.params, { value: 7 });
  assert.equal(w.values().b, 2, "the file is as it was");
  await ada.keyboard.press("Escape");
  await told.waitFor({ state: "detached" });
  await button(ada, "Access ended").click();
  await told.waitFor();
});

test("a guest's run goes on when the host changes what they may do", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "flow.psf"), JSON.stringify({ ...w.disk(), run: { duration: 10, speed: 1 } }));
  await w.share("--run-code");
  const ada = await w.guest("Ada");
  await live(ada, 1);
  await ada.locator('.run-player button[aria-label="Run"]:enabled').waitFor();
  await ada.keyboard.press(shortcut("r"));
  await ada.locator(".run-status.status-running").waitFor();
  // the page has the run again within a second or two: a failure said in between is noted as it is drawn
  await ada.evaluate(() => {
    const note = () => {
      if (
        document.querySelector(".run-status.status-failed") ||
        document.body.textContent!.includes("went away mid-run")
      )
        document.documentElement.dataset.saidFailed = "";
    };
    new MutationObserver(note).observe(document.body, {
      subtree: true,
      childList: true,
      characterData: true,
      attributes: true,
    });
  });
  // the flow needs no right to run code: losing it cuts the guest's connections, and nothing else
  const back = ada.waitForEvent("websocket");
  await w.may("Ada", "edit");
  await back;
  await ada.locator(".run-status.status-done").waitFor({ timeout: 30_000 });
  assert.equal(await ada.locator("html[data-said-failed]").count(), 0, "the run was never said to have failed");
});

// A flow is taken onto this window's station only where Save alone would tell anybody: not by a guest, whose window
// works in the live flow, and not while another has it open there.
test("a guest gets no Open on their station, nor does the host while a guest has the flow open", {
  skip: skip || (!fs.existsSync(HOST) && "no replacement station (PAPERBOAT_BUILD_TESTS)"),
  timeout: 240_000,
}, async (t) => {
  const w = await lab(t, { PAPERBOAT_STATION: HOST });
  const sha256 = packStation(w.tmp, path.join(w.root, "stations/rig.pst"), w.env);
  writeFlow(w.root, "rig.psf", { name: "tiny", version: "0.1.0", sha256, path: "stations/rig.pst" });
  await w.share("--run-code");
  const ada = await w.guest("Ada");
  const question = (p: Page) => p.getByRole("dialog", { name: "Another station" });
  const keys = (p: Page) => question(p).locator(".dialog-actions button").allInnerTexts();
  const open = async (p: Page, file: string) => {
    await p.keyboard.press(shortcut("o"));
    const picker = p.getByRole("dialog", { name: /^Open a flow or a station/ });
    await picker.locator(`[data-path="${file}"]`).click();
    await picker.getByRole("button", { name: "Open", exact: true }).click();
  };

  await open(ada, "rig.psf");
  await question(ada).waitFor();
  assert.deepEqual(await keys(ada), ["Cancel", "New window", "Switch"]);
  await question(ada).getByRole("button", { name: "Cancel" }).click();

  // the host's window goes to the rig, where flow.psf, a flow on the scratchpad, is another station's
  const host = await w.host();
  await open(host, "stations/rig.pst");
  await question(host).getByRole("button", { name: "Switch" }).click();
  await host.getByRole("region", { name: "tiny, the station" }).waitFor();
  await open(host, "flow.psf");
  await question(host).waitFor();
  assert.deepEqual(await keys(host), ["Cancel", "New window", "Switch"], "Ada has it open");
  await question(host).getByRole("button", { name: "Cancel" }).click();

  await ada.close({ runBeforeUnload: true });
  await waitFor("the key once Ada has left", async () => {
    await open(host, "flow.psf");
    await question(host).waitFor();
    if ((await keys(host)).includes("Open on tiny")) return true;
    await question(host).getByRole("button", { name: "Cancel" }).click();
    return false;
  });

  // with nobody else in it the host takes it: it is their own to save, and then live on the rig
  await question(host).getByRole("button", { name: "Open on tiny" }).click();
  await host.locator(".pg-flow .sum", { hasText: "flow.psf" }).waitFor();
  await host.locator(".pg-flow .dirty").waitFor();
  await host.keyboard.press(shortcut("s"));
  await host.locator(".toast", { hasText: "Saved flow.psf" }).waitFor();
  await live(host, 1);
  const saved = () => JSON.parse(fs.readFileSync(path.join(w.root, "flow.psf"), "utf8"));
  assert.equal(saved().station.name, "tiny");
  assert.equal(saved().station.path, "stations/rig.pst");
  assert.equal(await question(host).count(), 0);
  assert.equal(await host.locator(".pg-flow .dirty").count(), 0);
});

// #1157: closing a window ends nothing in a share. What it runs ends when the host stops sharing.
test("the last guest leaving ends nothing of the share, and stopping the share ends it all", {
  skip: skip || (!fs.existsSync(HOST) && "no replacement station (PAPERBOAT_BUILD_TESTS)"),
  timeout: 240_000,
}, async (t) => {
  const w = await lab(t);
  // the station host a share runs a guest's package with: the one beside its `paperboat`
  fs.symlinkSync(HOST, path.join(w.tmp, "paperboat-station"));
  const sha256 = packStation(w.tmp, path.join(w.root, "stations/rig.pst"), w.env);
  writeFlow(w.root, "rig.psf", { name: "tiny", version: "0.1.0", sha256, path: "stations/rig.pst" });
  const share = await w.share("--run-code");
  /** What the share runs: its page server, its station and the hosts of the packages its guests started. */
  const programs = () =>
    execFileSync("ps", ["-A", "-o", "pid=,ppid=,args="], { encoding: "utf8" })
      .split("\n")
      .map((line) => line.trim().split(/\s+/))
      .filter(
        ([, parent, program]) =>
          parent === String(share.pid) && /\/apps\/simplicial\/bin\/|station$/.test(program ?? ""),
      )
      .map(([pid]) => Number(pid))
      .sort((a, b) => a - b);
  assert.equal(programs().length, 2, "its page server and its station");
  const guest = await w.guest("Ada");
  // a share's server says no count of windows, so a guest is asked nothing when they close
  assert.equal(await guest.evaluate(() => (globalThis as { paperboatWindows?: number }).paperboatWindows), undefined);
  // the guest takes their window to the package, which the share starts
  await guest.keyboard.press(shortcut("o"));
  const picker = guest.getByRole("dialog", { name: /^Open a flow or a station/ });
  await picker.locator('[data-path="rig.psf"]').click();
  await picker.getByRole("button", { name: "Open", exact: true }).click();
  await guest.getByRole("dialog", { name: "Another station" }).getByRole("button", { name: "Switch" }).click();
  await guest.locator(".pg-flow .sum", { hasText: "rig.psf" }).waitFor();
  await waitFor("the share to run the guest's package", () => programs().length === 3);
  const before = programs();
  // the share is what lives and dies: its server is no session on the list, only the host's own page server is
  assert.equal((await running(w.env, "session.list")).length, 1);
  await guest.context().close();
  await sleep(25_000); // past the time a session is given after its last window
  assert.deepEqual(programs(), before);
  await share("SIGTERM");
  await waitFor("what the share ran to end", () => {
    const still = execFileSync("ps", ["-A", "-o", "pid="], { encoding: "utf8" }).split("\n").map(Number);
    assert.deepEqual(
      before.filter((pid) => still.includes(pid)),
      [],
    );
    return true;
  });
});
