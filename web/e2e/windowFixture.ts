// What the tests of Simplicial's windows stand on (windowClose.test.ts, windowSwitch.test.ts): a window on a folder that
// is a station, with that station and the window's scratchpad running, and what tells whether they still do.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { missing, removeTemp, running, sleep, tempDir } from "./harness.ts";
import { hubCli, listening, Services, stationFolder } from "./stationFixture.ts";

export const skip = missing || (!process.env.PAPERBOATD && "no paperboatd (scripts/build_pbr_service.sh)");

/** A window on a folder that is a station, with the station started by its person; `env` as `paperboat app open` has it
 *  for a server it starts for a window. `cli`: more that the stand-in CLI answers; `seconds`: how long loop.psf runs. */
export async function opened(tag: string, cli = "", seconds = 120) {
  const tmp = tempDir(tag);
  const sv = new Services();
  const dir = path.join(tmp, "scratchpad");
  stationFolder(dir);
  // another app's file, to switch the window to it, and a flow that runs for a while; as old as the station's own files
  const flow = {
    paperboat: 1,
    station: { name: "scratchpad" },
    flow: {
      nodes: [
        { id: "c1", type: "constant", params: {}, pos: [0, 0] },
        { id: "d1", type: "display", params: {}, pos: [200, 0] },
      ],
      edges: [{ from: ["c1", "y"], to: ["d1", "in"] }],
    },
    run: { duration: seconds, speed: 1 },
  };
  for (const [name, text] of [
    ["step.md", "# Step\n"],
    ["loop.psf", JSON.stringify(flow)],
  ] as const) {
    fs.writeFileSync(path.join(dir, name), text);
    fs.utimesSync(path.join(dir, name), 0, 0);
  }
  const env = sv.env(tmp, hubCli(tmp, [], cli), {
    PAPERBOAT_SESSION: `e2e-${tag}-${process.pid}`,
    PAPERBOAT_SESSION_WINDOW: "1",
    PAPERBOAT_NO_SCRATCHPAD: undefined, // the window's own scratchpad is one of the things that end
  });
  const web = await sv.server(dir, env);
  const context = await sv.open(tmp);
  const page = await context.newPage();
  await page.goto(`http://127.0.0.1:${web}/`);
  const note = page.locator(".toast").filter({ hasText: "scratchpad waits for you to start it" });
  await note.getByRole("button", { name: "Start station" }).click();
  await page.getByRole("region", { name: /the station$/ }).waitFor({ timeout: 60_000 });
  await page.waitForURL((u) => u.searchParams.has("station")); // the address takes it a moment later
  const at = new URL(new URL(page.url()).searchParams.get("station")!).port;
  const stations = async () => (await running(env)).map((s) => s.port);
  const ports = await stations();
  assert.ok(ports.includes(Number(at)), "the folder's station is listed");
  assert.equal(ports.length, 2, "and the window's scratchpad");
  const up = async () => (await Promise.all([web, ...ports].map(listening))).filter(Boolean).length;
  const gone = async (seconds = 30) => {
    for (const end = Date.now() + seconds * 1000; (await up()) > 0; await sleep(500))
      assert.ok(Date.now() < end, `${await up()} of the server and its stations still run after ${seconds} s`);
    assert.deepEqual(await stations(), []);
    assert.deepEqual(await running(env, "session.list"), []);
  };
  const end = async () => {
    await sv.end(undefined, env, tmp);
    removeTemp(tmp);
  };
  return { tmp, sv, context, page, web, ports, up, gone, end };
}
