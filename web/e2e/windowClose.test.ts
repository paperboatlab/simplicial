// Closing Simplicial's windows (#1157): the page server a window was opened with, its scratchpad and the station it
// started run while a window is on it, through a reload and one of two windows closing, and end within half a minute of
// the last one closing. A window counts while it loads, and one whose socket a proxy refuses counts too. A page server
// killed outright takes what it started with it.
import assert from "node:assert/strict";
import http from "node:http";
import type net from "node:net";
import path from "node:path";
import { test } from "node:test";
import { missing, removeTemp, running, sleep, tempDir } from "./harness.ts";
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
 *  for a server it starts for a window. */
async function opened(tag: string) {
  const tmp = tempDir(tag);
  const sv = new Services();
  const dir = path.join(tmp, "scratchpad");
  stationFolder(dir);
  const env = sv.env(tmp, hubCli(tmp, []), {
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
  const gone = async () => {
    for (const end = Date.now() + 30_000; (await up()) > 0; await sleep(500))
      assert.ok(Date.now() < end, `${await up()} of the server and its stations still run after 30 s`);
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
