// The host's own window as a `paperboat share` of its hub ends: it goes on by its own page server with their work.
// The set-up is shareFixture.ts.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { type TestContext, test } from "node:test";
import type { Page } from "playwright-core";
import type { GraphNode, StationFlow } from "../src/protocol.ts";
import { waitFor } from "./harness.ts";
import { button, handle, live, node, setValue, subsystem, wires } from "./liveFixture.ts";
import {
  addBlock,
  blocks,
  drop,
  holding,
  inFile,
  lab,
  renameFlow,
  seed,
  shows,
  skip,
  together,
  typing,
} from "./shareFixture.ts";
import { shortcut } from "./shortcuts.ts";

/** Types a value into `id`'s field, opening it again if the window locked it under the typing (it changes servers). */
async function type(p: Page, id: string, value: string) {
  for (let left = 3; ; left--)
    try {
      await node(p, id).locator(".plate").dblclick({ timeout: 4000 });
      const field = node(p, id).locator('[aria-label="value"]');
      await field.fill(value, { timeout: 2000 });
      await field.press("Enter", { timeout: 2000 });
      return await p.keyboard.press("Escape");
    } catch (error) {
      if (!left) throw error;
    }
}
/** Where a block is on the canvas, in the flow's own measure. */
const place = (p: Page, id: string) =>
  node(p, id).evaluate((n) => {
    const at = new DOMMatrix(getComputedStyle(n).transform);
    return [Math.round(at.e), Math.round(at.f)];
  });
/** The host's window is on its own server again, and the canvas takes their hand. */
const own = (p: Page) => button(p, "Edit live").waitFor();

for (const [signal, how] of [
  ["SIGTERM", "stopped"],
  ["SIGKILL", "killed"],
] as const)
  test(`a share that is ${how} while the host types takes no word of theirs`, { skip, timeout: 150_000 }, async (t) => {
    const w = await lab(t);
    const end = await w.share();
    const host = await w.host();
    const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
    await Promise.all([host, ada, bo].map((p) => live(p, 3)));
    await setValue(host, "a", "101");
    await shows(ada, "a", 101);
    await shows(bo, "a", 101);
    await typing(host, "b", "1");
    // (the window's read of the file waits, so that the next key falls while it changes servers)
    let read!: () => void;
    const reading = new Promise<void>((done) => (read = done));
    await host.route("**/__paperboat/hub/file?*", async (route) => {
      await reading;
      await route.continue();
    });
    await end(signal);
    await button(host, "Joining…").waitFor();
    await host.keyboard.press("0");
    // (a slow switch: the key is still there when it ends, past the 3 s the kit holds keys unless told)
    await new Promise((done) => setTimeout(done, 3500));
    read();
    // they keep their place: the same field, open, with that key in it and the cursor behind it
    const field = node(host, "b").locator('[aria-label="value"]');
    await waitFor("the field typed into", async () => {
      assert.equal(await field.inputValue(), "10");
      assert.ok(await field.evaluate((f) => f === document.activeElement));
      return true;
    });
    await host.keyboard.press("2");
    await host.keyboard.press("Enter");
    await host.keyboard.press("Escape");
    await type(host, "c", "103");
    await addBlock(host);
    await button(host, "Edit live").waitFor(); // on its own server again
    await shows(host, "a", 101);
    await shows(host, "b", 102);
    await shows(host, "c", 103);
    assert.equal(await blocks(host).count(), 5);
    if (await host.locator(".pg-flow .dirty").count()) await host.keyboard.press(shortcut("s"));
    await inFile(() => w.values(), { a: 101, b: 102, c: 103 });
    await waitFor("the new block in the file", () => w.disk().flow.nodes.length === 5);
    await host.locator(".pg-flow .dirty").waitFor({ state: "detached" });
  });

test("a share that ends over a change of a block a guest deleted keeps the block and its wire, unsaved", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host, ada } = await together(w);
  const release = await holding(host, (route) => route === "steps");
  await setValue(host, "a", "101");
  await drop(ada, "a");
  await waitFor("the block gone from the file", () => !w.disk().flow.nodes.some((n) => n.id === "a"));
  await end("SIGTERM");
  release();
  await own(host);
  await shows(host, "a", 101);
  assert.equal(await wires(host).count(), 1);
  await host.locator(".pg-flow .dirty").waitFor();
  await type(host, "c", "303");
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 101, b: 2, c: 303 });
  assert.equal(w.disk().flow.edges.length, 1);
});

// A press records a flow that is still being opened as saved. One that comes before the canvas has what was read must
// not: the flow before was then the saved one, the read flow a change to it, and the switch, which waits for a flow
// with no change, left the canvas locked and the host's own change off it.
test("a key pressed as a share ends records nothing the canvas doesn't have yet", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host, ada } = await together(w);
  const release = await holding(host, (route) => route === "steps");
  await setValue(host, "a", "101");
  await drop(ada, "a");
  await waitFor("the block gone from the file", () => !w.disk().flow.nodes.some((n) => n.id === "a"));
  // a key after each thing the window draws
  await host.evaluate(() =>
    new MutationObserver(() => window.dispatchEvent(new KeyboardEvent("keydown", { key: "Shift" }))).observe(
      document.body,
      { subtree: true, childList: true, characterData: true, attributes: true },
    ),
  );
  await end("SIGTERM");
  release();
  await own(host);
  // the block and its wire are there, unsaved, and the canvas takes their hand
  await shows(host, "a", 101);
  assert.equal(await wires(host).count(), 1);
  await host.locator(".pg-flow .dirty").waitFor();
  await type(host, "c", "303");
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 101, b: 2, c: 303 });
  assert.equal(w.disk().flow.edges.length, 1);
});

test("a share that ends over changes it had written already finds nothing to clash", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host, ada } = await together(w);
  const release = await holding(host, () => true, true);
  await addBlock(host); // written, and the answer lost
  await waitFor("the new block in the file", () => w.disk().flow.nodes.length === 5);
  await drop(host, "c"); // never sent
  await setValue(ada, "b", "202");
  await inFile(() => w.values(), { a: 1, b: 202, c: 3 });
  await end("SIGTERM");
  release();
  await own(host);
  // (dirty once the window has what it had on top of the file again)
  await host.locator(".pg-flow .dirty").waitFor();
  await shows(host, "b", 202);
  assert.equal(await blocks(host).count(), 4);
  assert.equal(await button(host, "Live conflict").count(), 0);
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 1, b: 202 });
  assert.equal(w.disk().flow.nodes.length, 4);
});

test("a share that ends while a block is dragged leaves it where it is put down", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host } = await together(w);
  const release = await holding(host, (route) => route === "steps");
  await setValue(host, "b", "102"); // on its way: its answer comes while the block is in the hand
  const box = (await handle(host, "c").boundingBox())!;
  const x = box.x + box.width / 2,
    y = box.y + box.height / 2;
  const was = await place(host, "c");
  await host.mouse.move(x, y);
  await host.mouse.down();
  await host.mouse.move(x + 60, y, { steps: 4 });
  await end("SIGTERM");
  release();
  await host.waitForTimeout(2000);
  await host.mouse.move(x + 200, y + 40, { steps: 4 });
  const put = await place(host, "c");
  assert.ok(put[0]! > was[0]!, "the block is still in the hand");
  await host.mouse.up();
  await own(host);
  await shows(host, "b", 102);
  assert.deepEqual(await place(host, "c"), put);
  if (await host.locator(".pg-flow .dirty").count()) await host.keyboard.press(shortcut("s"));
  await waitFor("the block's place in the file", () => {
    const at = w.disk().flow.nodes.find((n) => n.id === "c")!.pos!;
    return Math.abs(at[0] - put[0]!) <= 1 && Math.abs(at[1] - put[1]!) <= 1;
  });
  assert.equal(w.values().b, 102);
});

/** Saves until `done`: a Save pressed while the window is still going on from the share isn't taken. */
const saveUntil = (host: Page, what: string, done: () => boolean) =>
  waitFor(what, async () => {
    await host.keyboard.press(shortcut("s"));
    return done();
  });
/** A host window live at a share of the seeded flow with `more` in it, and the share's end, which the window has seen
 *  only as far as the lock: it reads the file once `release()` is called. */
async function endingUnder(t: TestContext, more: Partial<StationFlow["flow"]>) {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "flow.psf"), JSON.stringify({ ...seed, flow: { ...seed.flow, ...more } }));
  const end = await w.share();
  const host = await w.host();
  await live(host, 1);
  return {
    w,
    host,
    async end() {
      let release!: () => void;
      const held = new Promise<void>((r) => (release = r));
      let asked = false;
      await host.route("**/__paperboat/hub/file?*", async (route) => {
        asked = true;
        await held;
        await route.continue();
      });
      await end("SIGTERM");
      await waitFor("the window reading the file", () => asked);
      return release;
    },
  };
}

// (a note and a port's name close when the cursor leaves them, and nothing opens them again)
test("a share that ends while the host writes a note leaves it open", { skip, timeout: 120_000 }, async (t) => {
  const note: GraphNode = { id: "n", type: "comment", params: { text: "Old" }, pos: [320, 240] };
  const { w, host, end } = await endingUnder(t, { nodes: [...seed.flow.nodes, note] });
  await node(host, "n").dblclick();
  const field = host.getByRole("textbox", { name: "Text of the note" });
  await host.keyboard.type("New");
  // As on a slow computer: the canvas measures the blocks it is given some frames later, not before the next one.
  await host.evaluate(() => {
    const observe = ResizeObserver.prototype.observe;
    ResizeObserver.prototype.observe = function (target, options) {
      setTimeout(() => observe.call(this, target, options), 100);
    };
  });
  const release = await end();
  release();
  await waitFor("the field to take keys again", () => field.evaluate((f) => f.matches(":read-write")));
  await host.keyboard.type(" words");
  assert.equal(await field.inputValue(), "New words");
  await saveUntil(
    host,
    "the note in the file",
    () => w.disk().flow.nodes.find((n) => n.id === "n")?.params?.text === "New words",
  );
});

test("a share that ends while the host types a port's name loses none of it", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const port: GraphNode = { id: "i", type: "inport", params: { name: "Old" }, pos: [640, 0] };
  const { w, host, end } = await endingUnder(t, {
    nodes: [...seed.flow.nodes, port],
    groups: [{ id: "s", kind: "subsystem", label: "Sub", nodes: ["i"] }],
  });
  await node(host, "s").locator(".block-name").first().dblclick();
  await node(host, "i").locator(".port-pill").dblclick();
  const field = host.getByRole("textbox", { name: "Name of In 1" });
  await host.keyboard.type("ga");
  const release = await end();
  await host.keyboard.type("in");
  release();
  await host.keyboard.press("Enter");
  await field.waitFor({ state: "detached" });
  await saveUntil(
    host,
    "the name in the file",
    () => w.disk().flow.nodes.find((n) => n.id === "i")?.params?.name === "gain",
  );
});

test("a share that ends with the open flow in the trash leaves the window on it, with Restore", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host, ada } = await together(w);
  await setValue(host, "a", "101");
  await inFile(() => w.values(), { a: 101, b: 2, c: 3 });
  await ada.locator(".ws-well").click();
  await ada.locator(".hub-fly .file-row").filter({ hasText: "flow.psf" }).focus();
  await ada.keyboard.press("Delete");
  await waitFor("the flow in the trash", () => !fs.existsSync(path.join(w.root, "flow.psf")));
  const banner = host.getByText("Moved to the trash", { exact: true });
  await banner.waitFor();
  // The window goes on from the share with a look for the file, which it doesn't find. Wait for that answer (under the
  // banner the bar has no live key to say it). A window that hasn't begun that yet takes the cursor from the field as
  // it is filled, and fill() puts its text in with no key press, so nothing holds it: it goes nowhere.
  const looked = host.waitForResponse((r) => r.url().includes("/__paperboat/hub/file?") && r.status() === 404);
  await end("SIGTERM");
  await looked;
  await type(host, "c", "303");
  await shows(host, "c", 303);
  await banner.waitFor();
  await host.getByRole("button", { name: "Restore", exact: true }).click();
  await banner.waitFor({ state: "detached" });
  await shows(host, "a", 101);
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 101, b: 2, c: 303 });
  await host.locator(".pg-flow .dirty").waitFor({ state: "detached" });
});

test("a share that ends right after a rename the window hasn't heard of leaves it on the renamed flow", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const { end, host } = await together(w);
  await setValue(host, "a", "101");
  await inFile(() => w.values(), { a: 101, b: 2, c: 3 });
  // the host's page hears nothing while the flow is renamed and the share ends
  let release!: () => void;
  const released = new Promise<void>((done) => (release = done));
  await host.route("**/__paperboat/hub/**", async (route) => {
    await released;
    await route.continue().catch(() => {});
  });
  renameFlow(w.root, "renamed.psf");
  await end("SIGTERM");
  release();
  await own(host);
  await waitFor("the new name", async () => (await host.title()).includes("renamed"));
  await type(host, "c", "303");
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values("renamed.psf"), { a: 101, b: 2, c: 303 });
  assert.equal(fs.existsSync(path.join(w.root, "flow.psf")), false, "no file came back under the old name");
});

test("a share that ends leaves a linked subsystem's blocks in place", { skip, timeout: 120_000 }, async (t) => {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "part.pss"), subsystem);
  const group = {
    id: "inner",
    kind: "subsystem",
    nodes: [],
    pos: [320, 240],
    source: { name: "part", path: "part.pss" },
  };
  fs.writeFileSync(path.join(w.root, "flow.psf"), JSON.stringify({ ...seed, flow: { ...seed.flow, groups: [group] } }));
  const { end, host } = await together(w);
  await end("SIGTERM");
  await own(host);
  await handle(host, "inner").dblclick();
  await node(host, "inner/y").waitFor();
});
