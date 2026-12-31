// What an example's window opens (`paperboat example open`), and a copy of it (`example copy --open`): one without a
// station of its own opens its flow, the one its example.toml names or else its first; one that is a station goes to
// that station.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import { missing, removeTemp, STATION, tempDir } from "./harness.ts";
import { Services, waitFor } from "./stationFixture.ts";

const flow = `${JSON.stringify({
  paperboat: 1,
  station: { name: "scratchpad" },
  flow: { nodes: [{ id: "c1", type: "constant", params: {}, pos: [0, 0] }], edges: [] },
  run: { duration: 0.5 },
})}\n`;

function write(dir: string, files: Record<string, string>) {
  for (const [name, text] of Object.entries(files)) {
    const file = path.join(dir, name);
    fs.mkdirSync(path.dirname(file), { recursive: true });
    fs.writeFileSync(file, text);
    fs.utimesSync(file, 0, 0); // older than the built scratchpad, or the engine builds that again first
  }
}

/** A stand-in `paperboat` whose one example is `folder`, of the examples in `root`; `hubs`: the hubs it knows. */
function exampleCli(tmp: string, root: string, folder: string, hubs: object[] = []) {
  const cli = path.join(tmp, "paperboat");
  const example = { id: "simplicial/00-lab", app: "simplicial", name: "00 Lab", path: folder, root };
  fs.writeFileSync(
    cli,
    `#!/bin/sh
case "$*" in
  "example list --json") echo '${JSON.stringify([example])}' ;;
  "hub list --json") echo '${JSON.stringify(hubs)}' ;;
  "app list") echo '[]' ;;
  "settings --json") echo '{}' ;;
  *) exit 1 ;;
esac
`,
    { mode: 0o755 },
  );
  // the address's part `example open` gives an example's window (its banner's)
  return { cli, id: example.id, query: "?example=simplicial/00-lab&name=00%20Lab" };
}

const openFlow = (page: Page, name: string) =>
  waitFor(
    `${name} to open`,
    async () => ((await page.locator(".pg-flow .sum").textContent({ timeout: 100 })) ?? "").startsWith(name),
    40_000,
  );

const flows = { "1-first.psf": flow, "2-second.psf": flow };
const cases = [
  { title: "an example without a station opens its first flow", as: "example", toml: "", opens: "1-first.psf" },
  {
    title: "a copy of an example opens the flow its example.toml names",
    as: "copy",
    toml: '[[check]]\nrun = ["paperboat", "run", "2-second.psf"]\n',
    opens: "2-second.psf",
  },
] as const;

for (const c of cases)
  test(c.title, { skip: missing, timeout: 180_000 }, async () => {
    const tmp = tempDir(`open-${c.as}`);
    const sv = new Services();
    const root = path.join(tmp, "examples");
    const folder = c.as === "example" ? path.join(root, "simplicial", "00-lab") : path.join(tmp, "mine", "00-lab");
    write(folder, { "example.toml": `app = "simplicial"\nname = "00 Lab"\n${c.toml}`, ...flows });
    const { cli, id, query } = exampleCli(tmp, root, path.join(root, "simplicial", "00-lab"));
    const env = sv.env(tmp, cli, c.as === "example" ? { PAPERBOAT_EXAMPLE: id } : {});
    let web = 0;
    try {
      const scratch = await sv.scratchpad(tmp, env);
      web = await sv.server(folder, env);
      const page = await (await sv.open(tmp)).newPage();
      const errors: string[] = [];
      page.on("pageerror", (e) => errors.push(e.message));
      await page.goto(`http://127.0.0.1:${web}/${c.as === "example" ? query : ""}`);
      await openFlow(page, c.opens);
      assert.equal(new URL(page.url()).searchParams.get("station"), `ws://localhost:${scratch}`);
      await page.waitForTimeout(500); // what would have been said, has
      assert.equal(await page.locator(".toast").filter({ hasText: "Can't start the station" }).count(), 0);
      assert.equal(await page.getByRole("dialog", { name: "Choose a station" }).count(), 0);
      assert.equal(await page.locator(".example-banner").count(), c.as === "example" ? 1 : 0);
      assert.deepEqual(errors, []);
    } finally {
      await sv.end(`http://127.0.0.1:${web}`, env, tmp);
      removeTemp(tmp);
    }
  });

test("an example that is a station goes to its station, not to a flow", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("open-station");
  const sv = new Services();
  const root = path.join(tmp, "examples"),
    folder = path.join(root, "simplicial", "scratchpad"); // a folder named so is the one the engine doesn't build
  write(folder, {
    "example.toml": 'app = "simplicial"\nname = "00 Lab"\n',
    "CMakeLists.txt": "",
    "station.toml": `[station]\nformat = 0\nname = "scratchpad"\nversion = "0.1.0"\nlanguage = "cpp"\nrun = ${JSON.stringify(STATION)}\n`,
    ...flows,
  });
  const { cli, id, query } = exampleCli(tmp, root, folder);
  const env = sv.env(tmp, cli, { PAPERBOAT_EXAMPLE: id });
  let web = 0;
  try {
    web = await sv.server(folder, env);
    const page = await (await sv.open(tmp)).newPage();
    await page.goto(`http://127.0.0.1:${web}/${query}`);
    const at = () => new URL(page.url()).searchParams;
    await waitFor("the window on the example's station", async () => !!at().get("station"), 60_000);
    sv.hostPorts.add(Number(new URL(at().get("station")!).port)); // named scratchpad, which the end leaves running
    await page.locator(".pg-flow").waitFor();
    assert.equal(at().get("open"), null);
    assert.match(at().get("start") ?? "", /"path":"scratchpad"/);
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

/** A hub named Furuta Lab at `dir`, and the stand-in `paperboat` that knows it. */
function labHub(tmp: string) {
  const dir = path.join(tmp, "hub");
  write(dir, { ".paperboat/hub.toml": 'schema = 3\nid = "lab"\nname = "Furuta Lab"\n' });
  const { cli } = exampleCli(tmp, path.join(tmp, "examples"), "", [{ id: "lab", name: "Furuta Lab", path: dir }]);
  return { dir, cli };
}

test("a copy of an example inside a hub opens its flow, in the hub's window", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("open-in-hub");
  const sv = new Services();
  const hub = labHub(tmp);
  const folder = path.join(hub.dir, "mine", "00-lab");
  const toml = 'name = "00 Lab"\n[[check]]\nrun = ["paperboat", "run", "2-second.psf"]\n';
  write(folder, { "example.toml": toml, ...flows });
  const env = sv.env(tmp, hub.cli);
  let web = 0;
  try {
    const scratch = await sv.scratchpad(tmp, env);
    web = await sv.server(folder, env); // as `paperboat example copy --open` starts it: on the copy
    const page = await (await sv.open(tmp)).newPage();
    await page.goto(`http://127.0.0.1:${web}/`);
    await openFlow(page, "2-second.psf");
    assert.equal(new URL(page.url()).searchParams.get("station"), `ws://localhost:${scratch}`);
    const served = await page.evaluate(async () =>
      (await fetch("/__paperboat/workspace", { headers: { "X-Paperboat-Page": "1" } })).json(),
    );
    assert.equal((served as { workspace: { kind: string } }).workspace.kind, "hub");
    assert.equal(await page.getByRole("dialog", { name: "Choose a station" }).count(), 0);
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("a copy of a station example inside a hub offers to start its station, as in a plain folder", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("station-in-hub");
  const sv = new Services();
  const hub = labHub(tmp);
  const folder = path.join(hub.dir, "scratchpad"); // a folder named so is the one the engine doesn't build
  write(folder, {
    "example.toml": 'name = "00 Lab"\n',
    "CMakeLists.txt": "",
    "station.toml": `[station]\nformat = 0\nname = "scratchpad"\nversion = "0.1.0"\nlanguage = "cpp"\nrun = ${JSON.stringify(STATION)}\n`,
  });
  const env = sv.env(tmp, hub.cli);
  let web = 0;
  try {
    await sv.scratchpad(tmp, env);
    web = await sv.server(folder, env);
    const page = await (await sv.open(tmp)).newPage();
    await page.goto(`http://127.0.0.1:${web}/`);
    const note = page.locator(".toast").filter({ hasText: "scratchpad waits for you to start it" });
    await note.waitFor();
    await note.getByRole("button", { name: "Start station" }).click();
    await page.getByRole("region", { name: /the station$/ }).waitFor({ timeout: 60_000 });
    const at = new URL(page.url()).searchParams.get("station");
    assert.ok(at);
    sv.hostPorts.add(Number(new URL(at).port));
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});
