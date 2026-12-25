// Save writes over the flow its window opened, and over no other: what another program wrote into the file since then
// stays, and the window says so, in a folder that is no hub as in one that is.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test, type TestContext } from "node:test";
import type { Page } from "playwright-core";
import { missing, removeTemp, tempDir, testEnv, waitFor } from "./harness.ts";
import { button, fileReply, move, node, pairFlow, taken } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";
import { Services } from "./stationFixture.ts";

/** What another program makes of `pairFlow`. */
const theirs = JSON.stringify({ ...pairFlow, variables: [{ name: "theirs", value: 1, type: "number" }] });

async function folder(t: TestContext) {
  const tmp = tempDir("on-disk");
  const work = path.join(tmp, "work"),
    file = path.join(work, "cart.psf");
  fs.mkdirSync(work);
  fs.writeFileSync(file, JSON.stringify(pairFlow));
  const sv = new Services();
  const env = testEnv(tmp);
  t.after(() => sv.end().then(() => removeTemp(tmp)));
  const [web, station] = [await sv.server(work, env), await sv.scratchpad(work, env)];
  const p = await (await sv.open(tmp)).newPage();
  p.setDefaultTimeout(12_000);
  const errors: string[] = [];
  p.on("pageerror", (e) => errors.push(e.message));
  t.after(() => assert.deepEqual(errors, []));
  const at = `http://127.0.0.1:${web}/`;
  return { p, work, file, at, on: `${at}?station=ws://localhost:${station}&open=` };
}

/** Ctrl S, and how the server answers it. */
async function saves(p: Page) {
  const reply = fileReply(p);
  await p.keyboard.press(shortcut("s"));
  return (await reply).status();
}

/** Save is refused, and says why in words for a person; the file is as the other program wrote it. */
async function refused(p: Page, file: string) {
  assert.equal(await saves(p), 409);
  const said = p.locator(".toast").filter({ hasText: `Can't save ${path.basename(file)}` });
  await said.getByText("This flow changed on disk. Save a copy or reopen it.", { exact: true }).waitFor();
  assert.equal(fs.readFileSync(file, "utf8"), theirs);
}

for (const [place, alone] of [
  ["in a folder", false],
  ["opened alone, by its whole path", true],
] as const)
  test(`a flow ${place} that another program changed is not saved over`, { skip: missing }, async (t) => {
    const { p, file, on } = await folder(t);
    await p.goto(`${on}:${alone ? encodeURIComponent(file) : "cart.psf"}`);
    await node(p, "x").waitFor();
    await taken(p);

    // its own saves are no other program's
    for (const dx of [40, 60]) {
      await move(p, "x", dx);
      assert.equal(await saves(p), 200);
      await p.locator(".pg-flow .dirty").waitFor({ state: "hidden" });
    }

    await move(p, "x", 50);
    fs.writeFileSync(file, theirs);
    await refused(p, file);
    assert.equal(await p.locator(".pg-flow .dirty").count(), 1, "the change is still here, and still unsaved");

    // opened again it shows what is there now, and is saved over that
    await p.locator(".ws-well").click();
    await p.locator(".hub-fly .file-row").filter({ hasText: "cart.psf" }).click();
    await button(p, "Don't save").click();
    await p.locator(".var-row-head").getByText("theirs", { exact: true }).waitFor();
    await taken(p);
    await move(p, "x", 50);
    assert.equal(await saves(p), 200);
    await waitFor("both changes", () => {
      const now = JSON.parse(fs.readFileSync(file, "utf8"));
      return now.variables[0].name === "theirs" && now.flow.nodes[0].pos[0] !== pairFlow.flow.nodes[0].pos![0];
    });
  });

test("nor is one in a window without its station", { skip: missing }, async (t) => {
  const { p, file, at } = await folder(t);
  fs.writeFileSync(file, JSON.stringify({ ...pairFlow, station: { name: "cart-pole" } }));
  await p.goto(`${at}?open=:cart.psf`);
  await button(p, "Open without a station").click();
  await node(p, "x").waitFor();
  fs.writeFileSync(file, theirs);
  await refused(p, file);
});
