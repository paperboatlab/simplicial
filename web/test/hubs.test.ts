// File › Open and Save as through the hubs: what the page's server says, as the kit's picker takes it.
import assert from "node:assert/strict";
import { test } from "node:test";
import {
  installPackage,
  listExamples,
  openExample,
  packagePlan,
  parseFlow,
  planAppReopen,
  runAppReopen,
  runningStations,
  stationIn,
  stem,
  toEntries,
  toHub,
  trashIn,
} from "../src/hubs.ts";
import { ownStation } from "../src/stations.ts";
import { hubTrouble, MISSING_FOLDER, NOT_A_HUB } from "@paperboatlab/ui/hub";

test("a served hub row becomes the kit's; a gone one says so", () => {
  assert.deepEqual(toHub({ id: "h", name: "lab", place: "dropbox", path: "~/Dropbox/lab", psf: 2, conflicts: 1 }), {
    id: "h",
    name: "lab",
    place: "dropbox",
    path: "~/Dropbox/lab",
    conflicts: 1,
  });
  const gone = toHub({ id: "g", name: "gone", place: "somewhere-new", path: "/x", missing: true });
  assert.equal(gone.place, "local");
  assert.equal(gone.missing, true);
});

test("a hub that can't be used keeps why: not a hub, or a hub.toml that can't be read", () => {
  const folder = toHub({ id: "f", name: "plain", path: "/p", missing: true, notHub: true });
  assert.deepEqual([folder.missing, folder.notHub, folder.problem], [true, true, undefined]);
  const broken = toHub({ id: "b", name: "odd", path: "/b", missing: true, problem: "hub.toml: line 2 is not valid" });
  assert.deepEqual([broken.missing, broken.notHub, broken.problem], [true, undefined, "hub.toml: line 2 is not valid"]);
  assert.equal(hubTrouble(folder), NOT_A_HUB);
  assert.equal(hubTrouble(broken), "hub.toml: line 2 is not valid");
  assert.equal(hubTrouble(toHub({ id: "g", name: "gone", path: "/g", missing: true })), MISSING_FOLDER);
  assert.equal(hubTrouble(toHub({ id: "h", name: "lab", path: "/l", psf: 1 })), null);
});

test("the server's rows become the tree's entries", () => {
  assert.deepEqual(
    toEntries([
      { path: "p", kind: "folder" },
      { path: "p/a.psf", kind: "file" },
    ]),
    [
      { path: "p", kind: "folder", name: "p", depth: 0 },
      { path: "p/a.psf", kind: "file", name: "a.psf", depth: 1 },
    ],
  );
  // the fields the nested picker reads ride along
  const [flowRow] = toEntries([
    { path: "f/a.psf", kind: "file", station: { name: "rig" }, parent: null, warn: "rig not found" },
  ]);
  assert.equal(flowRow.parent, null);
  assert.equal(flowRow.warn, "rig not found");
  const [pst] = toEntries([{ path: "s/rig.pst", kind: "file", station: { name: "rig", version: "0.2.0" } }]);
  assert.equal(pst.badge, "0.2.0", "a station shows its version");
});

test("a flow file opens; anything else says why", () => {
  const f = parseFlow(JSON.stringify({ paperboat: 0, station: "pendulum", flow: { nodes: [], edges: [] } }));
  assert.equal(f.station, "pendulum"); // format 0
  assert.throws(() => parseFlow("nope"), /not JSON/);
  assert.throws(() => parseFlow("{}"), /isn't a flow file/);
  assert.throws(
    () => parseFlow(JSON.stringify({ paperboat: 2, station: { name: "x" }, flow: {} })),
    /newer Simplicial/,
  );
  assert.throws(() => parseFlow(JSON.stringify({ paperboat: 0, station: "x" })), /flow must be an object/);
  assert.equal(stem("projects/pendulum/pendulum.psf"), "pendulum");
});

test("a station on record without a name of its own is this Simplicial's, by its port", async () => {
  const real = globalThis.fetch;
  try {
    // what an older station host's station was listed as: the name its folder has, and none of its own
    globalThis.fetch = (async () =>
      Response.json([{ name: "motor-rig", engine: "", domain: "motor-rig", port: 51301 }])) as typeof fetch;
    assert.deepEqual(await runningStations(), [{ engine: "motor-rig", port: 51301 }]);
    assert.equal(await ownStation("ws://localhost:51301"), true);
    assert.equal(await ownStation("ws://localhost:51302"), false);
    globalThis.fetch = (async () => Response.json([{ engine: "", port: 51301 }])) as typeof fetch;
    assert.equal(await ownStation("ws://localhost:51301"), true);
  } finally {
    globalThis.fetch = real;
  }
});

test("Open example: the server's list (none when it fails), and open posts the id from the page", async () => {
  const real = globalThis.fetch;
  const asked: [string, RequestInit | undefined][] = [];
  const ex = {
    id: "simplicial/09-modular-synth-cpp",
    app: "simplicial",
    kind: "simplicial",
    name: "09 Modular Synth",
    description: "",
    path: "/x",
  };
  try {
    globalThis.fetch = (async (url: string, init?: RequestInit) => {
      asked.push([url, init]);
      return url.includes("open")
        ? new Response("simplicial is not installed\n", { status: 502 })
        : Response.json([ex]);
    }) as typeof fetch;
    assert.deepEqual(await listExamples(), [ex]);
    await assert.rejects(openExample(ex.id), /simplicial is not installed/);
    assert.equal(asked[1][0], "/__paperboat/example/open?id=simplicial%2F09-modular-synth-cpp");
    assert.equal(asked[1][1]?.method, "POST");
    assert.equal(new Headers(asked[1][1]?.headers).get("X-Paperboat-Page"), "1");
    globalThis.fetch = (async () => {
      throw new Error("no server");
    }) as typeof fetch;
    assert.deepEqual(await listExamples(), []);
  } finally {
    globalThis.fetch = real;
  }
});

test("Update and open routes: needs_app from 409, version/reopen on package plan and install, app reopen dry/run", async () => {
  const real = globalThis.fetch;
  const asked: [string, RequestInit | undefined][] = [];
  const needsApp = {
    app: "simplicial",
    label: "Simplicial",
    needed: "0.20.0",
    have: "0.19.0",
    action: "update",
    example: "Motor rig",
  };
  try {
    globalThis.fetch = (async (url: string, init?: RequestInit) => {
      asked.push([url, init]);
      if (url.startsWith("/__paperboat/example/open")) {
        return Response.json({ error: "needs newer app", needs_app: needsApp }, { status: 409 });
      }
      if (url.startsWith("/__paperboat/package/install?") && url.includes("id=")) {
        return Response.json({ state: "done", line: "", error: "" });
      }
      if (url.startsWith("/__paperboat/package/install?")) {
        return Response.json({ id: 7 }, { status: 202 });
      }
      return Response.json({ ends: [{ words: "2 people are in Lab; what runs there ends" }] });
    }) as typeof fetch;
    await assert.rejects(openExample("Rigs/Motor"), (e: Error & { needs_app?: unknown }) => {
      assert.deepEqual(e.needs_app, needsApp);
      return true;
    });
    await packagePlan("control", "0.3.1", { reopen: true });
    await installPackage("control", "0.3.1", undefined, { reopen: true });
    await planAppReopen("update", "simplicial");
    await runAppReopen("update", "simplicial", "Rigs/Motor");
    assert.deepEqual(
      asked.map(([u]) => u),
      [
        "/__paperboat/example/open?id=Rigs%2FMotor",
        "/__paperboat/package/plan?package=control&version=0.3.1&reopen=1",
        "/__paperboat/package/install?package=control&version=0.3.1&reopen=1",
        "/__paperboat/package/install?id=7",
        "/__paperboat/app/reopen?action=update&app=simplicial&dry=1",
        "/__paperboat/app/reopen?action=update&app=simplicial&example=Rigs%2FMotor",
      ],
    );
    for (const [, init] of asked.filter((_, i) => i !== 3)) {
      assert.equal(init?.method, "POST");
      assert.equal(new Headers(init?.headers).get("X-Paperboat-Page"), "1");
    }
  } finally {
    globalThis.fetch = real;
  }
});

test("Files' Delete and the Trash ask the open hub's or folder's own routes, and a refusal says what it is", async () => {
  const real = globalThis.fetch;
  const asked: [string, string, unknown][] = [];
  let answer = () => Response.json({ id: "t1", path: "a.psf" });
  globalThis.fetch = (async (url: string, init?: RequestInit) => {
    asked.push([init?.method ?? "GET", url, init?.body && JSON.parse(String(init.body))]);
    return answer();
  }) as typeof fetch;
  try {
    const hub = trashIn({ hub: "furuta" }),
      folder = trashIn({ folder: "/lab" });
    await hub.list();
    await folder.put("a.psf", { size: 3 });
    await hub.restore("t1");
    await hub.purge("t1");
    await hub.empty();
    assert.deepEqual(asked, [
      ["GET", "/__paperboat/hub/trash?hub=furuta", undefined],
      ["POST", "/__paperboat/hub/trash?folder=%2Flab", { path: "a.psf", expect: { size: 3 } }],
      ["POST", "/__paperboat/hub/trash/restore?hub=furuta", { id: "t1" }],
      ["POST", "/__paperboat/hub/trash/delete?hub=furuta", { id: "t1" }],
      ["POST", "/__paperboat/hub/trash/empty?hub=furuta", {}],
    ]);
    for (const [status, reason] of [
      [403, "refused"],
      [404, "missing"],
      [409, "taken"],
      [410, "trash-gone"],
      [500, undefined],
    ] as const) {
      answer = () =>
        new Response("a.psf isn't there\n", { status, headers: { "X-Paperboat-Msg": "simplicial.msg.file-gone" } });
      await assert.rejects(hub.put("a.psf"), (e: Error & { reason?: string; msg?: string }) => {
        assert.deepEqual([e.message, e.reason, e.msg], ["a.psf isn't there", reason, "simplicial.msg.file-gone"]);
        return true;
      });
    }
  } finally {
    globalThis.fetch = real;
  }
});

test("settings: the flush sends the picks not yet written as a keepalive POST the page server takes", async () => {
  const { settingsIO } = await import("../src/hubs.ts");
  const sent: { url: string; init: RequestInit }[] = [];
  const was = globalThis.fetch;
  globalThis.fetch = (async (url: string, init: RequestInit) => {
    sent.push({ url, init });
    return new Response("{}");
  }) as typeof fetch;
  try {
    settingsIO.flush!({ theme: "dark" });
  } finally {
    globalThis.fetch = was;
  }
  assert.equal(sent.length, 1);
  assert.equal(sent[0].url, "/__paperboat/settings");
  assert.equal(sent[0].init.method, "POST");
  assert.equal(sent[0].init.keepalive, true, "outlives the page");
  assert.equal(new Headers(sent[0].init.headers).get("X-Paperboat-Page"), "1");
  assert.equal(sent[0].init.body, '{"theme":"dark"}');
});

test("the window's station in a hub is the copy it runs, not the newest of its name (#657)", async () => {
  const real = globalThis.fetch;
  const asked: string[] = [];
  const found = (where: string, path: string, port?: number) => ({ found: { where, path, name: "tiny", port } });
  try {
    globalThis.fetch = (async (url: string) => {
      const u = new URL(url, "http://page");
      asked.push(`${u.pathname.split("/").pop()} ${u.searchParams.get("path") ?? u.searchParams.get("name")}`);
      if (!u.pathname.endsWith("/find"))
        return Response.json([
          { path: "flows/loop.psf", kind: "file", station: { name: "tiny" }, parent: "a/tiny.pst" },
          { path: "a/tiny.pst", kind: "file", station: { name: "tiny" } },
          { path: "b/other.pst", kind: "file", station: { name: "other" } },
          { path: "b/tiny.pst", kind: "file", station: { name: "tiny" } },
        ]);
      const path = u.searchParams.get("path");
      if (u.searchParams.get("name") === "lone") return Response.json(found("running", "/elsewhere/lone", 51301));
      if (path === "flows/loop.psf") return Response.json(found("path", "a/tiny.pst"));
      return Response.json(
        path ? found("path", path, path === "b/tiny.pst" ? 51302 : undefined) : found("workspace", "a/tiny.pst"),
      );
    }) as typeof fetch;
    const hub = { hub: "furuta" };
    assert.equal((await stationIn(hub, { name: "tiny" }, 51302))?.path, "b/tiny.pst");
    assert.deepEqual(asked.splice(0), ["find tiny", "files null", "find b/tiny.pst"]);
    assert.equal(await stationIn(hub, { name: "tiny" }, 51303), null); // none of them runs there
    asked.length = 0;
    // a flow that says which one it is on, and a station that isn't in the hub: the first answer is the answer
    assert.equal(await stationIn(hub, { path: "flows/loop.psf" }, 51302), null);
    assert.equal(await stationIn(hub, { name: "lone" }, 51301), null);
    assert.deepEqual(asked, ["find flows/loop.psf", "find lone"]);
  } finally {
    globalThis.fetch = real;
  }
});

test("a new file is on the window's own package, whatever else has its name (#657)", async () => {
  const real = globalThis.fetch;
  const asked: string[] = [];
  try {
    globalThis.fetch = (async (url: string) => {
      const u = new URL(url, "http://page");
      asked.push(u.pathname.split("/").pop()!);
      if (u.pathname.endsWith("/find")) return Response.json({ missing: { name: "tiny" }, looked: [] });
      return Response.json([
        { path: "a/tiny.pst", kind: "file", station: { name: "tiny", sha256: "new" } },
        { path: "b/tiny.pst", kind: "file", station: { name: "tiny" } },
      ]);
    }) as typeof fetch;
    const hub = { hub: "furuta" };
    // the window's package: exported again since, and its station calls itself otherwise than the package
    const own = { where: "path" as const, path: "a/tiny.pst", name: "tiny", sha256: "old", port: 51302, at: hub };
    assert.deepEqual(await stationIn(hub, { name: "rig" }, 51302, own), own);
    assert.deepEqual(asked.splice(0), ["files"]);
    // not this window's, not of this hub, not there any more, and a flow's own Save: asked as before
    for (const other of [
      { ...own, port: 51303 },
      { ...own, at: { hub: "lab" } },
      { ...own, path: "gone/tiny.pst" },
    ])
      assert.equal(await stationIn(hub, { name: "tiny" }, 51302, other), null);
    assert.equal(await stationIn(hub, { path: "flows/loop.psf" }, 51302, own), null);
    assert.deepEqual(asked.splice(0), ["find", "find", "files", "find", "find"]);
  } finally {
    globalThis.fetch = real;
  }
});
