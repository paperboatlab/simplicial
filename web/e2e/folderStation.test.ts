// A window on a folder that is itself a station (its station.toml at the top): it says that the station waits for its
// person, starts it on their key, and goes to it by itself while it runs. A hub that is a station does the same; a
// folder with a station deeper in it is only a folder. The station's program is the built scratchpad: a folder named so
// is the one the engine doesn't build.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import { missing, removeTemp, STATION, tempDir } from "./harness.ts";
import { hubCli, listening, portTaker, Services, waitFor } from "./stationFixture.ts";
import { shortcut } from "./shortcuts.ts";

const HUB = "Furuta Lab";

/** The station's folder at `dir`, run by `run`, and a hub when `hub` is its name. */
function stationFolder(dir: string, hub?: string, run = STATION) {
  const files = {
    "CMakeLists.txt": "",
    "station.toml": `[station]\nformat = 0\nname = "scratchpad"\nversion = "0.1.0"\nlanguage = "cpp"\nrun = ${JSON.stringify(run)}\n`,
    ...(hub ? { ".paperboat/hub.toml": `schema = 3\nid = "furuta"\nname = "${hub}"\n` } : {}),
  };
  for (const [name, text] of Object.entries(files)) {
    const file = path.join(dir, name);
    fs.mkdirSync(path.dirname(file), { recursive: true });
    fs.writeFileSync(file, text);
    fs.utimesSync(file, 0, 0); // older than the built scratchpad, or the engine builds that again first
  }
}
const stationOf = (page: Page) => new URL(page.url()).searchParams.get("station") ?? "";
const starts = (page: Page) => {
  const asked: string[] = [];
  page.on("request", (r) => {
    if (r.method() === "POST" && r.url().includes("/__paperboat/station/start")) asked.push(r.url());
  });
  return asked;
};

for (const kind of ["folder", "hub"] as const)
  test(`a window on a ${kind} that is a station: it waits for its person, starts on their key, and is found again`, {
    skip: missing,
    timeout: 240_000,
  }, async () => {
    const tmp = tempDir(`station-${kind}`);
    const sv = new Services();
    const dir = path.join(tmp, "scratchpad");
    stationFolder(dir, kind === "hub" ? HUB : undefined);
    const env = sv.env(tmp, hubCli(tmp, kind === "hub" ? [{ id: "furuta", name: HUB, path: dir }] : []));
    let web = 0;
    try {
      const scratch = await sv.scratchpad(tmp, env);
      web = await sv.server(dir, env);
      const context = await sv.open(tmp);
      const page = await context.newPage();
      const asked = starts(page);
      await page.goto(`http://127.0.0.1:${web}/`);
      const note = page.locator(".toast").filter({ hasText: "scratchpad waits for you to start it" });
      await note.waitFor();
      assert.equal(stationOf(page), "", "the window stays where it is");
      assert.equal(asked.length, 1);
      assert.doesNotMatch(asked[0], /asked=1/, "nobody asked for the station yet");
      if (process.env.SIMPLICIAL_E2E_SHOTS)
        await page.screenshot({ path: path.join(process.env.SIMPLICIAL_E2E_SHOTS, `waits-${kind}.png`) });
      await note.getByRole("button", { name: "Start station" }).click();
      await page.getByRole("region", { name: /the station$/ }).waitFor({ timeout: 60_000 });
      const at = stationOf(page);
      assert.notEqual(at, "");
      sv.hostPorts.add(Number(new URL(at).port)); // named scratchpad, which the end leaves running
      assert.notEqual(at, `ws://localhost:${scratch}`, "the folder's own station, not the one that ran");
      if (process.env.SIMPLICIAL_E2E_SHOTS)
        await page.screenshot({ path: path.join(process.env.SIMPLICIAL_E2E_SHOTS, `on-it-${kind}.png`) });
      // another window on it: the station runs, so the window goes to it
      const second = await context.newPage();
      const again = starts(second);
      await second.goto(`http://127.0.0.1:${web}/`);
      await waitFor("the second window on the station", async () => stationOf(second) === at, 30_000);
      await second.getByRole("region", { name: /the station$/ }).waitFor();
      assert.deepEqual(again, [], "nothing started");
    } finally {
      await sv.end(`http://127.0.0.1:${web}`, env, tmp);
      removeTemp(tmp);
    }
  });

// Another program takes the port as the station they started gets there: the start the window makes again is theirs too,
// so a station that is never started by itself starts, with no second key.
test("a person's start whose port was taken is made again as theirs", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("station-port-taken");
  const sv = new Services();
  const dir = path.join(tmp, "scratchpad");
  const { host, lost, end } = portTaker(tmp, STATION);
  stationFolder(dir, undefined, host);
  const env = sv.env(tmp, hubCli(tmp, []));
  let web = 0;
  try {
    web = await sv.server(dir, env);
    const page = await (await sv.open(tmp)).newPage();
    const asked = starts(page);
    await page.goto(`http://127.0.0.1:${web}/`);
    const note = page.locator(".toast").filter({ hasText: "scratchpad waits for you to start it" });
    await note.getByRole("button", { name: "Start station" }).click();
    await page.getByRole("region", { name: /the station$/ }).waitFor({ timeout: 60_000 });
    const port = Number(new URL(stationOf(page)).port);
    sv.hostPorts.add(port); // named scratchpad, which the end leaves running
    assert.notEqual(port, lost(), "on another port than the one taken");
    assert.deepEqual(
      asked.map((url) => /asked=1/.test(url)),
      [false, true, true],
      "looked at, started by them, and started again as theirs",
    );
    assert.ok(await listening(lost()), "the program that took the port stays");
  } finally {
    end();
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("Open folder… on a station's folder says that it waits; a station deeper in the folder is only one of its files", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("station-opened");
  const sv = new Services();
  const dir = path.join(tmp, "work", "scratchpad");
  const lab = path.join(tmp, "lab");
  stationFolder(dir);
  stationFolder(path.join(lab, "scratchpad"));
  const env = sv.env(tmp, hubCli(tmp, []));
  let web = 0;
  try {
    const scratch = await sv.scratchpad(tmp, env);
    web = await sv.server(lab, env);
    const page = await (await sv.open(tmp)).newPage();
    const asked = starts(page);
    const listed = page.waitForResponse((r) => r.url().includes("/__paperboat/hub/files"));
    await page.goto(`http://127.0.0.1:${web}/`);
    assert.match(await (await listed).text(), /"scratchpad\/station\.toml"/);
    await page.getByRole("dialog", { name: "Choose a station" }).waitFor();
    await page.waitForTimeout(1000); // what would have asked for it, has
    assert.deepEqual(asked, [], "a station deeper in the folder isn't asked for");
    const note = page.locator(".toast").filter({ hasText: "scratchpad waits for you to start it" });
    assert.equal(await note.count(), 0);
    await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${scratch}`);
    await page.locator(".pg-flow").waitFor();
    await page.keyboard.press(shortcut("Shift+O"));
    const field = page.locator('[data-help="simplicial.dialog.open-folder"] input');
    await field.fill(dir);
    await field.press("Enter");
    await note.waitFor();
    assert.equal(await page.locator(".toast").count(), 1, "one note says both");
    assert.equal(asked.length, 1);
    assert.doesNotMatch(asked[0], /asked=1/, "nobody asked for the station yet");
    assert.equal(stationOf(page), `ws://localhost:${scratch}`, "the window stays where it is");
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});
