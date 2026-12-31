// The flow picked last is the one that opens: one picked before it, slow to come, doesn't take its place when it comes.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, removeTemp, tempDir, testEnv } from "./harness.ts";
import { node, pairFlow, taken } from "./liveFixture.ts";
import { Services } from "./stationFixture.ts";

test("a flow that comes after another one was picked doesn't take its place", { skip: missing }, async (t) => {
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
  );
  const pick = async (file: string) => {
    if (!(await p.locator(".hub-fly").count())) await p.locator(".ws-well").click();
    await p.locator(`.hub-fly [role=treeitem][data-path="${file}"]`).click();
  };
  await pick("slow.psf");
  await held;
  // back on the flow that shows, which another program has written meanwhile: it is read again
  const theirs = { ...pairFlow.flow, nodes: [...pairFlow.flow.nodes, { id: "z", type: "constant", pos: [0, 440] }] };
  fs.writeFileSync(path.join(work, "cart.psf"), JSON.stringify({ ...pairFlow, flow: theirs }));
  await pick("cart.psf");
  await node(p, "z").waitFor();

  const came = p.waitForResponse((r) => r.url().includes("path=slow.psf"));
  answer();
  await came;
  await p.waitForTimeout(1500); // an open has taken its flow well within this
  assert.equal(await node(p, "z").count(), 1, "the flow picked last stays");
});
