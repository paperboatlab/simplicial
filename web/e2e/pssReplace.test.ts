// Save as .pss over a file that is there: asked before it is replaced, in a hub, a folder and a shared hub.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test, type TestContext } from "node:test";
import type { Page } from "playwright-core";
import { missing, removeTemp, tempDir } from "./harness.ts";
import { hubCli, Services } from "./stationFixture.ts";

const HUB = { id: "furuta", name: "Furuta Lab" };
const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: {
    nodes: [
      { id: "sine", type: "sine", pos: [0, 40] },
      { id: "in1", type: "inport", pos: [200, 40] },
      { id: "gain1", type: "gain", params: { k: 2 }, pos: [300, 40] },
      { id: "out1", type: "outport", pos: [420, 40] },
      { id: "scope", type: "scope", pos: [640, 40] },
    ],
    edges: [
      { from: ["sine", "y"], to: ["in1", "outer"] },
      { from: ["in1", "y"], to: ["gain1", "u"] },
      { from: ["gain1", "y"], to: ["out1", "u"] },
      { from: ["out1", "outer"], to: ["scope", "a"] },
    ],
    groups: [{ id: "ctl", kind: "subsystem", label: "Controller", nodes: ["in1", "gain1", "out1"], pos: [180, 0] }],
  },
  run: { duration: 0.1 },
};
/** Somebody else's subsystem, under the name Save as .pss suggests for the flow's group. */
const THEIRS = JSON.stringify({
  paperboat: 1,
  kind: "subsystem",
  name: "controller",
  toolkits: {},
  flow: { nodes: [{ id: "in1", type: "inport", pos: [0, 0] }], edges: [] },
});

/** A window on ctl.psf in the folder or hub; `shared`: a guest's, of a shared hub (its station's socket passed on, as
 *  Paperboat's gateway does). */
async function window(t: TestContext, where: "folder" | "hub" | "shared") {
  const tmp = tempDir(`pss-${where}`);
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(path.join(folder, "ctl.psf"), JSON.stringify(FLOW));
  fs.writeFileSync(path.join(folder, "controller.pss"), THEIRS);
  if (where !== "folder") {
    // a guest writes only where the hub says which packages are its own: none here
    fs.mkdirSync(path.join(folder, ".paperboat"));
    fs.writeFileSync(path.join(folder, ".paperboat/hub.toml"), `schema = 3\nid = "${HUB.id}"\nname = "${HUB.name}"\n`);
  }
  const sv = new Services();
  const token = "x".repeat(48);
  const env = sv.env(
    tmp,
    hubCli(tmp, where === "folder" ? [] : [{ ...HUB, path: folder }]),
    where === "shared" ? { PAPERBOAT_GATEWAY_TOKEN: token } : {},
  );
  t.after(() => sv.end(undefined, env, tmp).then(() => removeTemp(tmp)));
  const station = await sv.scratchpad(folder, env);
  const web = await sv.server(folder, env);
  const context = await sv.open(tmp, {
    viewport: { width: 1440, height: 900 },
    ...(where === "shared" && {
      extraHTTPHeaders: {
        "X-Paperboat-Gateway": token,
        "X-Paperboat-Hub-Id": HUB.id,
        "X-Paperboat-Hub-Name": HUB.name,
        "X-Paperboat-Session-Id": "synthetic-session",
        "X-Paperboat-Person-Id": "synthetic-person",
        "X-Paperboat-Person-Name": "Mira",
        "X-Paperboat-Station": String(station),
      },
    }),
  });
  context.setDefaultTimeout(15_000);
  const p = await context.newPage();
  const errors: string[] = [];
  p.on("pageerror", (e) => errors.push(e.message));
  t.after(() => assert.deepEqual(errors, []));
  if (where === "shared")
    await p.routeWebSocket("**/ws/station/*", (page) => {
      const engine = new WebSocket(`ws://localhost:${station}`);
      const early: string[] = [];
      page.onMessage((m) =>
        engine.readyState === WebSocket.OPEN ? engine.send(String(m)) : void early.push(String(m)),
      );
      engine.onopen = () => early.forEach((m) => engine.send(m));
      engine.onmessage = (e) => page.send(e.data as string);
      engine.onclose = () => void page.close();
      page.onClose(() => engine.close());
    });
  const at = `http://127.0.0.1:${web}/?open=${where === "folder" ? "" : HUB.id}:ctl.psf`;
  await p.goto(where === "shared" ? at : `${at}&station=ws://localhost:${station}`);
  await group(p).waitFor();
  if (where === "shared") await p.getByText("Live · saved", { exact: true }).waitFor(); // a guest joins as it opens
  await p.locator(".pg-flow [data-taken]").waitFor();
  return { p, folder };
}
const group = (p: Page) => p.locator('.react-flow__node[data-id="ctl"]');

for (const where of ["folder", "hub", "shared"] as const)
  test(`Save as .pss over a file that is there asks before it replaces it (${where})`, {
    skip: missing,
    timeout: 120_000,
  }, async (t) => {
    const { p, folder } = await window(t, where);
    const file = path.join(folder, "controller.pss");
    const now = () => fs.readFileSync(file, "utf8");
    const params = p.getByRole("dialog", { name: "Parameters of Controller" });
    const asked = p.getByRole("dialog", { name: "Replace the file?" });
    await group(p).getByRole("button", { name: "params" }).click();
    await params.getByRole("button", { name: "Save as .pss" }).click();
    await asked.getByText("controller.pss is already in this folder or hub.").waitFor();
    assert.equal(now(), THEIRS, "nothing is written before the answer");

    // Cancel: the file as it was, the group not linked to it, the dialog still there for another name
    await asked.getByRole("button", { name: "Cancel" }).click();
    await asked.waitFor({ state: "detached" });
    assert.equal(now(), THEIRS);
    assert.equal(await group(p).getByRole("button", { name: "unlink" }).count(), 0);

    await params.getByRole("button", { name: "Save as .pss" }).click();
    await asked.getByRole("button", { name: "Replace" }).click();
    await params.waitFor({ state: "detached" });
    await group(p).getByRole("button", { name: "unlink" }).waitFor();
    const saved = JSON.parse(now()) as { flow: { nodes: { id: string }[] } };
    assert.deepEqual(
      saved.flow.nodes.map((n) => n.id),
      ["in1", "gain1", "out1"],
    );
  });
