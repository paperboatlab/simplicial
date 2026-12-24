import assert from "node:assert/strict";
import { test } from "node:test";
import { parseStartedStation, sharedStationStartUrl } from "../src/stationRouting.ts";

test("shared starts pin the exact visible package digest on the existing route", () => {
  const url = new URL(sharedStationStartUrl("hub one", "stations/motor test.pst", "a".repeat(64)), "http://local");
  assert.equal(url.pathname, "/__paperboat/station/start");
  assert.deepEqual(Object.fromEntries(url.searchParams), {
    hub: "hub one",
    path: "stations/motor test.pst",
    sha256: "a".repeat(64),
  });
});

test("a shared station start accepts the gateway's port-only response", () => {
  assert.deepEqual(parseStartedStation({ port: 51302 }, true), { port: 51302 });
  assert.deepEqual(parseStartedStation({ port: 51302, url: "ws://host:51302" }, true), { port: 51302 });
  for (const port of [0, -1, 70000, 51302.5, "51302"]) assert.throws(() => parseStartedStation({ port }, true));
});

test("a station that waits for the person is no start, on the desktop only", () => {
  assert.deepEqual(parseStartedStation({ waits: true }, false), { waits: true, changed: [] });
  assert.deepEqual(parseStartedStation({ waits: true, changed: ["CMakeLists.txt", 3] }, false), {
    waits: true,
    changed: ["CMakeLists.txt"],
  });
  assert.deepEqual(parseStartedStation({ waits: true, changed: [], out: "domain" }, false), {
    waits: true,
    changed: [],
    out: "domain",
  });
  assert.throws(() => parseStartedStation({ waits: true }, true)); // a shared hub's gateway starts packages only
});

test("desktop station starts keep requiring their local response address", () => {
  assert.throws(() => parseStartedStation({ port: 51302 }, false));
  assert.deepEqual(
    parseStartedStation({ port: 51302, url: "http://localhost:51302", ws: "ws://localhost:51302" }, false),
    { port: 51302, url: "http://localhost:51302", ws: "ws://localhost:51302" },
  );
});
