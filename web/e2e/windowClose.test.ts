// Closing Simplicial's windows (#1157): the page server a window was opened with, its scratchpad and the station it
// started run while a window is on it, through a reload and one of two windows closing, and end within half a minute of
// the last one closing. A window counts while it loads, and one whose socket a proxy refuses counts too. A page server
// killed outright takes what it started with it. A window turned into another app keeps them for Settings' "Keep the
// previous app running".
import assert from "node:assert/strict";
import fs from "node:fs";
import http from "node:http";
import type net from "node:net";
import path from "node:path";
import { test } from "node:test";
import { missing, removeTemp, running, sleep, tempDir } from "./harness.ts";
import { shortcut } from "./shortcuts.ts";
import { hubCli, launchBrowser, listening, Services, stationFolder } from "./stationFixture.ts";

const skip = missing || (!process.env.PAPERBOATD && "no paperboatd (scripts/build_pbr_service.sh)");

/** A proxy before the page server on `to` that passes requests on and refuses every socket. */
async function refusingSockets(to: number) {
  const proxy = http.createServer((asked, answer) => {
    const on = http.request(
      { host: "127.0.0.1", port: to, path: asked.url, method: asked.method, headers: asked.headers },
      (back) => {
        answer.writeHead(back.statusCode ?? 502, back.headers);
        back.pipe(answer);
      },
    );
    on.on("error", () => answer.destroy());
    asked.pipe(on);
  });
  proxy.on("upgrade", (_asked, socket) => socket.end("HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\n\r\n"));
  await new Promise<void>((done) => proxy.listen(0, "127.0.0.1", done));
  const close = () => {
    proxy.closeAllConnections();
    proxy.close();
  };
  return { port: (proxy.address() as net.AddressInfo).port, close };
}

/** A window on a folder that is a station, with the station started by its person; `env` as `paperboat app open` has it
 *  for a server it starts for a window. `cli`: more that the stand-in CLI answers. */
async function opened(tag: string, cli = "") {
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
    run: { duration: 120, speed: 1 },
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

test("a reload and one of two windows closing end nothing; the last one closing ends all", {
  skip,
  timeout: 240_000,
}, async () => {
  const { tmp, page, web, ports, up, gone, end } = await opened("windows");
  const other = await launchBrowser(tmp); // the second window is another browser's
  try {
    const second = await (await other.newContext()).newPage();
    await second.goto(`http://127.0.0.1:${web}/`);
    await second.getByRole("region", { name: /the station$/ }).waitFor();
    await page.reload();
    await second.close();
    await sleep(25_000); // past the time a session is given after its last window
    assert.equal(await up(), 1 + ports.length);
    await page.close();
    await gone();
  } finally {
    await other.close();
    await end();
  }
});

test("a page that takes long to load keeps its server", { skip, timeout: 240_000 }, async () => {
  const { page, ports, up, gone, end } = await opened("slow");
  try {
    await page.route(/\/main\.js$/, async (route) => {
      await sleep(30_000); // past the time a session is given after its last window
      await route.continue();
    });
    await page.reload({ waitUntil: "commit" });
    await sleep(25_000);
    assert.equal(await up(), 1 + ports.length);
    await page.getByRole("region", { name: /the station$/ }).waitFor();
    await page.close();
    await gone();
  } finally {
    await end();
  }
});

test("a window whose socket a proxy refuses keeps its server, and lets it go when it closes", {
  skip,
  timeout: 240_000,
}, async () => {
  const { context, page, web, ports, up, gone, end } = await opened("proxied");
  const proxy = await refusingSockets(web);
  try {
    const behind = await context.newPage();
    await behind.goto(`http://127.0.0.1:${proxy.port}/`);
    await behind.getByRole("region", { name: /the station$/ }).waitFor();
    await page.close(); // the only window with a socket
    await sleep(25_000);
    assert.equal(await up(), 1 + ports.length, "the window behind the proxy holds its server");
    await behind.close();
    await gone();
  } finally {
    proxy.close();
    await end();
  }
});

test("a page server killed outright takes its stations with it", { skip, timeout: 240_000 }, async () => {
  const { sv, gone, end } = await opened("killed");
  try {
    sv.children[0].kill("SIGKILL");
    await gone();
  } finally {
    await end();
  }
});

/** A stand-in Malachite page, and a window on the station turned into it by the switcher's morph (a click on a .md with
 *  Settings' "Straight to the app"), with Settings keeping the app left for `keepMinutes`; `run`: with a run going,
 *  which the switch asks nothing about. */
async function switchedAway(tag: string, keepMinutes: number, run = false) {
  const other = http.createServer((_q, r) => r.end("<!doctype html><title>Malachite</title>"));
  await new Promise<void>((done) => other.listen(0, "127.0.0.1", done));
  const there = `http://127.0.0.1:${(other.address() as net.AddressInfo).port}`;
  const apps = [
    { name: "malachite", label: "Malachite", installed: {}, opens: ["md"] },
    { name: "simplicial", label: "Simplicial", installed: {}, opens: ["psf", "pst"] },
  ];
  const win = await opened(
    tag,
    `  "settings --json") echo '${JSON.stringify({ version: 1, otherFiles: "app", keepMinutes })}' ;;
  "app list"*) echo '${JSON.stringify(apps)}' ;;
  "app open "*) echo '{"url":"${there}"}' ;;`,
  );
  const asked: string[] = [];
  win.page.on("dialog", (d) => {
    asked.push(d.type());
    void d.accept();
  });
  const pick = async (name: string) => {
    const row = win.page.locator(".hub-fly .file-row", { hasText: name });
    if (!(await row.isVisible())) await win.page.locator(".ws-well").click();
    await row.click();
  };
  if (run) {
    await pick("loop.psf");
    await win.page.locator('.run-player button[aria-label="Run"]:enabled').waitFor();
    await win.page.keyboard.press(shortcut("r"));
    await win.page.locator(".run-status.status-running").waitFor();
  }
  await pick("step.md");
  await win.page.waitForURL((u) => u.href.startsWith(there));
  assert.deepEqual(asked, []);
  const end = async () => {
    other.closeAllConnections();
    other.close();
    await win.end();
  };
  return { ...win, end };
}

test("a window switched to another app keeps its server and stations, and coming back ends the wait", {
  skip,
  timeout: 240_000,
}, async () => {
  const { page, ports, up, gone, end } = await switchedAway("switched", 10, true);
  try {
    await sleep(25_000); // past the time a session is given after its last window
    assert.equal(await up(), 1 + ports.length);
    await page.goBack();
    await page.getByRole("region", { name: /the station$/ }).waitFor();
    await page.close(); // back before its ten minutes: nothing of them is left
    await gone();
  } finally {
    await end();
  }
});

test("a window that doesn't come back from another app ends its server after the time Settings keeps it", {
  skip,
  timeout: 240_000,
}, async () => {
  const { ports, up, gone, end } = await switchedAway("left", 0.5);
  try {
    await sleep(25_000);
    assert.equal(await up(), 1 + ports.length);
    await gone(60); // 30 s of keeping, then the 20 s after a session's last window
  } finally {
    await end();
  }
});
