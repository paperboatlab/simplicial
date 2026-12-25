// End to end: a window that opened one flow without its station takes the next one to that one's own.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing } from "./harness.ts";
import { button, node, pairFlow, run, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

test("a flow opened after one without its station has its own station", { skip: missing }, async (t) => {
  const { a, base, folder, errors } = await windows(t, pairFlow);
  const lost = { ...pairFlow, station: { name: "cart-pole" } };
  fs.writeFileSync(path.join(folder, "lost.psf"), JSON.stringify(lost));
  const pick = async (name: string) => {
    await a.keyboard.press(shortcut("o"));
    await a.locator(".open-file .file-row").filter({ hasText: name }).click();
    await a.locator(".open-file").getByRole("button", { name: "Open", exact: true }).click();
  };
  const missingBlocks = a.locator(".pg-flow .missing");
  await a.goto(`${base}/?open=one:lost.psf`);
  await button(a, "Open without a station").click();
  await node(a, "x").waitFor();
  assert.ok(await missingBlocks.count());

  // one on a station that is there: its blocks are known, and it runs
  await pick("same.psf");
  await node(a, "x").waitFor();
  await taken(a);
  assert.equal(await missingBlocks.count(), 0);
  await run(a);
  await a.locator(".display output").getByText("12", { exact: true }).waitFor();

  // one whose station can't be found is said again, not opened without a word
  await a.keyboard.press("Alt+2");
  await pick("lost.psf");
  await button(a, "Open without a station").click();
  await node(a, "x").waitFor();
  await pick("lost.psf");
  await button(a, "Open without a station").waitFor();
  assert.deepEqual(errors, []);
});
