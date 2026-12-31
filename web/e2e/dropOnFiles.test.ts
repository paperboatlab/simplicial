// End to end: files and folders dropped from outside onto Files are copied into the folder under the pointer (the kit's
// `drops`, drop_routes.cpp). In a folder: files and a folder of a hundred, one larger than a part, a name that is there
// gets the next one, Undo takes them away; what the route refuses. In a shared hub: a guest's drop is everyone's. The
// real engine and page, the drag the browser's own with files of this computer (DevTools' Input.dispatchDragEvent).
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test, type TestContext } from "node:test";
import type { Page } from "playwright-core";
import { missing, removeTemp, tempDir, waitFor } from "./harness.ts";
import { taken } from "./liveFixture.ts";
import { hubCli, Services } from "./stationFixture.ts";

const HUB = { id: "furuta", name: "Furuta Lab" };
const TOKEN = "x".repeat(48);
const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  run: { duration: 0.1, speed: 1 },
  flow: { nodes: [{ id: "torque", type: "constant", params: { value: 7 }, pos: [0, 0] }], edges: [] },
};

const row = (p: Page, at: string) => p.locator(`.hub-fly [role=treeitem][data-path="${at}"]`);
const note = (p: Page, words: string | RegExp) => p.locator(".toast").filter({ hasText: words });
async function files(p: Page) {
  if (!(await p.locator(".hub-fly").count())) await p.locator(".ws-well").click();
  await row(p, "swing").waitFor();
}
/** The files `from` this computer, let go over the row `on`. */
async function drop(p: Page, from: string[], on: string) {
  const box = (await row(p, on).boundingBox())!;
  const where = { x: box.x + 40, y: box.y + box.height / 2 };
  const data = { items: [], files: from, dragOperationsMask: 1 };
  const cdp = await p.context().newCDPSession(p);
  for (const type of ["dragEnter", "dragOver", "drop"] as const)
    await cdp.send("Input.dispatchDragEvent", { type, ...where, data });
  await cdp.detach();
}

/** A folder or hub "Furuta Lab", a station and page servers on it, and what is outside it to drop. */
async function lab(t: TestContext, kind: "folder" | "hub") {
  const tmp = tempDir(`drop-${kind}`);
  const root = path.join(tmp, "Furuta Lab");
  const outside = path.join(tmp, "outside");
  fs.mkdirSync(path.join(root, "swing"), { recursive: true });
  fs.writeFileSync(path.join(root, "swing/up.psf"), JSON.stringify(FLOW));
  fs.writeFileSync(path.join(root, "swing/log.csv"), "the one there");
  if (kind === "hub") {
    fs.mkdirSync(path.join(root, ".paperboat"));
    fs.writeFileSync(path.join(root, ".paperboat/hub.toml"), `schema = 3\nid = "${HUB.id}"\nname = "${HUB.name}"\n`);
  }
  const made = (name: string, bytes: string | Uint8Array) => {
    const at = path.join(outside, name);
    fs.mkdirSync(path.dirname(at), { recursive: true });
    fs.writeFileSync(at, bytes);
    return at;
  };
  const sv = new Services();
  const env = sv.env(tmp, hubCli(tmp, kind === "hub" ? [{ ...HUB, path: root }] : []));
  t.after(() => sv.end(undefined, env, tmp).then(() => removeTemp(tmp)));
  const station = await sv.scratchpad(root, env);
  const errors: string[] = [];
  t.after(() => assert.deepEqual(errors, []));
  const window = async (url: string, headers?: Record<string, string>, ready = ".pg-flow .sum") => {
    const context = await sv.open(tmp, { viewport: { width: 1440, height: 900 }, extraHTTPHeaders: headers });
    context.setDefaultTimeout(30_000);
    const p = await context.newPage();
    p.on("pageerror", (e) => errors.push(e.message));
    await p.goto(url);
    await p.locator(ready).first().waitFor({ state: "attached" });
    return p;
  };
  const own = await sv.server(root, env);
  const shared = kind === "hub" ? await sv.server(root, { ...env, PAPERBOAT_GATEWAY_TOKEN: TOKEN }) : 0;
  const open = `open=${kind === "hub" ? HUB.id : ""}:`;
  return {
    root,
    made,
    outside,
    own,
    at: (name: string) => path.join(root, name),
    async host() {
      const p = await window(`http://127.0.0.1:${own}/?${open}swing/up.psf&station=ws://localhost:${station}`);
      await taken(p);
      return p;
    },
    // no station for the guest's page: its Files is the hub's all the same
    guest: (name: string) =>
      window(
        `http://127.0.0.1:${shared}/?${open}swing/up.psf&nostation=1`,
        {
          "X-Paperboat-Gateway": TOKEN,
          "X-Paperboat-Hub-Id": HUB.id,
          "X-Paperboat-Hub-Name": HUB.name,
          "X-Paperboat-Session-Id": `session-${name}`,
          "X-Paperboat-Person-Id": `person-${name}`,
          "X-Paperboat-Person-Name": name,
          "X-Paperboat-Station": String(station),
        },
        ".ws-well",
      ),
  };
}

test("files and a folder dropped on a folder are copied in, never over one that is there, and Undo takes them away", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { host, made, outside, at, root, own } = await lab(t, "folder");
  // larger than two parts, each byte told by where it is
  const big = Uint8Array.from({ length: 5 * 1024 * 1024 + 123 }, (_, i) => (i * 7 + (i >> 16)) & 255);
  const p = await host();
  await files(p);
  await drop(p, [made("motor.stl", big), made("log.csv", "the one dropped"), made("empty.txt", "")], "swing");
  await note(p, "3 files added to swing").waitFor();
  assert.ok(fs.readFileSync(at("swing/motor.stl")).equals(Buffer.from(big)), "the parts are one file, in order");
  assert.equal(fs.readFileSync(at("swing/log 2.csv"), "utf8"), "the one dropped");
  assert.equal(fs.readFileSync(at("swing/log.csv"), "utf8"), "the one there");
  assert.equal(fs.statSync(at("swing/empty.txt")).size, 0);
  await row(p, "swing/motor.stl").and(p.locator("[aria-selected=true]")).waitFor();
  await note(p, "3 files added").getByRole("button", { name: "Undo" }).click();
  await row(p, "swing/motor.stl").waitFor({ state: "detached" });
  await waitFor("all three gone", () => !fs.existsSync(at("swing/log 2.csv")) && !fs.existsSync(at("swing/empty.txt")));

  for (let i = 0; i < 100; i++) made(`parts/part-${i}.stl`, `${i}`);
  made("parts/drawings/base.png", "png");
  made("parts/.gitignore", "*.tmp"); // the tree leaves it out, the folder keeps it
  await drop(p, [path.join(outside, "parts")], "swing");
  await note(p, "parts added to swing").waitFor({ timeout: 60_000 });
  assert.equal(fs.readdirSync(at("swing/parts")).length, 102);
  assert.equal(fs.readFileSync(at("swing/parts/.gitignore"), "utf8"), "*.tmp");
  assert.equal(fs.readFileSync(at("swing/parts/drawings/base.png"), "utf8"), "png");
  assert.deepEqual(
    fs.readdirSync(at("swing")).filter((n) => n.startsWith(".")),
    [],
    "no half is left",
  );

  // what the route takes from nobody
  const add = (query: string, headers: Record<string, string> = { "X-Paperboat-Page": "1" }) =>
    fetch(`http://127.0.0.1:${own}/__paperboat/hub/add?folder=${encodeURIComponent(root)}&${query}`, {
      method: "POST",
      headers,
      body: "x",
    }).then((r) => r.status);
  const one = "id=0123456789abcdef&at=0&size=1";
  assert.equal(await add(`path=a.txt&${one}`, {}), 405, "not from the page");
  for (const bad of [".git/config", "a/.GIT/hooks/x", ".paperboat/x", "../out.txt", "a%0Ab", "a//b"])
    assert.equal(await add(`path=${bad}&${one}`), 400, bad);
  assert.equal(await add(`path=swing/log.csv&${one}`), 412, "a name that is there");
  assert.equal(await add("path=swing&dir=1"), 412);
  assert.equal(await add("path=big.bin&id=0123456789abcdef&at=0&size=3000000000"), 413);
  fs.symlinkSync(outside, at("out"));
  assert.equal(await add(`path=out/x.txt&${one}`), 403, "a link out");
  assert.ok(!fs.existsSync(path.join(outside, "x.txt")));
  // a second part with no first
  assert.equal(await add("path=b.txt&id=fedcba9876543210&at=1&size=2"), 409);
  assert.ok(!fs.existsSync(at("b.txt")));
  // stopped: the half goes
  assert.equal(await add("path=c.txt&id=0123456789abcdef&at=0&size=2"), 200);
  assert.ok(fs.existsSync(at(".pb-drop-0123456789abcdef.part")));
  assert.equal(await add("path=c.txt&id=0123456789abcdef&stop=1"), 200);
  assert.ok(!fs.existsSync(at(".pb-drop-0123456789abcdef.part")) && !fs.existsSync(at("c.txt")));
});

test("a dropped file over 2 GiB is refused at once, before any of it is sent", {
  skip: missing,
  timeout: 180_000,
}, async (t) => {
  const { host, outside, at } = await lab(t, "folder");
  // 2 GiB and a byte, a sparse file: nothing of it is on the disk
  const big = path.join(outside, "camera.mp4");
  fs.mkdirSync(outside, { recursive: true });
  fs.writeFileSync(big, "");
  fs.truncateSync(big, 2 ** 31 + 1);
  const p = await host();
  await files(p);
  let asked = 0;
  p.on("request", (r) => {
    if (r.url().includes("/__paperboat/hub/add?")) asked++;
  });
  await drop(p, [big], "swing");
  await note(p, /too large: 2 GiB at most/).waitFor();
  assert.equal(asked, 0, "nothing of it was sent");
  assert.ok(!fs.existsSync(at("swing/camera.mp4")));
});

test("a guest's drop into a shared hub is everyone's", { skip: missing, timeout: 180_000 }, async (t) => {
  const { host, guest, made, at } = await lab(t, "hub");
  const mine = await host();
  const theirs = await guest("Rae");
  await files(theirs);
  await drop(theirs, [made("rig.png", "png")], "swing");
  await note(theirs, "rig.png added to swing").waitFor();
  assert.equal(fs.readFileSync(at("swing/rig.png"), "utf8"), "png");
  await files(mine); // the list is read as Files opens
  // the folder of the flow that is open is unfolded already: a click would fold it
  const folded = row(mine, "swing").and(mine.locator("[aria-expanded=false]"));
  if (await folded.count()) await folded.click();
  await row(mine, "swing/rig.png").waitFor();
});
