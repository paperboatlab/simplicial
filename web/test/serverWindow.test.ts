// A window is told to its page server for as long as it lives: by a socket, and by a plain request while it has none.
// The server's session ends when its last window has closed (#1157). A shared hub's guest says nothing.
import assert from "node:assert/strict";
import { test } from "node:test";

test("a window says it is there, with a socket or without one, and knows whether it is the last", async (t) => {
  const sockets: Socket[] = [];
  class Socket {
    onopen?: () => void;
    onmessage?: (e: { data: string }) => void;
    onclose?: () => void;
    readonly url: string;
    constructor(url: string) {
      this.url = url;
      sockets.push(this);
    }
  }
  const asked: string[] = [];
  const request = async (url: string) => {
    asked.push(url);
    return { ok: true, status: 200, json: async () => ({ windows: 2 }) };
  };
  const events = new Map<string, () => void>();
  const listen = (name: string, then: () => void) => events.set(name, then);
  let windowEvents = 0;
  const dispatch = (e: Event) => {
    if (e.type === "paperboatwindows") windowEvents++;
    return true;
  };
  const was = {
    WebSocket: globalThis.WebSocket,
    document: globalThis.document,
    location: globalThis.location,
    fetch: globalThis.fetch,
    addEventListener: globalThis.addEventListener,
    dispatchEvent: globalThis.dispatchEvent,
  };
  Object.assign(globalThis, {
    WebSocket: Socket,
    location: { protocol: "http:", host: "127.0.0.1:30471" },
    fetch: request,
    addEventListener: listen,
    dispatchEvent: dispatch,
  });
  t.after(() => Object.assign(globalThis, was));
  t.mock.timers.enable({ apis: ["setTimeout", "setInterval"] });
  const answered = () => new Promise((done) => setImmediate(done));
  const { holdWindow, lastWindow } = await import("../src/serverWindow.ts");

  holdWindow();
  assert.match(sockets[0]!.url, /^ws:\/\/127\.0\.0\.1:30471\/__paperboat\/window\?page=\w+&tab=\w*$/);
  assert.equal(lastWindow(), false, "a server that says nothing, a shared hub's, has nobody asked");

  // the socket is refused: a plain request says it instead, at once and then again and again
  sockets[0]!.onclose!();
  await answered();
  assert.match(asked[0]!, /^\/__paperboat\/window\?page=\w+&tab=\w*$/);
  assert.equal(lastWindow(), false, "as the server answered");
  t.mock.timers.tick(10_000);
  assert.ok(asked.length > 1);

  // with a socket, the socket says it
  sockets.at(-1)!.onopen!();
  const before = asked.length;
  t.mock.timers.tick(30_000);
  assert.equal(asked.length, before);
  sockets.at(-1)!.onmessage!({ data: '{"windows":1}' });
  assert.equal(lastWindow(), true);
  assert.equal(windowEvents, 2, "notified when count changed to 2 then 1");
  sockets.at(-1)!.onmessage!({ data: '{"windows":1}' });
  assert.equal(windowEvents, 2, "not notified again when count is unchanged");

  // the connection is lost for a moment (a sleep, a restart): said at once, and the socket is asked for again for as
  // long as it takes
  sockets.at(-1)!.onclose!();
  assert.equal(asked.length, before + 1);
  for (let i = 0; i < 8; i++) {
    const count = sockets.length;
    t.mock.timers.tick(5000);
    assert.equal(sockets.length, count + 1);
    sockets.at(-1)!.onclose!();
  }

  // a page that closes while it has no socket says it is gone
  events.get("pagehide")!();
  assert.match(asked.at(-1)!, /&gone=1$/);

  // a window that goes on to another app through the switcher's morph, its card over the page, says so with its socket
  // up too; back as it was, it says that it is there
  events.get("pageshow")!();
  sockets.at(-1)!.onopen!();
  let card: object | null = {};
  Object.assign(globalThis, { document: { documentElement: { dataset: {} }, querySelector: () => card } });
  events.get("beforeunload")!();
  card = null; // a next page that takes long: the kit has put the card away again
  events.get("pagehide")!();
  assert.match(asked.at(-1)!, /&tab=\w*&gone=1&away=1$/);
  (events.get("pageshow") as (e: { persisted: boolean }) => void)({ persisted: true });
  assert.match(asked.at(-1)!, /\?page=\w+&tab=\w*$/);

  // closed with no card up, it is gone for good
  const said = asked.length;
  events.get("beforeunload")!();
  events.get("pagehide")!();
  assert.equal(asked.length, said, "its socket says it");
});

test("a shared hub's guest says nothing of their window, and is never the last", async (t) => {
  let called = 0;
  const count = () => void called++;
  const was = {
    WebSocket: globalThis.WebSocket,
    document: globalThis.document,
    fetch: globalThis.fetch,
    addEventListener: globalThis.addEventListener,
  };
  Object.assign(globalThis, {
    WebSocket: count,
    document: { documentElement: { dataset: { guest: "1" } } },
    fetch: count,
    addEventListener: count,
    paperboatWindows: undefined,
  });
  t.after(() => Object.assign(globalThis, was));
  t.mock.timers.enable({ apis: ["setTimeout", "setInterval"] });
  const { holdWindow, lastWindow } = await import("../src/serverWindow.ts");

  holdWindow();
  t.mock.timers.tick(60_000);
  assert.equal(called, 0);
  assert.equal(lastWindow(), false);
});
