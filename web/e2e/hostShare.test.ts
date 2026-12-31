// The host's own window beside a real `paperboat share` of its hub, as the share starts and while it runs: the
// window's live flow and presence are the share's, so there is one live copy of the file. How a share ends is in
// hostShareEnd.test.ts, what guests do in guestShare.test.ts; the set-up is shareFixture.ts.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { Locator, Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import { waitFor } from "./harness.ts";
import { button, live, node, setValue } from "./liveFixture.ts";
import { addBlock, blocks, holding, inFile, lab, renameFlow, seed, shows, skip, typing } from "./shareFixture.ts";
import { shortcut } from "./shortcuts.ts";

test("a share that starts over an unsaved change asks the host to save, and then they are in its flow", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  await setValue(host, "a", "101");
  await host.locator(".pg-flow .dirty").waitFor();
  await w.share();
  await host.waitForTimeout(3000); // the window looks for a share every second
  await button(host, "Edit live").click();
  await host.getByText("Save this flow and stop any run before joining.").waitFor();
  await shows(host, "a", 101);
  assert.equal(w.values().a, 1, "nothing was written without Save");
  await host.keyboard.press("Escape");
  await host.keyboard.press(shortcut("s"));
  await live(host, 1);
  await inFile(() => w.values(), { a: 101, b: 2, c: 3 });
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  for (const p of [ada, bo]) {
    await live(p, 3);
    await shows(p, "a", 101);
  }
  await setValue(ada, "b", "202");
  await setValue(bo, "c", "303");
  await shows(host, "b", 202);
  await shows(host, "c", 303);
  await shows(host, "a", 101);
  await inFile(() => w.values(), { a: 101, b: 202, c: 303 });
});

test("a share that starts while the host types in their own live flow takes them in, with every word", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  await button(host, "Edit live").click();
  await live(host, 1);
  await setValue(host, "a", "101");
  await addBlock(host);
  const enter = await typing(host, "b", "102");
  await w.share();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await live(ada, 3); // the host's window is in the share's flow
  await live(bo, 3);
  await enter();
  for (const p of [ada, bo]) {
    await shows(p, "a", 101);
    await shows(p, "b", 102);
    await waitFor("the host's block in the guest's window", async () => (await blocks(p).count()) === 5);
  }
  await setValue(ada, "c", "203");
  await shows(host, "c", 203);
  await shows(bo, "c", 203);
  await inFile(() => w.values(), { a: 101, b: 102, c: 203 });
  assert.equal(w.disk().flow.nodes.length, 5);
});

test("a share that starts while the host types in a window that isn't live yet keeps the word", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  const enter = await typing(host, "b", "102");
  await w.share();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await live(ada, 3);
  await live(bo, 3);
  await enter();
  for (const p of [host, ada, bo]) await shows(p, "b", 102);
  await inFile(() => w.values(), { a: 1, b: 102, c: 3 });
});

// The host's window joins a share by itself, and the join locks the canvas until it has the flow: a value being typed
// keeps its place, and the keys pressed meanwhile go into its field once the flow is joined.
/** A host window that isn't live, `keys` typed over what `field` had, and a share begun under them: the field is locked,
 *  and the window's join waits for `release()`. (A field that takes each key at once has none before the share: its
 *  first key makes the flow unsaved, and the window waits for a Save.) */
async function typedAsShareStarts(w: Awaited<ReturnType<typeof lab>>, host: Page, field: Locator, keys: string) {
  await field.click();
  await host.keyboard.press(shortcut("a"));
  await host.keyboard.type(keys);
  const release = await holding(host, (route) => route === "join");
  await w.share();
  await waitFor("the field locked", () => field.evaluate((f) => f.matches(":disabled, :read-only, [inert] *")));
  return release;
}
/** `field` has the cursor again, and `value` in it. */
const typedInto = (field: Locator, value: string) =>
  waitFor(`the field to hold "${value}"`, async () => {
    assert.equal(await field.inputValue(), value);
    assert.ok(await field.evaluate((f) => f === document.activeElement));
    return true;
  });
/** The seeded flow with `more` in it, before a window opens it. */
function withFlow(root: string, more: Partial<StationFlow["flow"]>, variables?: StationFlow["variables"]) {
  const flow = { ...seed.flow, ...more };
  fs.writeFileSync(path.join(root, "flow.psf"), JSON.stringify({ ...seed, flow, ...(variables && { variables }) }));
}
/** The value of block c, open on the host's canvas. */
async function valueOfC(host: Page) {
  await node(host, "c").locator(".plate").dblclick();
  return node(host, "c").locator('[aria-label="value"]');
}

for (const [how, key] of [
  ["taken with Enter", "Enter"],
  ["taken as the field is left", "Tab"],
] as const)
  test(`a share that starts between the keys of a value loses none of them: ${how}`, {
    skip,
    timeout: 120_000,
  }, async (t) => {
    const w = await lab(t);
    const host = await w.host();
    const field = await valueOfC(host);
    const release = await typedAsShareStarts(w, host, field, "4");
    await host.keyboard.type("5");
    release();
    await typedInto(field, "45");
    await host.keyboard.type("6");
    await host.keyboard.press(key);
    await inFile(() => w.values(), { a: 1, b: 2, c: 456 });
    await shows(host, "c", 456);
  });

test("a share that starts over a value typed and not entered takes it, and the field stays in the hand", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  const field = await valueOfC(host);
  const release = await typedAsShareStarts(w, host, field, "456");
  release();
  await inFile(() => w.values(), { a: 1, b: 2, c: 456 });
  await typedInto(field, "456");
});

test("a share that starts over a frame's name in the hand takes the keys pressed while it joins", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  withFlow(w.root, { groups: [{ id: "f", kind: "visual", label: "Old", nodes: ["a"] }] });
  const host = await w.host();
  const field = host.getByRole("textbox", { name: "Frame name" });
  const release = await typedAsShareStarts(w, host, field, "");
  await host.keyboard.type("Ra");
  release();
  await typedInto(field, "Ra");
  await host.keyboard.type("mps");
  await host.keyboard.press("Tab");
  await waitFor("the name in the file", () => w.disk().flow.groups?.[0]?.label === "Ramps");
});

test("a share that starts between the keys of a variable's name loses none of them", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  withFlow(w.root, {}, [{ name: "k", type: "number", value: 1 }]);
  const host = await w.host();
  await host.locator(".var-row-head").first().click();
  const field = host.locator(".vedit input").first();
  const release = await typedAsShareStarts(w, host, field, "ga");
  await host.keyboard.type("i");
  release();
  await typedInto(field, "gai");
  await host.keyboard.type("n");
  await host.keyboard.press("Enter");
  await waitFor("the name in the file", () => w.disk().variables?.[0]?.name === "gain");
});

test("a share that starts over a note in the hand leaves it open", { skip, timeout: 120_000 }, async (t) => {
  const w = await lab(t);
  withFlow(w.root, {
    nodes: [...seed.flow.nodes, { id: "n", type: "comment", params: { text: "Old" }, pos: [320, 240] }],
  });
  const host = await w.host();
  await node(host, "n").dblclick();
  const field = host.getByRole("textbox", { name: "Text of the note" });
  const release = await typedAsShareStarts(w, host, field, "");
  release();
  await live(host, 1);
  await typedInto(field, "Old");
  await host.keyboard.type("New");
  await waitFor("the note in the file", () => w.disk().flow.nodes.find((n) => n.id === "n")?.params?.text === "New");
});

test("a share that starts while the host types, and refuses their window, holds no key back", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  const field = await valueOfC(host);
  await host.route("**/__paperboat/hub/live*", (route) =>
    route.request().postDataJSON().route === "join"
      ? route.fulfill({ status: 422, json: { why: "Not this file." } })
      : route.continue(),
  );
  await field.click();
  await host.keyboard.type("4");
  await w.share();
  await button(host, "Live conflict").waitFor();
  // Escape closes the block's card: a window that still held the keys would keep it too. They are let go two frames
  // after the refusal shows, so press until it closes, within less than the hold lasts.
  await waitFor(
    "Escape to close the card",
    async () => {
      await host.keyboard.press("Escape");
      return (await field.count()) === 0;
    },
    5000,
  );
});

test("a share that starts during the host's run leaves it going, and the window joins when it has ended", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  fs.writeFileSync(path.join(w.root, "flow.psf"), JSON.stringify({ ...w.disk(), run: { duration: 15, speed: 1 } }));
  const host = await w.host();
  await button(host, "Edit live").click();
  await live(host, 1);
  await host.locator('.run-player button[aria-label="Run"]:enabled').waitFor();
  await host.keyboard.press(shortcut("r"));
  await host.locator(".run-status.status-running").waitFor();
  await w.share();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await button(host, "Edit live").click();
  await host.getByText("Save this flow and stop any run before joining.").waitFor();
  await host.keyboard.press("Escape");
  await host.locator(".run-status.status-running").waitFor();
  await host.locator(".run-status.status-done").waitFor({ timeout: 30_000 });
  await live(host, 3);
  await setValue(ada, "b", "202");
  await shows(host, "b", 202);
  await shows(bo, "b", 202);
});

test("a host who opens the app once the share runs is in its flow, with what the guests did", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await live(ada, 2);
  await live(bo, 2);
  await setValue(ada, "b", "202");
  await setValue(bo, "c", "303");
  await inFile(() => w.values(), { a: 1, b: 202, c: 303 });
  const host = await w.host();
  await live(host, 3);
  await shows(host, "b", 202);
  await shows(host, "c", 303);
  await setValue(host, "a", "101");
  await shows(ada, "a", 101);
  await shows(bo, "a", 101);
  await inFile(() => w.values(), { a: 101, b: 202, c: 303 });
});

// Until the host joins by their link, the share calls their window "Host"; from then on it is the person the link made.
test("the host's window stays in its flow when they join by their link, and writes with every word", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const link = await w.hostLink();
  await w.share();
  const host = await w.host();
  await live(host, 1);
  const enter = await typing(host, "b", "102");
  const answers: number[] = [];
  host.on("response", (r) => {
    if (r.url().includes("/__paperboat/hub/live")) answers.push(r.status());
  });
  await w.join(link, "Ada");
  // the window says it is here every few seconds: two of those come after the join
  answers.length = 0;
  await waitFor("the window's next requests", () => answers.length >= 2);
  assert.deepEqual([...new Set(answers)], [200]);
  await enter();
  await setValue(host, "a", "101");
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values(), { a: 101, b: 102, c: 3 });
  await live(host, 1);
});

test("a value half typed as another app renames the flow is kept, and Save writes it into the renamed flow", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  const host = await w.host();
  const field = await valueOfC(host);
  await field.click();
  await host.keyboard.press(shortcut("a"));
  await host.keyboard.type("45");
  renameFlow(w.root, "renamed.psf");
  await waitFor("the new name", async () => (await host.title()).includes("renamed"));
  await host.keyboard.type("6");
  await host.keyboard.press("Enter");
  await host.locator(".pg-flow .dirty").waitFor();
  await host.keyboard.press(shortcut("s"));
  await inFile(() => w.values("renamed.psf"), { a: 1, b: 2, c: 456 });
  assert.ok(!fs.existsSync(path.join(w.root, "flow.psf")), "the old name isn't made anew");
});

test("without --run-code the host still runs the shared flow, on their own station", {
  skip,
  timeout: 120_000,
}, async (t) => {
  const w = await lab(t);
  await w.share();
  const host = await w.host();
  const [ada, bo] = [await w.guest("Ada"), await w.guest("Bo")];
  await Promise.all([host, ada, bo].map((p) => live(p, 3)));
  await setValue(ada, "a", "202");
  await setValue(bo, "b", "303");
  await shows(host, "a", 202);
  await shows(host, "b", 303);
  await host.locator('.run-player button[aria-label="Run"]:enabled').waitFor();
  await host.keyboard.press(shortcut("r"));
  await host.locator(".run-status.status-done").waitFor();
  await shows(host, "d", 202);
});
