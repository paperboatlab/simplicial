import assert from "node:assert/strict";
import { test } from "node:test";
import type { Page } from "playwright-core";
import { missing, waitFor } from "./harness.ts";
import { button, gate, node, pair, setValue, within } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

// Ctrl S in a live flow. Apart from liveFlow.test.ts, whose ports are all taken (harness.ts).

/** Holds this window's first live request of `which`, before it leaves or, with `answered`, once the server has
 *  answered it. */
async function holdLive(p: Page, which: "save" | "steps", answered = false) {
  const held = gate(),
    release = gate();
  let first = true;
  await p.route("**/__paperboat/hub/live?*", async (route) => {
    if (!first || route.request().postDataJSON()?.route !== which) return route.fallback();
    first = false;
    const response = answered ? await route.fetch() : undefined;
    held.resolve();
    await release.promise;
    await (response ? route.fulfill({ response }) : route.continue());
  });
  return { held: () => within(`the window's ${which}`, held.promise), release: release.resolve };
}

// The server writes each step as it comes: what another types while a Save is on its way is no failure of it
test("Ctrl S in a live flow says saved, also while another person types", { skip: missing }, async (t) => {
  const { a, b, at } = await pair(t);
  const saved = a.getByText("Saved same.psf", { exact: true });
  const failed = a.getByText("Can't save same.psf", { exact: true });
  const said = async () => {
    await saved.or(failed).first().waitFor();
    assert.equal(await failed.count(), 0);
    await saved.waitFor({ state: "hidden" });
  };
  await a.keyboard.press(shortcut("s"));
  await said();
  // the other person's words reach the server before the Save does, or after its answer has left
  for (const [answered, value] of [
    [false, "73"],
    [true, "74"],
  ] as const) {
    const save = await holdLive(a, "save", answered);
    await a.keyboard.press(shortcut("s"));
    await save.held();
    await setValue(b, "y", value);
    await waitFor("the other person's words in the file", () => at("y").params?.value === Number(value));
    save.release();
    await said();
    await node(a, "y").getByText(value, { exact: true }).waitFor();
  }
});

test("a live Save with words of one's own still on their way isn't called saved, and closing asks", {
  skip: missing,
}, async (t) => {
  const { a, at } = await pair(t);
  const save = await holdLive(a, "save", true);
  const steps = await holdLive(a, "steps");
  await a.keyboard.press(shortcut("s"));
  await save.held();
  await setValue(a, "y", "82");
  await steps.held();
  const answer = a.waitForResponse((r) => r.request().postDataJSON()?.route === "save");
  save.release();
  await answer;
  await a.waitForTimeout(300);
  assert.equal(await a.getByText("Saved same.psf", { exact: true }).count(), 0);
  assert.equal(await a.getByText("Can't save same.psf", { exact: true }).count(), 0);
  await button(a, "Live · saving").waitFor();
  assert.equal(at("y").params?.value, 34);
  await a.keyboard.press(shortcut("w"));
  await button(a, "Don't save").waitFor();
  await button(a, /^Cancel\b/).click();
  steps.release();
  await button(a, "Live · saved").waitFor();
  assert.equal(at("y").params?.value, 82);
});
