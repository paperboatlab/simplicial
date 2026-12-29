// What the splash says while the window waits for its station (src/splash.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import type { Status } from "../src/hubs.ts";
import { loadingDetail, splashWords, words } from "../src/splash.ts";

const url = "ws://localhost:51301";
const failed: Status = { name: "lab", state: "failed", port: 51301, error: "exit 1" };
const waiting = { installing: null, failed: null, retrying: false, url };

test("names in words", () => {
  assert.equal(words([]), "");
  assert.equal(words(["a"]), "a");
  assert.equal(words(["a", "b"]), "a and b");
  assert.equal(words(["a", "b", "c"]), "a, b and c");
});

test("connecting, then waiting when the first try found no station", () => {
  assert.deepEqual(splashWords(waiting), { say: "Connecting to the station", detail: url });
  assert.deepEqual(splashWords({ ...waiting, retrying: true }), {
    say: "Waiting for the station",
    detail: `${url} · retrying`,
  });
});

test("a failed start says which station and why, else points to the log", () => {
  assert.deepEqual(splashWords({ ...waiting, retrying: true, failed }), { say: "lab didn't start", detail: "exit 1" });
  assert.equal(splashWords({ ...waiting, failed: { ...failed, error: undefined } }).detail, "see the log");
});

test("a station nobody asked to start is not said to have failed", () => {
  const error = "This station waits for you to start it.";
  assert.deepEqual(splashWords({ ...waiting, failed: { ...failed, error, waits: true } }), {
    say: "lab is not started",
    detail: error,
  });
});

test("installing comes first, with its toolkits and its stage", () => {
  assert.deepEqual(splashWords({ ...waiting, failed, installing: ["optics"] }), {
    say: "Installing the optics toolkit",
    detail: "Built once, then the station starts",
  });
  assert.deepEqual(splashWords({ ...waiting, installing: ["optics", "fluids"], stage: "building" }), {
    say: "Installing the optics and fluids toolkits",
    detail: "Built once, then the station starts · building",
  });
});

test("startup phases replace retrying while the station's runtime starts", () => {
  assert.deepEqual(splashWords({ ...waiting, retrying: true, stage: "podman" }), {
    say: "Starting Podman",
    detail: url,
  });
  assert.deepEqual(splashWords({ ...waiting, retrying: true, stage: "runtime:python@3.12" }), {
    say: "Starting Python 3.12",
    detail: url,
  });
  assert.deepEqual(splashWords({ ...waiting, retrying: true, stage: "runtime:julia@1.11.9" }), {
    say: "Starting Julia 1.11.9",
    detail: url,
  });
  assert.deepEqual(splashWords({ ...waiting, retrying: true, stage: "connecting" }), {
    say: "Connecting to the station",
    detail: url,
  });
  assert.deepEqual(splashWords({ ...waiting, retrying: true, stage: "waiting" }), {
    say: "Connecting to the station",
    detail: url,
  });
});

test("a station's file that loads is named, and after a while how long it has run is said", () => {
  assert.deepEqual(splashWords({ ...waiting, retrying: true, stage: "loading:station.py" }), {
    say: "Loading station.py",
    detail: url,
  });
  assert.equal(loadingDetail(0, url), url);
  assert.equal(loadingDetail(14.9, url), url);
  assert.equal(
    loadingDetail(15, url),
    "It has been running for 0:15. The station starts once the file has run to its end",
  );
  assert.match(loadingDetail(605.4, url), / for 10:05\. /);
});

test("a start says no retrying at a stage that has no words of its own", () => {
  for (const stage of ["prepare", "module", "compile"])
    assert.deepEqual(splashWords({ ...waiting, retrying: true, stage }), {
      say: "Connecting to the station",
      detail: url,
    });
});

test("a failed start wins over a stale startup phase, and idle still says retrying", () => {
  assert.deepEqual(splashWords({ ...waiting, retrying: true, stage: "podman", failed }), {
    say: "lab didn't start",
    detail: "exit 1",
  });
  assert.deepEqual(splashWords({ ...waiting, retrying: true, stage: undefined }), {
    say: "Waiting for the station",
    detail: `${url} · retrying`,
  });
});
