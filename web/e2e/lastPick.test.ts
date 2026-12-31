// The flow picked last is the one that opens: one picked before it, slow to come, doesn't take its place when it comes.
// Nor does it take the place of what New flow, Close file or another folder left there (paperboat-ui#1034).
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test, type TestContext } from "node:test";
import type { Page } from "playwright-core";
import { missing, removeTemp, tempDir, testEnv, waitFor } from "./harness.ts";
import { node, pairFlow, taken } from "./liveFixture.ts";
import { Services } from "./stationFixture.ts";

/** A window on a folder with cart.psf, open, and slow.psf. `slow()` picks slow.psf in Files and holds its read; what it
 *  returns lets it come, and waits until an open would have taken it. `pick`: a file picked in Files. */
async function window(t: TestContext) {
  const tmp = tempDir("last-pick");
  const work = path.join(tmp, "work");
  fs.mkdirSync(work);
  fs.writeFileSync(path.join(work, "cart.psf"), JSON.stringify(pairFlow));
  fs.writeFileSync(path.join(work, "slow.psf"), JSON.stringify(pairFlow));
  const sv = new Services();
  const env = testEnv(tmp);
  t.after(() => sv.end().then(() => removeTemp(tmp)));
  const [web, station] = [await sv.server(work, env), await sv.scratchpad(work, env)];
  const p = await (await sv.open(tmp)).newPage();
  p.setDefaultTimeout(12_000);
  const errors: string[] = [];
  p.on("pageerror", (e) => errors.push(e.message));
  t.after(() => assert.deepEqual(errors, []));
  await p.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${station}&open=:cart.psf`);
  await node(p, "x").waitFor();
  await taken(p);
  return { p, work, pick: (file: string) => pick(p, file), slow: () => slow(p) };
}

async function pick(p: Page, file: string) {
  if (!(await p.locator(".hub-fly").count())) await p.locator(".ws-well").click();
  await p.locator(`.hub-fly [role=treeitem][data-path="${file}"]`).click();
}

async function slow(p: Page) {
  let answer: () => void = () => {};
  let asked: () => void = () => {};
  const held = new Promise<void>((resolve) => (asked = resolve));
  await p.route(
    (u) => u.pathname === "/__paperboat/hub/file" && u.searchParams.get("path") === "slow.psf",
    async (route) => {
      await new Promise<void>((resolve) => {
        answer = resolve;
        asked();
      });
      await route.continue();
    },
    { times: 1 },
  );
  await pick(p, "slow.psf");
  await held;
  return async () => {
    const came = p.waitForResponse((r) => r.url().includes("path=slow.psf"));
    answer();
    await came;
    await p.waitForTimeout(1500); // an open has taken its flow well within this
  };
}

test("a flow that comes after another one was picked doesn't take its place", { skip: missing }, async (t) => {
  const w = await window(t);
  const come = await w.slow();
  // back on the flow that shows, which another program has written meanwhile: it is read again
  const theirs = { ...pairFlow.flow, nodes: [...pairFlow.flow.nodes, { id: "z", type: "constant", pos: [0, 440] }] };
  fs.writeFileSync(path.join(w.work, "cart.psf"), JSON.stringify({ ...pairFlow, flow: theirs }));
  await w.pick("cart.psf");
  await node(w.p, "z").waitFor();
  await come();
  assert.equal(await node(w.p, "z").count(), 1, "the flow picked last stays");
});

test("nor the place of a new flow, of a closed one, or of another folder's page", { skip: missing }, async (t) => {
  const { p, pick, slow } = await window(t);
  const file = async (item: RegExp) => {
    await p
      .locator(".menubar .menu-title")
      .filter({ hasText: /^File$/ })
      .click();
    await p.getByRole("menuitem", { name: item }).click();
  };
  const sum = () => p.locator(".pg-flow .sum").textContent();

  let come = await slow();
  await file(/^New flow/);
  await waitFor("the new flow", async () => !!(await sum())?.startsWith("untitled"));
  await come();
  assert.match((await sum()) ?? "", /^untitled/, "the new flow stays");

  await pick("cart.psf");
  await node(p, "x").waitFor();
  come = await slow();
  await file(/^Close file/);
  await p.locator(".pg-flow").waitFor({ state: "hidden" });
  await come();
  assert.equal(await p.locator(".pg-flow").isVisible(), false, "the closed flow's page stays");

  await pick("cart.psf");
  await node(p, "x").waitFor();
  come = await slow();
  await file(/^Close folder/);
  await p.locator(".pg-flow").waitFor({ state: "hidden" });
  await come();
  assert.equal(await p.locator(".pg-flow").isVisible(), false, "no flow of the closed folder opens");
});
