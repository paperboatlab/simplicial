// What the page says when a flow opens on its station, and its address across a station switch (stationLink.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import {
  apartNote,
  exampleFlow,
  exportedAgain,
  fromSearch,
  lookedList,
  movedNote,
  openedChanged,
  refOf,
  sameStationReference,
  sharedStation,
  sharedPackage,
  packCommand,
  unpackagedStation,
  otherWay,
  startOf,
  stationSearch,
  stationWhere,
  startedNote,
  told,
  toldApart,
  toSearch,
  versionNote,
} from "../src/stationLink.ts";
import type { Place } from "../src/hubs.ts";

const at = {
  where: "workspace" as const,
  path: "stations/cart-pole.pst",
  name: "cart-pole",
  version: "0.3.0",
  sha256: "b",
};
const misfit = { key: "variables.h_max", why: "cart-pole 0.3.0 has no variable h_max", part: {} };

test("E2: found elsewhere than its path says where, and that Save keeps it", () => {
  const n = movedNote("level-loop", { name: "cart-pole", path: "../cart-pole.pst" }, at);
  assert.equal(n?.title, "Opened level-loop on cart-pole");
  assert.match(
    n?.detail ?? "",
    /at stations\/cart-pole\.pst; the flow pointed to \.\.\/cart-pole\.pst\. Save keeps the new place/,
  );
  assert.deepEqual([n?.state, n?.act], ["done", "save"], "the note carries the Save key");
  assert.equal(movedNote("x", { name: "cart-pole", path: "a.pst" }, { ...at, where: "path" }), null);
  assert.equal(movedNote("x", { name: "cart-pole" }, at), null, "no path to have moved from");
});

test("E3 and E4: another version, a changed station, changes that don't fit", () => {
  assert.equal(
    versionNote("level-loop", { name: "cart-pole", version: "0.2.0" }, at, [])?.title,
    "cart-pole is 0.3.0; level-loop was made on 0.2.0",
  );
  assert.equal(
    versionNote("level-loop", { name: "cart-pole", version: "0.3.0", sha256: "a" }, at, [])?.title,
    "cart-pole 0.3.0 changed since level-loop was saved",
  );
  const v = versionNote("level-loop", { name: "cart-pole", version: "0.2.0" }, at, [misfit, misfit]);
  assert.deepEqual(
    [v?.detail, v?.state, v?.act],
    ["2 of its changes don't fit.", "warning", "review"],
    "a warning in ink, with Review",
  );
  assert.equal(
    versionNote("level-loop", { name: "cart-pole", version: "0.2.0" }, at, [])?.act,
    undefined,
    "nothing to review",
  );
  assert.equal(
    versionNote("x", { name: "cart-pole", version: "0.3.0" }, at, [misfit])?.title,
    "1 change in x doesn't fit cart-pole 0.3.0",
  );
  assert.equal(versionNote("x", { name: "cart-pole", version: "0.3.0", sha256: "b" }, at, []), null);
  assert.match(apartNote("level-loop", "tank-rig", "tank-lab", "pump-rig").detail ?? "", /tank-rig stays in tank-lab/);
});

test("E1 lists where it looked, a plain folder as a folder", () => {
  const looked: Parameters<typeof lookedList>[0] = {
    missing: { name: "x" },
    looked: [{ where: "path", at: "../x.pst" }, { where: "workspace" }, { where: "installed" }, { where: "running" }],
  };
  assert.deepEqual(lookedList(looked, { kind: "hub", name: "tank-lab" }), [
    ["../x.pst", "the flow's path"],
    ["tank-lab", "the hub"],
    ["installed stations", "yours and the examples"],
    ["running stations", "on this computer"],
  ]);
  assert.deepEqual(lookedList(looked, { kind: "folder", name: "motor-bench" })[1], ["motor-bench", "the folder"]);
  assert.deepEqual(lookedList(looked, { kind: "folder" })[1], ["the folder", "the folder"]);
});

test("two stations in one sentence are told apart: by name, else by version, else by place", () => {
  const older = told(at),
    newer = told({ ...at, version: "0.4.0" });
  assert.deepEqual(toldApart(older, { name: "tank" }), ["cart-pole", "tank"]);
  assert.deepEqual(toldApart(older, newer), ["cart-pole 0.3.0", "cart-pole 0.4.0"]);
  assert.deepEqual(toldApart(older, told({ ...at, path: "bench/cart-pole.pst" })), [
    "cart-pole 0.3.0 (stations/cart-pole.pst)",
    "cart-pole 0.3.0 (bench/cart-pole.pst)",
  ]);
  assert.deepEqual(toldApart(told(at, "tank-lab"), told(at, "pump-rig")), [
    "cart-pole 0.3.0 (stations/cart-pole.pst in tank-lab)",
    "cart-pole 0.3.0 (stations/cart-pole.pst in pump-rig)",
  ]);
  // no version to tell them by: where each is
  assert.deepEqual(toldApart(older, told({ ...at, version: undefined, where: "installed" })), [
    "cart-pole 0.3.0 (stations/cart-pole.pst)",
    "cart-pole (installed)",
  ]);
  assert.deepEqual(toldApart({ name: "cart-pole" }, older), ["cart-pole", "cart-pole 0.3.0 (stations/cart-pole.pst)"]);
});

test("the window's own station exported again is the one it works on; another file, place or name is another", () => {
  const home = { ...at, port: 51302, at: { hub: "h1" } },
    file = { name: at.name, path: at.path };
  assert.equal(exportedAgain(home, 51302, file, { hub: "h1" }), true);
  assert.equal(exportedAgain(home, 51303, file, { hub: "h1" }), false, "the window runs another");
  assert.equal(exportedAgain(home, 51302, { ...file, path: "bench/cart-pole.pst" }, { hub: "h1" }), false);
  assert.equal(exportedAgain(home, 51302, { ...file, name: "tank" }, { hub: "h1" }), false);
  assert.equal(exportedAgain(home, 51302, file, { hub: "h2" }), false);
  assert.equal(exportedAgain({ ...at, port: 51302 }, 51302, file, { hub: "h1" }), false, "of no hub or folder");
  assert.equal(exportedAgain(null, 51302, file, { hub: "h1" }), false);
});

test("what starts a found station", () => {
  assert.deepEqual(startOf(at, { hub: "h1" }), { hub: "h1", path: "stations/cart-pole.pst" });
  assert.deepEqual(startOf({ ...at, where: "installed", path: "/x" }), { name: "cart-pole", version: "0.3.0" });
  assert.equal(startOf({ ...at, port: 51302 }, { hub: "h1" }), null, "it runs: nothing to start");
});

test("?open= survives the switch, with what started the station", () => {
  const s = toSearch(
    {
      station: "ws://localhost:51303",
      open: { hub: "h1", path: "flows/a:b.psf" },
      start: { hub: "h1", path: "s.pst" },
    },
    "station=ws://old&theme=dark",
  );
  assert.deepEqual(fromSearch(s), {
    station: "ws://localhost:51303",
    open: { hub: "h1", path: "flows/a:b.psf" },
    start: { hub: "h1", path: "s.pst" },
  });
  assert.match(s, /theme=dark/);
  // an example's window keeps its banner across a station switch (paperboat#75)
  const ex = "example=simplicial%2F09-modular-synth-cpp&name=09+Modular+Synth&to=%2Fhome%2Fme%2Fwork&cache=1";
  assert.equal(
    new URLSearchParams(toSearch({ station: "ws://localhost:51303" }, ex)).toString(),
    `${ex}&station=ws%3A%2F%2Flocalhost%3A51303`,
  );
  assert.deepEqual(fromSearch(toSearch({ open: { path: "a.psf" }, nostation: true, use: true })), {
    open: { path: "a.psf" },
    use: true,
    nostation: true,
  });
  assert.deepEqual(fromSearch("start=nope"), {});
  assert.deepEqual(fromSearch("open=flows%2Fa.psf"), { open: { path: "flows/a.psf" } }); // another app's bare path
});

test("an explicit station switch drops stale flow and start intent", () => {
  const search = stationSearch(
    "/h/current/simplicial/ws/station/51302",
    "open=h:old.psf&start=%7B%7D&use=1&nostation=1&theme=dark",
  );
  assert.deepEqual(Object.fromEntries(new URLSearchParams(search)), {
    theme: "dark",
    station: "/h/current/simplicial/ws/station/51302",
  });
});

// #263: a station whose engine name isn't its station.toml name. The window that opened on the flow starts it
// (?start=); that window, whose station still calls itself another name, must not start it again, nor offer to.
test("the window a switch started doesn't switch again when its station calls itself another name", () => {
  // the first window: opened on the file with no station yet, it switches
  assert.equal(otherWay({ auto: true, started: false }), "switch");
  // File › Open in a window on another station: asks first (E5)
  assert.equal(otherWay({ auto: false, started: false }), "ask");
  // the window the switch started (?start= and ?open=): the station says cpp-motor, the flow says motor
  const opening = fromSearch(
    `?${toSearch({ station: "ws://localhost:51303", open: { hub: "h", path: "a/motor.psf" }, start: { hub: "h", path: "motor.pst" } })}`,
  );
  const second = otherWay({ auto: !opening.start, started: !!opening.start });
  assert.notEqual(second, "switch", "would start another copy");
  assert.notEqual(second, "ask", "its Switch would start another copy");
  assert.equal(second, "started");
  const word = startedNote("motor", "motor", "cpp-motor");
  assert.match(word.text[0], /calls itself cpp-motor, not motor/);
});

// QA of Morph mode N2: Malachite's Open in Simplicial opens a window on the .psf with no station of its own; it switches
// to the station the flow points to (`use`), and the flow came up unsaved at once ("● tone · Simplicial"), so Back and
// close asked to save a flow nobody edited. Taken on the station it names, at its path, the flow is as it was saved.
test("a flow opened on the very station it names, at its path, isn't changed; another station or place makes it so", () => {
  const at: Place = { name: "scratchpad", where: "path", path: "scratchpad.pst" };
  const tone = { name: "scratchpad" };
  assert.equal(
    openedChanged({ use: true, made: tone, place: at, engine: "scratchpad" }),
    false,
    "a morph's Open in Simplicial",
  );
  assert.equal(openedChanged({ use: false, made: tone, place: at, engine: "scratchpad" }), false);
  assert.equal(
    openedChanged({ use: true, made: tone, place: { ...at, name: "cart-pole" }, engine: "cart-pole" }),
    true,
    "Use it: another station",
  );
  assert.equal(
    openedChanged({ use: true, made: tone, place: null, engine: "cart-pole" }),
    true,
    "Open on this station (#263)",
  );
  assert.equal(
    openedChanged({
      use: false,
      made: { name: "scratchpad", path: "old/scratchpad.pst" },
      place: { ...at, where: "workspace" },
      engine: "scratchpad",
    }),
    true,
    "found elsewhere than its path (E2): unsaved until saved",
  );
});

test("a flow's station header: the name, its version and sha256 when it has them, then the path when given", () => {
  const place = { where: "path", name: "cart", version: "0.2.0", sha256: "ab", path: "/h/cart.pst" } as Place;
  assert.deepEqual(refOf(place), { name: "cart", version: "0.2.0", sha256: "ab" });
  assert.deepEqual(Object.keys(refOf(place, "../cart.pst")), ["name", "version", "sha256", "path"]);
  assert.deepEqual(refOf({ name: "cart", version: "", sha256: undefined }, ""), { name: "cart", path: "" });
});

test("only an unqualified empty station ref maps to the shared scratchpad", () => {
  const empty = { name: "" };
  assert.deepEqual(sharedStation(empty), { name: "scratchpad" });
  for (const reference of [
    { name: "cart" },
    { name: "", path: "cart.pst" },
    { name: "", version: "1" },
    { name: "", sha256: "abc" },
    { name: "scratchpad", path: "station.pst" },
  ]) {
    assert.equal(sharedStation(reference), reference);
  }
});

test("Save preserves an exact station reference but refreshes a rebuilt or moved package", () => {
  const place: Place = {
    where: "path",
    name: "motor",
    version: "1",
    sha256: "b".repeat(64),
    path: "packages/motor.pst",
  };
  const exact = { name: "motor", version: "1", sha256: "b".repeat(64), path: "../packages/motor.pst" };
  assert.equal(sameStationReference(exact, place, "flows/rebuild.psf"), true);
  assert.equal(
    sameStationReference({ ...exact, sha256: "a".repeat(64) }, place, "flows/rebuild.psf"),
    false,
    "saving a PSF after a re-export writes its current digest",
  );
  assert.equal(
    sameStationReference({ ...exact, path: "../old/motor.pst" }, place, "flows/rebuild.psf"),
    false,
    "saving a PSF after a move writes its current relative path",
  );
  assert.equal(sameStationReference({ name: "scratchpad" }, { name: "scratchpad", path: "" } as Place, "f.psf"), true);
  assert.equal(
    sameStationReference(
      { name: "scratchpad" },
      { where: "path", name: "scratchpad", version: "1", sha256: "a".repeat(64), path: "scratchpad.pst" },
      "f.psf",
    ),
    false,
    "the bare scratchpad reference never matches a package namesake",
  );
  const folder = { where: "path" as const, name: "development", version: "1", path: "stations/development" };
  assert.equal(
    sameStationReference(
      { name: "development", version: "1", path: "../stations/development" },
      folder,
      "flows/local.psf",
    ),
    true,
  );
  assert.equal(
    sameStationReference({ name: "development", version: "1", path: "../old/development" }, folder, "flows/local.psf"),
    false,
  );
});

test("a station that is the opened folder or hub itself: its flows point to it, and its page says where it is", () => {
  const itself = { where: "path" as const, name: "furuta", version: "1", path: "." };
  const ref = (path: string) => ({ name: "furuta", version: "1", path });
  assert.equal(sameStationReference(ref(".."), itself, "flows/swing-up.psf"), true);
  assert.equal(sameStationReference(ref("."), itself, "swing-up.psf"), true);
  assert.equal(sameStationReference(ref("../stations/furuta"), itself, "flows/swing-up.psf"), false);
  const note = movedNote("swing-up", ref("../stations/furuta"), { ...itself, where: "workspace" });
  assert.match(note?.detail ?? "", /at the top of its folder; the flow pointed to \.\.\/stations\/furuta/);
  const hubName = (id: string) => (id === "furuta" ? "Furuta Lab" : id);
  assert.equal(stationWhere({ ...itself, at: { folder: "/work/furuta" } }, hubName), "/work/furuta");
  assert.equal(stationWhere({ ...itself, at: { hub: "furuta" } }, hubName), "Furuta Lab");
  const inside = { ...itself, path: "stations/furuta.pst" };
  assert.equal(stationWhere({ ...inside, at: { folder: "/work" } }, hubName), "/work/stations/furuta.pst");
  assert.equal(stationWhere({ ...inside, at: { hub: "furuta" } }, hubName), "stations/furuta.pst");
});

test("guest package discovery requires a matching visible station", () => {
  const station = { name: "motor", version: "1", sha256: "a".repeat(64) };
  const path = "models/test.pst";
  const rows = [{ kind: "file" as const, path, station }];
  assert.deepEqual(sharedPackage(station, path, rows), { found: { where: "path", path, ...station } });
  assert.deepEqual(sharedPackage(station, undefined, rows), { found: { where: "path", path, ...station } });
  assert.equal(sharedPackage({ name: station.name, version: station.version }, undefined, rows), null);
  assert.equal(sharedPackage(station, path, []), null);
  assert.equal(sharedPackage(station, "other.pst", rows), null);
  for (const change of [{ name: "other" }, { version: "2" }, { sha256: "b".repeat(64) }])
    assert.equal(sharedPackage({ ...station, ...change }, path, rows), null);
  assert.equal(
    sharedPackage(station, undefined, [...rows, { kind: "file", path: "other/motor.pst", station: { ...station } }]),
    null,
    "an unqualified same-name reference must not choose one of several packages",
  );
  assert.equal(
    sharedPackage(station, "models/test.pst", [{ kind: "file", path, station: { ...station, sha256: undefined } }]),
    null,
    "the visible package digest is required",
  );
});

test("a rebuilt package at the saved path resolves as changed, while a stale unqualified hash stays safe", () => {
  const old = { name: "motor", version: "1", sha256: "a".repeat(64), path: "models/test.pst" };
  const rebuilt = {
    kind: "file" as const,
    path: "models/test.pst",
    station: { name: old.name, version: old.version, sha256: "b".repeat(64) },
  };
  assert.equal(sharedPackage(old, old.path, [rebuilt]), null, "save validation still requires the exact package");
  assert.deepEqual(sharedPackage(old, old.path, [rebuilt], true), {
    found: { where: "path", path: old.path, ...rebuilt.station },
  });
  assert.deepEqual(sharedPackage({ ...old, path: undefined }, undefined, [rebuilt], true), {
    found: { where: "path", path: old.path, ...rebuilt.station },
  });
  const exact = sharedPackage(
    { ...old, path: undefined },
    undefined,
    [
      { ...rebuilt, path: "models/one.pst" },
      { ...rebuilt, path: "models/two.pst", station: { ...rebuilt.station, sha256: old.sha256 } },
    ],
    true,
  );
  assert.ok(exact && "found" in exact);
  assert.equal(exact.found.path, "models/two.pst", "the saved digest still selects one of two same-name packages");
  assert.equal(
    sharedPackage({ ...old, path: undefined }, undefined, [rebuilt, { ...rebuilt, path: "other/motor.pst" }], true),
    null,
    "same-name rebuilt exports remain ambiguous without a path",
  );
});

test("an explicit PSF path follows its same-name package across a version change", () => {
  const saved = { name: "motor", version: "1", sha256: "a".repeat(64), path: "../stations/motor.pst" };
  const row = {
    kind: "file" as const,
    path: "stations/motor.pst",
    station: { name: "motor", version: "2", sha256: "b".repeat(64) },
  };
  assert.deepEqual(sharedPackage(saved, "stations/motor.pst", [row], true), {
    found: { where: "path", path: row.path, ...row.station },
  });
  assert.deepEqual(
    sharedPackage(saved, "stations/other.pst", [row], true),
    { found: { where: "path", path: row.path, ...row.station } },
    "a stale path falls back to a unique same-name package in the hub",
  );
  assert.equal(
    sharedPackage(saved, "stations/motor.pst", [{ ...row, station: { ...row.station, name: "other" } }], true),
    null,
    "a replaced path with another station identity is never opened silently",
  );
  assert.deepEqual(
    sharedPackage(saved, undefined, [row], true),
    {
      found: { where: "path", path: row.path, ...row.station },
    },
    "a moved package can still be found by its unique station identity",
  );
  assert.deepEqual(
    sharedPackage(saved, "old/stations/motor.pst", [row], true),
    { found: { where: "path", path: row.path, ...row.station } },
    "a stale in-hub path falls back only to one unambiguous same-name package",
  );
});

test("a flow that points to an unpackaged station of a shared hub says which", () => {
  const rows = [
    { path: "stations/furuta", kind: "folder" as const },
    { path: "stations/furuta/station.toml", kind: "file" as const },
  ];
  assert.equal(unpackagedStation("flows/a.psf", "../stations/furuta", rows), "stations/furuta");
  assert.equal(unpackagedStation("stations/furuta/a.psf", ".", rows), "stations/furuta");
  assert.equal(unpackagedStation("flows/a.psf", "../stations/cart", rows), undefined); // nothing there: not found
  assert.equal(unpackagedStation("flows/a.psf", undefined, rows), undefined);
  assert.equal(unpackagedStation("flows/a.psf", "..", rows), undefined); // the hub is no station
});

test("a hub that is one unpackaged station: its own flows point to it, a place above the hub doesn't", () => {
  const rows = [{ path: "station.toml", kind: "file" as const }];
  assert.equal(unpackagedStation("swing.psf", ".", rows), ".");
  assert.equal(unpackagedStation("swing.psf", "", rows), ".");
  assert.equal(unpackagedStation("flows/swing.psf", "..", rows), ".");
  assert.equal(unpackagedStation("flows/swing.psf", "../.", rows), ".");
  assert.equal(unpackagedStation("swing.psf", "..", rows), undefined);
  assert.equal(unpackagedStation("flows/swing.psf", "../..", rows), undefined);
  assert.equal(unpackagedStation("swing.psf", "/elsewhere", rows), undefined);
});

test("the command that shares an unpackaged station: its path as one word, and only where there is a C++ module", () => {
  const cpp = (folder: string) => [{ path: folder === "." ? "main.cpp" : `${folder}/main.cpp`, kind: "file" as const }];
  const command = (folder: string) => packCommand(folder, cpp(folder));
  assert.equal(command("stations/furuta"), "paperboat pack stations/furuta");
  assert.equal(command("."), "paperboat pack .");
  assert.equal(command("My stations/furuta (2)"), 'paperboat pack "My stations/furuta (2)"');
  assert.equal(command("it's"), `paperboat pack "it's"`);
  assert.equal(command("$HOME and it's"), "paperboat pack '$HOME and it'\\''s'");
  assert.equal(command("-x"), "paperboat pack ./-x");
  assert.equal(packCommand("stations/py", [{ path: "stations/py/main.py", kind: "file" }]), undefined);
});

test("an example opens the flow its example.toml names, else its first", () => {
  const paths = ["README.md", "example.toml", "flows/a.psf", "1-pid.psf", "2-cascade.psf"];
  assert.equal(exampleFlow(paths, ""), "1-pid.psf");
  assert.equal(
    exampleFlow(paths, 'run = ["python3", "run.py", "2-cascade.psf"]\nrun = ["x", "1-pid.psf"]\n'),
    "2-cascade.psf",
  );
  assert.equal(exampleFlow(paths, "flow = 'flows/a.psf'\n"), "flows/a.psf");
  // a comment names none, nor a flow that isn't there
  assert.equal(
    exampleFlow(paths, '# was "2-cascade.psf"\ndescription = "like gone.psf"\nrun = ["gone.psf"]\n'),
    "1-pid.psf",
  );
  assert.equal(exampleFlow(["example.toml", "flows/b.psf", "flows/c.psf"], ""), "flows/b.psf");
  assert.equal(exampleFlow(["example.toml", "pendulum.pst"], ""), undefined);
});
