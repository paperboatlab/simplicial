import assert from "node:assert/strict";
import { test } from "node:test";
import { createEngineNotices } from "@paperboatlab/ui";
import { engineListen, forGuest, listListen, makeMachine } from "../src/engineNotices.ts";
import type { ClientMsg, ServerMsg } from "../src/protocol.ts";

// a station's messages to the page, by hand
const station = () => {
  const listeners = new Set<(m: ServerMsg) => void>();
  return {
    subscribe: (l: (m: ServerMsg) => void) => (listeners.add(l), () => void listeners.delete(l)),
    say: (m: ServerMsg) => listeners.forEach((l) => l(m)),
    size: () => listeners.size,
  };
};

test("the station's engine events reach the kit's hook as a server's runtime events, and no other message does", () => {
  const s = station();
  const heard: unknown[] = [];
  const stop = engineListen(s.subscribe)((m) => heard.push(m));
  s.say({ type: "engine.event", event: { event: "engine.starting" } });
  s.say({ type: "log", level: "info", text: "x" });
  assert.deepEqual(heard, [{ type: "runtime", event: { event: "engine.starting" } }]);
  stop();
  assert.equal(s.size(), 0);
});

test("Paperboat's list may have changed while the page had no station: each hello but the first says so", () => {
  const s = station();
  const heard: unknown[] = [];
  const stop = listListen(s.subscribe)((m) => heard.push(m));
  const hello = { type: "hello" } as ServerMsg;
  s.say(hello);
  assert.deepEqual(heard, []);
  const changed = { type: "runtime", event: { event: "list.changed" } };
  s.say({ type: "engine.event", event: { event: "list.changed" } });
  assert.deepEqual(heard, [changed]);
  s.say(hello);
  assert.deepEqual(heard, [changed, changed]);
  stop();
  assert.equal(s.size(), 0);
});

test("making the machine asks the station once, ends with its machine.done, and says its words when it failed", async () => {
  const s = station();
  const sent: ClientMsg[] = [];
  const made = makeMachine(s.subscribe, (m) => sent.push(m));
  assert.deepEqual(sent, [{ type: "engine.machine" }]);
  s.say({ type: "engine.event", event: { event: "machine.progress", line: "Downloading" } }); // not its end
  assert.equal(s.size(), 1);
  s.say({ type: "engine.event", event: { event: "machine.done", ok: true } });
  await made;
  assert.equal(s.size(), 0);

  const failed = makeMachine(s.subscribe, (m) => sent.push(m));
  s.say({ type: "engine.event", event: { event: "machine.done", ok: false, error: "paperboat: no network" } });
  await assert.rejects(failed, /paperboat: no network/);
  const unsaid = makeMachine(s.subscribe, (m) => sent.push(m));
  s.say({ type: "engine.event", event: { event: "machine.done", ok: false } });
  await assert.rejects(unsaid, /the machine wasn't made/);
});

test("in a shared hub a missing Podman machine is the host's: no key to make it, and it says who can", () => {
  const shown: { detail?: string; actions?: unknown }[] = [];
  const notices = createEngineNotices(
    { show: (t) => shown.push(forGuest(t)), dismiss: () => {}, app: "simplicial" },
    new Set(),
  );
  notices.handle({ event: "engine.machine_missing", engine: "podman" });
  notices.handle({ event: "engine.starting", engine: "podman" }); // any other is said as it is
  assert.equal(shown[0].detail, "Only the host can set up Podman.");
  assert.equal(shown[0].actions, undefined);
  assert.notEqual(shown[1].detail, "Only the host can set up Podman.");
});
