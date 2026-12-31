// End to end (simplicial#604): Delete in Files, its Undo and the Trash, as in the other apps. In a folder: the open flow is
// saved before it goes, and closes; the note's Undo, Ctrl Z and the Trash bring it back; a Save that fails stops it; an
// example has none. In a shared hub, with two people and the host's own window: who else has the flow open reads "Moved
// to the trash", loses nothing, and goes on when it is back. The real engine and page; with SIMPLICIAL_E2E_SHOTS=<folder>,
// pictures of each moment.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test, type TestContext } from "node:test";
import type { Page } from "playwright-core";
import { missing, removeTemp, tempDir, waitFor } from "./harness.ts";
import { setValue, taken } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";
import { hubCli, Services } from "./stationFixture.ts";

const HUB = { id: "furuta", name: "Furuta Lab" };
const TOKEN = "x".repeat(48);
const SHOTS = process.env.SIMPLICIAL_E2E_SHOTS;
const flow = (value: number, duration = 0.1) => ({
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration, speed: 1 },
  flow: {
    nodes: [
      { id: "torque", type: "constant", params: { value }, pos: [0, 0] },
      { id: "shown", type: "display", pos: [320, 0] },
    ],
    edges: [{ from: ["torque", "y"], to: ["shown", "in"] }],
  },
});

const block = (p: Page, id: string) => p.locator(`.pg-flow .react-flow__node[data-id="${id}"]`);
const row = (p: Page, name: string) => p.locator(".hub-fly .file-row").filter({ hasText: name });
const note = (p: Page, words: string | RegExp) => p.locator(".toast").filter({ hasText: words });
const banner = (p: Page) => p.locator(".bay-lines > .pb-banner");
const openFlow = (p: Page, name: string) =>
  p.locator(".pg-flow .sum").filter({ hasText: name }).waitFor({ state: "attached" });
const picture = async (p: Page, name: string) => {
  if (!SHOTS) return;
  for (const scheme of ["light", "dark"] as const) {
    await p.emulateMedia({ colorScheme: scheme });
    await p.waitForTimeout(1500);
    await p.screenshot({ path: path.join(SHOTS, `${name}-${scheme}.png`) });
  }
};
/** Files, open over the bay with the focus in it. */
async function files(p: Page) {
  if (!(await p.locator(".hub-fly").count())) await p.locator(".ws-well").click();
  await p.waitForFunction(() => document.activeElement?.closest(".hub-fly .files-tree"));
}
/** Files › ⋯ › the item that starts with `label`. */
async function more(p: Page, label: RegExp) {
  await files(p);
  await p.locator(".hub-fly-head .files-more-key").click();
  await p.getByRole("menuitem", { name: label }).click();
}

/** A folder or hub "Furuta Lab" with two flows, a station and page servers on it, and a browser. */
async function lab(t: TestContext, kind: "folder" | "hub", duration?: number) {
  const tmp = tempDir(`trash-${kind}`);
  const root = path.join(tmp, "Furuta Lab");
  fs.mkdirSync(path.join(root, "swing"), { recursive: true });
  fs.writeFileSync(path.join(root, "swing/up.psf"), JSON.stringify(flow(7, duration)));
  fs.writeFileSync(path.join(root, "balance.psf"), JSON.stringify(flow(4)));
  fs.writeFileSync(path.join(root, "log.csv"), "t,theta\n0,0\n");
  if (kind === "hub") {
    fs.mkdirSync(path.join(root, ".paperboat"));
    fs.writeFileSync(path.join(root, ".paperboat/hub.toml"), `schema = 3\nid = "${HUB.id}"\nname = "${HUB.name}"\n`);
  }
  const sv = new Services();
  const env = sv.env(tmp, hubCli(tmp, kind === "hub" ? [{ ...HUB, path: root }] : []));
  t.after(() => sv.end(undefined, env, tmp).then(() => removeTemp(tmp)));
  const station = await sv.scratchpad(root, env);
  const errors: string[] = [];
  t.after(() => assert.deepEqual(errors, []));
  const window = async (url: string, headers?: Record<string, string>) => {
    const context = await sv.open(tmp, { viewport: { width: 1440, height: 900 }, extraHTTPHeaders: headers });
    context.setDefaultTimeout(15_000);
    const p = await context.newPage();
    p.on("pageerror", (e) => errors.push(e.message));
    if (headers)
      await p.routeWebSocket("**/ws/station/*", (page) => {
        const engine = new WebSocket(`ws://localhost:${station}`);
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
    await p.goto(url);
    return p;
  };
  const own = await sv.server(root, env);
  const shared = kind === "hub" ? await sv.server(root, { ...env, PAPERBOAT_GATEWAY_TOKEN: TOKEN }) : 0;
  const open = `open=${kind === "hub" ? HUB.id : ""}:`;
  return {
    root,
    read: (name: string) => JSON.parse(fs.readFileSync(path.join(root, name), "utf8")),
    there: (name: string) => fs.existsSync(path.join(root, name)),
    /** A window of whoever has the folder or hub on their computer. */
    async host(file = "swing/up.psf", more = "") {
      const p = await window(`http://127.0.0.1:${own}/?${open}${file}&station=ws://localhost:${station}${more}`);
      await openFlow(p, path.basename(file));
      await taken(p);
      return p;
    },
    /** A person's window through the share: their flow joins the others' by itself. */
    async guest(name: string, file = "swing/up.psf") {
      const p = await window(`http://127.0.0.1:${shared}/?${open}${file}`, {
        "X-Paperboat-Gateway": TOKEN,
        "X-Paperboat-Hub-Id": HUB.id,
        "X-Paperboat-Hub-Name": HUB.name,
        "X-Paperboat-Session-Id": `session-${name}`,
        "X-Paperboat-Person-Id": `person-${name}`,
        "X-Paperboat-Person-Name": name,
        "X-Paperboat-Station": String(station),
      });
      await p.getByText("Live · saved", { exact: true }).waitFor();
      await taken(p);
      return p;
    },
  };
}

test("Delete in Files saves the open flow, moves it to the trash and closes it; the note's Undo and Ctrl Z bring it back", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { host, read, there } = await lab(t, "folder");
  const p = await host();
  await setValue(p, "torque", "9");
  await block(p, "torque").click();
  await p.locator(".pg-flow .dirty").waitFor();
  await files(p);
  await row(p, "up.psf").focus();
  await picture(p, "files");
  await p.keyboard.press("Delete");
  await note(p, "up.psf").getByRole("button", { name: "Undo" }).waitFor();
  assert.equal(there("swing/up.psf"), false);
  await row(p, "up.psf").waitFor({ state: "detached" });
  await p.locator(".pg-flow .sum").filter({ hasText: "up.psf" }).waitFor({ state: "detached" });
  assert.ok(await p.locator(".hub-fly").isVisible(), "Files stays open");
  assert.ok(
    await p.evaluate(() => document.activeElement?.closest(".hub-fly .files-tree")),
    "with the focus, though the station's page came up behind it",
  );
  await picture(p, "trashed");

  await note(p, "up.psf").getByRole("button", { name: "Undo" }).click();
  await openFlow(p, "up.psf");
  await block(p, "torque").getByText("9", { exact: true }).waitFor(); // the edit went to the trash with it, saved
  assert.equal(read("swing/up.psf").flow.nodes[0].params.value, 9);
  assert.equal(read("swing/up.psf").flow.nodes.length, 2, "the picked block wasn't deleted too");

  // another file: the open flow stays, and Ctrl Z in Files is Files' alone
  await setValue(p, "torque", "11");
  await files(p);
  await row(p, "log.csv").focus();
  await p.keyboard.press("Delete");
  await row(p, "log.csv").waitFor({ state: "detached" });
  await openFlow(p, "up.psf");
  await p.keyboard.press(shortcut("z"));
  await row(p, "log.csv").waitFor();
  await block(p, "torque").getByText("11", { exact: true }).waitFor();
  await p.keyboard.press(shortcut("Shift+z"));
  await row(p, "log.csv").waitFor({ state: "detached" });
  assert.equal(there("log.csv"), false, "Ctrl Shift Z does it again");
});

test("Move to trash in a row's menu, and a Save that fails stops it", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { host, root, read, there } = await lab(t, "folder");
  const p = await host();
  await setValue(p, "torque", "9");
  await p.route("**/__paperboat/hub/file?*", (r) =>
    r.request().method() === "POST" ? r.fulfill({ status: 500, body: "the disk is full" }) : r.continue(),
  );
  await files(p);
  await row(p, "up.psf").click({ button: "right" });
  await p.getByRole("menuitem", { name: "Move to trash" }).click();
  await note(p, "Can't save up.psf").waitFor();
  assert.ok(there("swing/up.psf"));
  assert.equal(read("swing/up.psf").flow.nodes[0].params.value, 7);
  await openFlow(p, "up.psf");
  await p.locator(".pg-flow .dirty").waitFor();
  assert.equal(fs.existsSync(path.join(root, ".simplicial/trash")), false);
});

for (const kind of ["folder", "hub"] as const)
  test(`A value typed while Delete is on its way is entered and kept, ${kind === "folder" ? "in a folder" : "live in a shared hub"}`, {
    skip: missing,
    timeout: 120_000,
  }, async (t) => {
    const { host, guest, read, there } = await lab(t, kind);
    const p = kind === "folder" ? await host() : await guest("Ada");
    let answer!: () => void;
    const held = new Promise<void>((r) => (answer = r));
    let asked = false;
    await p.route("**/__paperboat/hub/trash?*", async (r) => {
      if (r.request().method() !== "POST") return r.continue();
      asked = true;
      await held;
      await r.continue();
    });
    await files(p);
    await row(p, "up.psf").focus();
    await p.keyboard.press("Delete");
    await waitFor("the trash asked", () => asked);
    await block(p, "torque").locator(".plate").dblclick();
    await block(p, "torque").locator('[aria-label="value"]').click();
    await p.keyboard.press(shortcut("a"));
    await p.keyboard.type("9");
    answer();
    const undo = note(p, "up.psf").getByRole("button", { name: "Undo" });
    await undo.waitFor();
    assert.equal(there("swing/up.psf"), false);
    await block(p, "torque").getByText("9", { exact: true }).waitFor(); // the flow stayed, with it
    if (kind === "folder") {
      await p.locator(".pg-flow .dirty").waitFor();
      await undo.click();
      await waitFor("the file back", () => there("swing/up.psf"));
      await p.keyboard.press(shortcut("s"));
    } else await banner(p).getByRole("button", { name: "Restore" }).click();
    await waitFor("the value in the file", () => read("swing/up.psf").flow.nodes[0].params.value === 9);
  });

test("Nothing in an example goes to the trash, and it has none", { skip: missing, timeout: 120_000 }, async (t) => {
  const { host, there } = await lab(t, "folder");
  const p = await host("balance.psf", "&example=simplicial/01-furuta&name=Furuta");
  await p.locator(".example-banner").waitFor();
  await files(p);
  await row(p, "log.csv").focus();
  await p.keyboard.press("Delete");
  await row(p, "log.csv").click({ button: "right" });
  const item = p.getByRole("menuitem", { name: "Move to trash" });
  await item.waitFor();
  assert.equal(await item.getAttribute("aria-disabled"), "true");
  await p.keyboard.press("Escape");
  await p.locator(".hub-fly-head .files-more-key").click();
  await p.getByRole("menuitem", { name: "Collapse all" }).waitFor();
  assert.equal(await p.getByRole("menuitem", { name: /Trash/ }).count(), 0);
  assert.ok(there("log.csv"));
});

test("The Trash: Restore, beside a new file of the same name, Delete forever and Empty trash", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { host, root, there } = await lab(t, "folder");
  const p = await host("balance.psf");
  await files(p);
  await row(p, "swing").click();
  for (const name of ["log.csv", "up.psf"]) {
    await row(p, name).focus();
    await p.keyboard.press("Delete");
    await row(p, name).waitFor({ state: "detached" });
  }
  fs.writeFileSync(path.join(root, "log.csv"), "t\n");
  await more(p, /^Trash \(2\)/);
  const dialog = p.getByRole("dialog", { name: "Trash" });
  const item = (name: string) => dialog.locator(".trash-row").filter({ hasText: name });
  await dialog.getByText("kept 30 days").waitFor();
  await picture(p, "trash");
  await item("log.csv").getByRole("button", { name: "Restore" }).click();
  await item("log.csv").waitFor({ state: "detached" });
  assert.equal(fs.readFileSync(path.join(root, "log.csv"), "utf8"), "t\n");
  assert.equal(fs.readFileSync(path.join(root, "log (restored).csv"), "utf8"), "t,theta\n0,0\n");
  await item("up.psf").getByRole("button", { name: "Delete forever" }).click();
  await p
    .getByRole("dialog", { name: "Delete up.psf forever?" })
    .getByRole("button", { name: "Delete forever" })
    .click();
  await dialog.getByText("The trash is empty.").waitFor();
  assert.deepEqual(fs.readdirSync(path.join(root, ".simplicial/trash")), []);
  assert.equal(there("swing/up.psf"), false);
  await p.keyboard.press("Escape");
  await dialog.waitFor({ state: "detached" });
});

test("A flow that runs goes to the trash, and its run goes on until Run › Cancel", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { host, there } = await lab(t, "folder", 60);
  const p = await host();
  await p.keyboard.press(shortcut("r"));
  await p.locator(".run-status.status-running").first().waitFor({ state: "attached" });
  await files(p);
  await row(p, "up.psf").focus();
  await p.keyboard.press("Delete");
  await waitFor("the flow in the trash", () => !there("swing/up.psf"));
  await row(p, "up.psf").waitFor({ state: "detached" });
  await p.waitForTimeout(1000);
  const cancel = p.getByRole("menuitem", { name: /^Cancel/ });
  const goesOn = async () => {
    await p.locator(".menubar .menu-title").filter({ hasText: /^Run$/ }).click();
    await cancel.waitFor();
    return (await cancel.getAttribute("aria-disabled")) !== "true";
  };
  assert.ok(await goesOn(), "the run goes on");
  await cancel.click();
  await waitFor("the run to end", async () => {
    const on = await goesOn();
    await p.keyboard.press("Escape");
    return !on;
  });
});

test("A shared flow somebody else deletes: Moved to the trash, nothing written, and on with it once it is back", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { host, guest, root, read, there } = await lab(t, "hub");
  const [ada, ben, own] = await Promise.all([guest("Ada"), guest("Ben"), host()]);
  await setValue(ada, "torque", "9");
  await block(ben, "torque").getByText("9", { exact: true }).waitFor();

  await files(ada);
  await row(ada, "up.psf").focus();
  await ada.keyboard.press("Delete");
  await note(ada, "Moved up.psf to the trash").waitFor();
  for (const p of [ben, own]) await banner(p).getByText("Moved to the trash", { exact: true }).waitFor();
  assert.equal(await banner(ada).count(), 0, "it closed where it was deleted");
  await openFlow(ben, "up.psf");
  await picture(ben, "elsewhere");
  // what Ben does meanwhile waits in the window, and makes no file
  await setValue(ben, "torque", "12");
  await ben.waitForTimeout(2500);
  assert.equal(there("swing/up.psf"), false);
  assert.equal(await ben.getByText("Live conflict").count(), 0);

  // the hub's own trash, for everybody in it, with who put it there
  await more(own, /^Trash \(1\)/);
  await own.getByRole("dialog", { name: "Trash" }).getByText("Ada").waitFor();
  await own.keyboard.press("Escape");
  assert.equal(fs.readdirSync(path.join(root, ".paperboat/trash")).length, 1);

  await banner(ben).getByRole("button", { name: "Restore" }).click();
  for (const p of [ben, own]) await banner(p).waitFor({ state: "detached" });
  await ben.getByText("Live · saved", { exact: true }).waitFor();
  await waitFor("Ben's edit in the file", () => read("swing/up.psf").flow.nodes[0].params.value === 12);
});

test("Save as… under the name of the flow that went to the trash makes it anew, and the first comes back beside it", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { guest, read, there } = await lab(t, "hub");
  const [ada, ben] = await Promise.all([guest("Ada"), guest("Ben")]);
  await files(ada);
  await row(ada, "up.psf").focus();
  await ada.keyboard.press("Delete");
  await banner(ben).getByText("Moved to the trash", { exact: true }).waitFor();

  await setValue(ben, "torque", "12");
  await banner(ben).getByRole("button", { name: "Save as…" }).click();
  await ben.getByLabel("File name", { exact: true }).fill("up");
  await ben.getByRole("button", { name: "Save", exact: true }).click();
  await waitFor("Ben's flow", () => there("swing/up.psf") && read("swing/up.psf").flow.nodes[0].params.value === 12);
  await banner(ben).waitFor({ state: "detached" });
  await ben.getByText("Live · saved", { exact: true }).waitFor();

  await more(ada, /^Undo/);
  await waitFor("Ada's flow", () => there("swing/up (restored).psf"));
  assert.equal(read("swing/up (restored).psf").flow.nodes[0].params.value, 7);
  assert.equal(read("swing/up.psf").flow.nodes[0].params.value, 12);
});

test("A folder goes with the flow somebody has open in it, and their window follows it to its new name", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { guest, root, read, there } = await lab(t, "hub");
  const [ada, ben] = await Promise.all([guest("Ada", "balance.psf"), guest("Ben")]);
  await files(ada);
  await row(ada, "swing").focus();
  await ada.keyboard.press("Delete");
  await banner(ben).getByText("Moved to the trash", { exact: true }).waitFor();
  assert.equal(there("swing"), false);
  fs.mkdirSync(path.join(root, "swing")); // somebody makes another of that name
  await banner(ben).getByRole("button", { name: "Restore" }).click();
  await banner(ben).waitFor({ state: "detached" });
  await waitFor("the folder beside it", () => there("swing (restored)/up.psf"));
  await ben.getByText("Live · saved", { exact: true }).waitFor();
  await setValue(ben, "torque", "12");
  await waitFor("Ben's edit where the flow is now", () => {
    return read("swing (restored)/up.psf").flow.nodes[0].params.value === 12;
  });
  assert.equal(there("swing/up.psf"), false);
});
