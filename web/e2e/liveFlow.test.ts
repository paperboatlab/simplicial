import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import {
  missing,
  port,
  removeTemp,
  spawnServer,
  stopAll,
  tempDir,
  testEnv,
  waitFor,
  waitForServer,
} from "./harness.ts";
import {
  KEPT_BEFORE,
  annotated,
  ask,
  autosave,
  binding,
  button,
  displays,
  draft,
  draftDocument,
  duringSave,
  fileReply,
  initial,
  keptKey,
  left,
  linked,
  live,
  masked,
  move,
  node,
  ordinary,
  pair,
  pairFlow,
  rename,
  run,
  restoreDraft,
  row,
  save,
  servers,
  setValue,
  subsystem,
  windows,
  within,
  taken,
  watchVanished,
} from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";
import { HOST, skip as noStation } from "./stationFixture.ts";

async function open(p: Page, url: string) {
  await p.goto(url);
  await node(p, "n").waitFor();
  await taken(p);
  await p.getByRole("button", { name: "Edit live", exact: true }).click();
}

test("two windows on a saved hub flow share edits through the page server", {
  skip: missing,
  timeout: 180000,
}, async (t) => {
  const { a, b, file, disk, at, url, errors, fresh, web, second, base, headers, server, kids, folder, other, env } =
    await windows(t, initial);
  try {
    await Promise.all([open(a, url), open(b, url)]);
    await Promise.all([live(a, 2), live(b, 2)]);
    const post = (q: string, body: unknown, h: HeadersInit = headers) =>
      ask(`${base}/__paperboat/hub/live?${q}`, { method: "POST", headers: h, body: JSON.stringify(body) });
    const target = "hub=one&path=same.psf";
    const join = { route: "join", window: "test" };
    assert.equal((await post(target, join, {})).status, 403);
    assert.equal((await post("hub=two&path=same.psf", join)).status, 403);
    assert.equal((await post("hub=one&path=../two/same.psf", join)).status, 403);
    assert.equal((await post(target, join, { ...headers, "X-Paperboat-Server": "stale" })).status, 409);
    assert.equal(
      (await ask(`${base}/__paperboat/hub/file?${target}`, { method: "POST", headers, body: "{}" })).status,
      409,
    );

    // Hold the first window's POST until the other writes: a forced
    // stale base, independent of browser timing.
    let release!: () => void;
    const held = new Promise<void>((ok) => {
      release = ok;
    });
    const route = "**/__paperboat/hub/live?*";
    await a.route(route, async (r) => {
      if (r.request().postDataJSON().steps?.length) await held;
      await r.continue();
    });
    const first = a.waitForRequest((r) => r.url().includes("/hub/live?") && r.postDataJSON().steps?.length);
    const viewport = (p: Page) =>
      p.locator(".pg-flow .react-flow__viewport").evaluate((el) => (el as HTMLElement).style.transform);
    const camera = await viewport(a);
    await move(a, "n", 70);
    const original = await first;
    await setValue(b, "n", "19");
    await waitFor("the peer's parameter", () => at("n").params?.value === 19);
    release();
    await waitFor("the rebased move", () => at("n").pos![0] > 0);
    await a.unroute(route);
    await Promise.all([live(a, 2), live(b, 2)]);
    assert.equal(await viewport(a), camera);
    assert.equal(at("n").comment, "stays");
    assert.equal(at("n").params?.value, 19);
    assert.equal(await node(b, "n").evaluate((n) => n.classList.contains("selected")), false);
    await a.keyboard.press(shortcut("z"));
    await waitFor("local undo", () => at("n").pos![0] === 0);
    assert.equal(at("n").params?.value, 19);
    assert.equal((await post(target, original.postDataJSON())).status, 409);
    const malformed = original.postDataJSON();
    malformed.version = (
      await (await post(target, { route: "here", window: malformed.window, session: malformed.session })).json()
    ).version;
    const snapshot = { flow: disk().flow, variables: disk().variables };
    malformed.steps = [{ before: snapshot, after: { ...snapshot, flow: { ...snapshot.flow, nodes: [] } } }];
    assert.equal((await post(target, malformed)).status, 422);
    assert.equal(at("n").pos![0], 0);
    t.diagnostic("Ordered move and parameter change, local undo and stale delivery verified on disk.");

    await run(a);
    // both windows show the flow: the second watches the first's run
    await b.locator(".run-status.status-done").waitFor();
    await run(b);
    for (const p of [a, b])
      await waitFor("the merged parameter used by the run", async () =>
        (await p.locator(".display output").allTextContents()).includes("19"),
      );
    await a.keyboard.press("Alt+2");
    await b.keyboard.press("Alt+2");
    t.diagnostic("Separate station runs finished.");

    fs.chmodSync(file, 0o444);
    await move(a, "m", 48);
    await a.getByText("Not saved · retrying", { exact: true }).waitFor();
    assert.equal(at("m").pos![0], 0);
    assert.equal(await a.evaluate(() => Object.keys(sessionStorage).some((key) => key.includes("live-flow"))), true);
    fs.chmodSync(file, 0o644);
    await waitFor("the failed write to retry", () => at("m").pos![0] > 0);
    await live(a, 2);

    await a.route(route, (r) => r.abort());
    await move(a, "m", 47);
    await a.getByText("Not saved · retrying", { exact: true }).waitFor();
    const savedX = at("m").pos![0];
    await a.unroute(route);
    await waitFor("reconnect", () => at("m").pos![0] > savedX);
    await live(a, 2);
    t.diagnostic("A refused write and a disconnected edit both survived retry.");

    // A reply lost *after* the durable write is distinct from a network
    // outage before it. Rejoin must acknowledge the prefix exactly once.
    await setValue(a, "m", "8");
    await node(b, "m").getByText("8", { exact: true }).waitFor();
    await live(a, 2);
    let lose!: () => void;
    const reply = new Promise<void>((ok) => {
      lose = ok;
    });
    let dropped = false;
    await a.route(route, async (r) => {
      if (!dropped && r.request().postDataJSON().steps?.length) {
        const response = await r.fetch();
        assert.equal(response.status(), 200);
        dropped = true;
        await reply;
        await r.abort();
      } else await r.continue();
    });
    const positionX = (id: string) => {
      const pos = at(id).pos;
      assert.ok(pos);
      return pos[0];
    };
    const wasX = positionX("n");
    await move(a, "n", 50);
    await waitFor("the move to reach disk", () => dropped);
    // Keep an unsent local edit behind the missing receipt. Both peer
    // edits must count, even though their combined effect is invisible.
    const displayX = positionX("d");
    await move(a, "d", 45);
    await setValue(b, "m", "9");
    await waitFor("first peer value", () => at("m").params?.value === 9);
    await setValue(b, "m", "8");
    await waitFor("restored peer value", () => at("m").params?.value === 8);
    const missed = a.waitForResponse((r) => r.url().includes("/hub/live?") && r.status() === 409);
    lose();
    const interval = (await (await missed).json()).steps;
    assert.equal(interval.length, 3);
    assert.equal(interval[0].by, original.postDataJSON().window);
    assert.ok(interval.slice(1).every((s: { by: string }) => s.by !== interval[0].by));
    await waitFor("rebased unsent move", () => positionX("d") > displayX);
    await live(a, 2);
    await a.unroute(route);
    const saved = positionX("n");
    assert.ok(saved > wasX);
    await a.keyboard.press(shortcut("z"));
    await waitFor("undo unsent move", () => positionX("d") === displayX);
    await a.keyboard.press(shortcut("z"));
    await waitFor("undo once after the dropped acknowledgement", () => positionX("n") === wasX);
    await a.keyboard.press(shortcut("z"));
    await waitFor("an older independent undo", () => positionX("m") === savedX || at("m").params?.value !== 8);
    assert.equal(at("m").params?.value, 8);
    assert.equal(positionX("m"), savedX);
    t.diagnostic("The lost receipt, unsent move and older independent undo preserved the peer's restored value.");

    const c = await fresh();
    await open(c, url.replace(String(web), String(second)).replace("one:same", "two:same"));
    await live(c, 1);
    await live(a, 2);
    await setValue(c, "n", "25");
    const otherFile = path.join(other, "same.psf");
    await waitFor(
      "second hub edit",
      () => JSON.parse(fs.readFileSync(otherFile, "utf8")).flow.nodes[0].params.value === 25,
    );
    assert.equal(at("n").params?.value, 19);
    await live(c, 1);
    await c.keyboard.press(shortcut("w"));
    await c.locator(".pcol").waitFor({ state: "hidden" });
    assert.equal(new URL(c.url()).searchParams.has("open"), false);
    await waitFor("window left the live flow", async () => {
      const r = await ask(`http://127.0.0.1:${second}/__paperboat/hub/file?hub=two&path=same.psf&compare=1`, {
        method: "POST",
        headers,
        body: JSON.stringify({ before: initial, text: "{}" }),
      });
      return r.status === 409 && (await r.text()).includes("changed on disk");
    });
    assert.equal(JSON.parse(fs.readFileSync(otherFile, "utf8")).flow.nodes[0].params.value, 25);
    await c.context().close();

    // Server identity changes require reopening, never a request sent to
    // a replacement server under the old identity.
    fs.chmodSync(file, 0o444);
    await move(a, "n", 40);
    await a.getByText("Not saved · retrying", { exact: true }).waitFor();
    assert.equal(at("n").pos![0], wasX);
    await stopAll([server]);
    fs.chmodSync(file, 0o644);
    kids.push(spawnServer(web, folder, env));
    await waitForServer(web);
    await a.reload();
    await node(a, "n").waitFor();
    await taken(a);
    await a.getByRole("button", { name: "Recover live draft", exact: true }).click();
    await live(a, 1);
    await waitFor("the tab's draft to recover on restart", () => at("n").pos![0] > wasX);
    await open(b, url);
    await Promise.all([live(a, 2), live(b, 2)]);
    assert.equal(at("n").params?.value, 19);
    assert.equal(await a.evaluate(() => Object.keys(sessionStorage).some((key) => key.includes("live-flow"))), false);
    t.diagnostic("Independent hub with the same filename and recovery across a server restart verified.");

    await a.getByRole("button", { name: "Add block", exact: true }).click();
    await a.getByLabel("Search blocks").fill("sine");
    await a.locator(".tk-block[aria-selected=true] b").getByText("Sine", { exact: true }).waitFor();
    await a.keyboard.press("Enter");
    await waitFor("addition", () => disk().flow.nodes.length === 5);
    const added = disk().flow.nodes.find((n) => n.type === "sine")!;
    await node(b, added.id).waitFor();
    await node(b, added.id).click();
    await b.keyboard.press("Delete");
    await waitFor("delete", () => disk().flow.nodes.length === 4);
    await node(a, added.id).waitFor({ state: "detached" });

    const wire = a.locator(".pg-flow .wire-hit").first();
    const [x, y] = await wire.evaluate((el: SVGPathElement) => {
      const pt = el.getPointAtLength(el.getTotalLength() / 2);
      const screen = new DOMPoint(pt.x, pt.y).matrixTransform(el.getScreenCTM()!);
      return [screen.x, screen.y];
    });
    await a.mouse.click(x, y);
    await a.keyboard.press("Delete");
    await waitFor("disconnect", () => disk().flow.edges.length === 1);
    await waitFor("peer disconnect", async () => (await b.locator(".pg-flow .wire-hit").count()) === 1);
    const lost = initial.flow.edges.find((e) => e.from[0] !== disk().flow.edges[0].from[0])!;
    const handle = (p: Page, pair: string[]) => node(p, pair[0]).locator(`[data-handleid="${pair[1]}"]`).first();
    await handle(a, lost.from).dragTo(handle(a, lost.to), { force: true });
    await waitFor("connect", () => disk().flow.edges.length === 2);
    await waitFor("peer wire", async () => (await b.locator(".pg-flow .wire-hit").count()) === 2);
    await node(b, lost.from[0]).locator(".plate").click();
    await b.keyboard.press("Delete");
    await waitFor("incident wire removed", () => disk().flow.edges.length === 1 && !at(lost.from[0]));
    assert.ok(disk().flow.edges.every((e) => at(e.from[0]) && at(e.to[0])));
    assert.deepEqual(disk().variables, initial.variables);
    assert.deepEqual(disk().run, initial.run);
    assert.deepEqual(disk().ui, initial.ui);
    assert.equal(JSON.parse(fs.readFileSync(otherFile, "utf8")).flow.nodes[0].params.value, 25);
    t.diagnostic("Add, delete, disconnect, connect, cascading delete, isolation and metadata verified.");
    await node(a, lost.from[0]).waitFor({ state: "detached" });
    // The other ordering: an unconfirmed connection races a peer's
    // deletion. The draft stays available but the connection can't land.
    const last = disk().flow.edges[0];
    const remaining = a.locator(".pg-flow .wire-hit").first();
    const point = await remaining.evaluate((el: SVGPathElement) => {
      const pt = el.getPointAtLength(el.getTotalLength() / 2);
      const screen = new DOMPoint(pt.x, pt.y).matrixTransform(el.getScreenCTM()!);
      return [screen.x, screen.y];
    });
    await a.mouse.click(point[0], point[1]);
    await a.keyboard.press("Delete");
    await waitFor("last wire removed", () => disk().flow.edges.length === 0);
    await b.locator(".pg-flow .wire-hit").waitFor({ state: "detached" });
    let unblock!: () => void;
    const wait = new Promise<void>((ok) => {
      unblock = ok;
    });
    await a.route(route, async (r) => {
      if (r.request().postDataJSON().steps?.length) await wait;
      await r.continue();
    });
    const attempted = a.waitForRequest((r) => r.url().includes("/hub/live?") && r.postDataJSON().steps?.length);
    await handle(a, last.from).dragTo(handle(a, last.to), { force: true });
    await attempted;
    await node(b, last.from[0]).locator(".plate").click();
    await b.keyboard.press("Delete");
    await waitFor("delete wins", () => !at(last.from[0]));
    unblock();
    await a.getByText("Live conflict", { exact: true }).waitFor();
    assert.equal(await a.evaluate(() => Object.keys(sessionStorage).some((key) => key.includes("live-flow"))), true);
    assert.equal(disk().flow.edges.length, 0);
    assert.equal(disk().flow.nodes.length, 2);
    const external = { ...disk(), run: { duration: 123 } };
    fs.writeFileSync(file, JSON.stringify(external));
    await b.getByText("Live conflict", { exact: true }).waitFor();
    assert.deepEqual(disk(), external);
    t.diagnostic("A stale connection was rejected, the draft retained and external changes left intact.");
    assert.deepEqual(errors, []);
  } catch (error) {
    for (const p of [a, b])
      t.diagnostic(
        await p
          .locator("body")
          .innerText()
          .then((s) => s.slice(0, 560))
          .catch(() => "closed"),
      );
    t.diagnostic(JSON.stringify({ errors, graph: disk().flow }));
    throw error;
  }
});

test("a peer advancing between reopen and recovery cannot replace a refused draft", { skip: missing }, async (t) => {
  const { a, b, file, disk, at } = await pair(t);
  fs.chmodSync(file, 0o444);
  await setValue(a, "x", "87");
  await button(a, "Not saved · retrying").waitFor();
  const refused = await draft(a);
  assert.ok(refused);
  const document = JSON.parse(refused).document;
  assert.equal(document.flow.nodes[0].params.value, 87);
  assert.deepEqual(disk(), pairFlow);
  const reopen = async () => {
    await a.reload();
    await button(a, "Recover live draft").waitFor();
    await taken(a);
    assert.equal(await draft(a), refused);
  };
  await reopen();
  fs.chmodSync(file, 0o644);
  await setValue(b, "y", "73");
  await waitFor("peer save", () => at("y").params?.value === 73);
  const peer = disk();
  assert.equal(at("x").params?.value, 12);
  for (let attempt = 0; attempt < 2; attempt++) {
    await a.evaluate(() => {
      new MutationObserver(() => {
        if (/Live · saved/.test(document.body.textContent ?? "")) document.body.dataset.saidSaved = "yes";
      }).observe(document.body, { childList: true, subtree: true, characterData: true });
    });
    await button(a, "Recover live draft").click();
    await button(a, "Live conflict").waitFor();
    assert.equal(await a.locator("body").getAttribute("data-said-saved"), null);
    assert.equal(await draft(a), refused);
    await node(a, "x").getByText("87", { exact: true }).waitFor();
    assert.equal(await a.locator(".pg-flow .dirty").count(), 1);
    await button(a, "Live conflict").click();
    const download = a.waitForEvent("download");
    await button(a, "Download draft").click();
    assert.deepEqual(
      JSON.parse(fs.readFileSync(await within("the draft's download", (await download).path()), "utf8")),
      document,
    );
    assert.deepEqual(disk(), peer);
    if (attempt === 0) await reopen();
  }
  // With the base restored the same draft can be retried. A refused
  // recovery must stay dirty until the file really contains the edit.
  await b.keyboard.press(shortcut("z"));
  await waitFor("original base", () => at("y").params?.value === 34);
  await reopen();
  fs.chmodSync(file, 0o444);
  await button(a, "Recover live draft").click();
  await button(a, "Not saved · retrying").waitFor();
  assert.equal(await draft(a), refused);
  assert.deepEqual(disk(), pairFlow);
  fs.chmodSync(file, 0o644);
  await waitFor("durable recovery", () => at("x").params?.value === 87);
  // Reload after a 403 can leave the old window's lease until it expires.
  await live(a, 2);
  assert.deepEqual(disk(), document);
  assert.equal(await draft(a), undefined);
  await node(b, "x").getByText("87", { exact: true }).waitFor();
});

async function runBound(p: Page) {
  await run(p);
  await waitFor("display to show the bound value", async () =>
    (await p.locator(".display output").allTextContents()).includes("52"),
  );
  await p.keyboard.press("Alt+2");
}

for (const shadow of [false, true]) {
  for (const shared of [true, false]) {
    test(`subsystem ${shadow ? "shadow" : "instance"} rename with ${shared ? "Edit live" : "Save"}`, {
      skip: missing,
    }, async (t) => {
      const before = masked("hold", shadow);
      const after = masked("changed", shadow);
      const { a, b, disk, url, fresh, errors } = shared ? await pair(t, before) : await windows(t, before);
      if (!shared) {
        await a.goto(url);
        await node(a, "x").waitFor();
      }
      const expected = ["52", shadow ? "19" : "52"];
      const start = await displays(a);
      assert.deepEqual(start, expected);
      await rename(a, "hold", "changed");
      if (!shared) {
        await a.locator(".pg-flow .dirty").waitFor();
        assert.deepEqual(disk(), before);
        await a.keyboard.press(shortcut("s"));
        await waitFor("ordinary save", () => disk().variables?.[0].name === "changed");
        await b.goto(url);
      }
      await row(b, "changed").waitFor();
      if (shared) await live(a, 2);
      const peer = await displays(b);
      const c = await fresh();
      await c.goto(url);
      await row(c, "changed").waitFor();
      const reopened = await displays(c);
      t.diagnostic(JSON.stringify({ start, peer, reopened }));
      assert.deepEqual({ peer, reopened }, { peer: expected, reopened: expected });
      assert.deepEqual(disk(), after);
      assert.deepEqual(errors, []);
      if (shared) {
        for (const [key, name, doc] of [
          [shortcut("z"), "hold", before],
          [shortcut("y"), "changed", after],
        ] as const) {
          await a.keyboard.press(key);
          await row(b, name).waitFor();
          await live(a, 2);
          assert.deepEqual(disk(), doc);
        }
      }
    });
  }
}

function mutual() {
  const doc = annotated("hold");
  doc.variables?.pop();
  doc.flow.nodes[0].params = { value: 52 };
  assert.ok(doc.flow.groups);
  const group = doc.flow.groups[0];
  group.mask?.unshift({ name: "hold", type: "number", value: 19 });
  group.values = { hold: { var: "localGain" }, localGain: { var: "hold" } };
  return doc;
}

test("mutual mask bindings protect Save and recovered Replace", { skip: missing }, async (t) => {
  const seed = mutual();
  const { a, b, file, url, fresh } = await ordinary(t, seed);
  const bytes = fs.readFileSync(file);
  const posts: string[] = [];
  a.on("request", (r) => {
    if (r.method() === "POST" && r.url().includes("/hub/file?")) posts.push(r.url());
  });
  assert.deepEqual(await displays(a), ["52", "52"]);
  await row(a, "hold").click();
  await button(a, "Remove hold").click();
  await row(a, "hold").waitFor({ state: "hidden" });
  const removed = structuredClone(seed);
  delete removed.variables;
  for (const restored of [false, true]) {
    if (restored) await restoreDraft(a, removed);
    await a.keyboard.press(shortcut("s"));
    if (restored) await button(a, "Replace").click();
    await waitFor(
      "binding check",
      async () =>
        !!posts.length ||
        (await a
          .getByText(/y.value still uses "hold"/)
          .first()
          .isVisible()),
    );
    assert.deepEqual(posts, []);
    assert.deepEqual(fs.readFileSync(file), bytes);
    assert.deepEqual(await autosave(a), removed);
  }
  await restoreDraft(a, removed);
  await b.goto(url);
  await row(b, "hold").waitFor();
  assert.deepEqual(await displays(b), ["52", "52"]);
  await a.bringToFront();
  await button(a, "Variable").click();
  const number = a.locator(".vedit input").nth(1);
  await number.fill("52");
  await number.press("Enter");
  await rename(a, "x", "hold");
  await row(a, "hold").waitFor();
  await a.keyboard.press(shortcut("s"));
  const reply = fileReply(a);
  await button(a, "Replace").click();
  assert.equal((await reply).status(), 200);
  assert.equal(posts.length, 1);
  const c = await fresh();
  await c.goto(url);
  await row(c, "hold").waitFor();
  assert.deepEqual(await displays(c), ["52", "52"]);
});

test("mutual mask bindings refuse a live rename before submission and keep both editors usable", {
  skip: missing,
}, async (t) => {
  const { a, b, file, url, fresh, at } = await pair(t, mutual());
  const bytes = fs.readFileSync(file);
  const posts: string[] = [];
  a.on("request", (r) => {
    if (r.url().includes("/hub/live?") && r.postDataJSON().steps?.length) posts.push(r.url());
  });
  assert.deepEqual(await displays(a), ["52", "52"]);
  await row(a, "hold").click();
  const field = a.locator(".vedit input").first();
  await field.fill("changed");
  await field.press("Enter");
  await waitFor(
    "rename check",
    async () =>
      !!posts.length ||
      (await a
        .getByText(/still uses "hold"/)
        .first()
        .isVisible()),
  );
  assert.deepEqual(posts, []);
  assert.deepEqual(fs.readFileSync(file), bytes);
  await a.keyboard.press("Escape");
  assert.deepEqual(await displays(b), ["52", "52"]);
  const c = await fresh();
  await c.goto(url);
  await row(c, "hold").waitFor();
  assert.deepEqual(await displays(c), ["52", "52"]);
  await a.bringToFront();
  await move(a, "x", 48);
  await waitFor("subsequent edit", () => at("x").pos![0] > 0);
  await live(a, 2);
  await live(b, 2);
});

for (const source of [false, true]) {
  test(`direct writer refuses rename and removal through a ${source ? "linked" : "local"} mask without advancing the revision`, {
    skip: missing,
  }, async (t) => {
    const seed = source ? linked("hold") : mutual();
    if (source) {
      seed.variables?.pop();
      seed.flow.nodes[0].params = { value: 52 };
      assert.ok(seed.flow.groups);
      seed.flow.groups[0].values = { hold: { var: "localGain" }, localGain: { var: "hold" } };
    }
    const { base, headers, file, folder } = await servers(t, seed);
    if (source) fs.writeFileSync(path.join(folder, "part.pss"), subsystem);
    const bytes = fs.readFileSync(file);
    const post = (body: object) =>
      ask(base + "/__paperboat/hub/live?hub=one&path=same.psf", {
        method: "POST",
        headers,
        body: JSON.stringify({ window: "writer", ...body }),
      });
    const joined = await post({ route: "join" });
    assert.equal(joined.status, 200);
    const { session, epoch, version, text } = await joined.json();
    const before = JSON.parse(text);
    const write = (after: unknown) =>
      post({ route: "steps", session, epoch, version, batch: "edit", steps: [{ before, after }] });
    for (const variables of [[{ ...before.variables[0], name: "changed" }], []]) {
      const response = await write({ ...before, variables });
      assert.equal(response.status, 422);
      assert.match((await response.json()).why, /bindings/);
      assert.deepEqual(fs.readFileSync(file), bytes);
      assert.equal((await (await post({ route: "here", session })).json()).version, version);
    }
    const moved = structuredClone(before);
    moved.flow.nodes[0].pos[0] = 48;
    assert.equal((await (await write(moved)).json()).version, version + 1);
  });
}

test("direct writer refuses a rename into a loop, and takes one to a name that is free", {
  skip: missing,
}, async (t) => {
  const seed = structuredClone(pairFlow);
  seed.variables = [{ name: "kp", type: "number", expr: "kq / 5" }];
  const { base, headers, file } = await servers(t, seed);
  const bytes = fs.readFileSync(file);
  const post = (body: object) =>
    ask(base + "/__paperboat/hub/live?hub=one&path=same.psf", {
      method: "POST",
      headers,
      body: JSON.stringify({ window: "writer", ...body }),
    });
  const { session, epoch, version, text } = await (await post({ route: "join" })).json();
  const before = JSON.parse(text);
  const renamed = (name: string) => {
    const after = { ...before, variables: [{ ...before.variables[0], name }] };
    return post({ route: "steps", session, epoch, version, batch: name, steps: [{ before, after }] });
  };
  assert.equal((await renamed("kq")).status, 422);
  assert.deepEqual(fs.readFileSync(file), bytes);
  assert.equal((await (await renamed("gain")).json()).version, version + 1);
});

test("direct writer keeps a variable that a station object in the file uses", { skip: missing }, async (t) => {
  const seed = structuredClone(pairFlow);
  seed.variables = [
    { name: "piece", type: "text", value: "part.stl" },
    { name: "gain", type: "number", value: 2 },
    { name: "spare", type: "number", value: 1 },
  ];
  // one that the flow changed, and one that it added
  seed.overrides = {
    objects: { "tiny-1": { props: { mesh: { var: "piece" } } } },
    added: [{ id: "tiny-2", type: "tiny", props: { k: { expr: "2 * gain" } } }],
  };
  const { base, headers, file } = await servers(t, seed);
  const bytes = fs.readFileSync(file);
  const post = (body: object) =>
    ask(base + "/__paperboat/hub/live?hub=one&path=same.psf", {
      method: "POST",
      headers,
      body: JSON.stringify({ window: "writer", ...body }),
    });
  const { session, epoch, version, text } = await (await post({ route: "join" })).json();
  const before = JSON.parse(text);
  const step = (batch: string, variables: object[]) =>
    post({ route: "steps", session, epoch, version, batch, steps: [{ before, after: { ...before, variables } }] });
  const [piece, gain, spare] = before.variables;
  for (const [variables, why] of [
    [
      [{ ...piece, name: "part" }, gain, spare],
      `The station uses "piece": rename it when this flow isn't edited live.`,
    ],
    [[piece, spare], `The station uses "gain": remove it when this flow isn't edited live.`],
  ] as [object[], string][]) {
    const answer = await step(why, variables);
    assert.deepEqual([answer.status, (await answer.json()).why], [422, why]);
    assert.deepEqual(fs.readFileSync(file), bytes);
  }
  assert.equal((await (await step("spare", [piece, gain, { ...spare, name: "other" }])).json()).version, version + 1);
});

test("in a live flow a variable that a station object uses keeps its name, and stays", {
  skip: noStation,
  timeout: 180_000,
}, async (t) => {
  const seed = structuredClone(pairFlow);
  seed.station = { name: "tiny" };
  seed.variables = [
    { name: "piece", type: "text", value: "part.stl" },
    { name: "spare", type: "number", value: 1 },
  ];
  seed.overrides = { objects: { "tiny-1": { props: { mesh: { var: "piece" } } } } };
  seed.flow.nodes.push({ id: "tiny-1", type: "tiny", pos: [360, 220] });
  const { a, b, disk } = await pair(t, seed, undefined, HOST);
  const bytes = JSON.stringify(disk());
  /** What the window says of the rename, and of the removal; the row keeps its name. */
  async function refused() {
    await row(a, "piece").click();
    const name = a.locator(".vedit input").first();
    await name.fill("part");
    await a.locator(".vedit .field-error").waitFor();
    assert.equal(
      await a.locator(".vedit .field-error").textContent(),
      `The station uses "piece": rename it when this flow isn't edited live.`,
    );
    await name.press("Enter");
    await row(a, "piece").waitFor();
    await a.locator('.vedit [aria-label="Remove piece"]').click();
    await a.getByText(`The station uses "piece": remove it when this flow isn't edited live.`).first().waitFor();
    await a.keyboard.press("Escape");
    // nothing was sent: the session goes on, and the file and the other window are as they were
    await a.waitForTimeout(500);
    await live(a, 2);
    await row(a, "piece").waitFor();
    await row(b, "piece").waitFor();
    assert.equal(JSON.stringify(disk()), bytes);
  }
  await refused();

  // unbound on this window's Station page, which the flow doesn't share: its file still binds it
  await a.keyboard.press("Alt+1");
  await a.locator(".pg-station .seg button", { hasText: "Graph" }).click();
  const object = a.locator('.pg-station .react-flow__node[data-id="tiny-1"]');
  await object.locator(".param-bound").click();
  await object.locator(".binding button", { hasText: "Unbind" }).click();
  await object.locator(".param-bound").waitFor({ state: "detached" });
  await a.keyboard.press("Alt+2");
  await refused();

  await rename(a, "spare", "other");
  await row(b, "other").waitFor();
  await live(a, 2);
  assert.deepEqual(
    disk().variables?.map((v) => v.name),
    ["piece", "other"],
  );
  assert.deepEqual(disk().overrides, seed.overrides);
});

for (const replace of [false, true]) {
  test(`linked recovery after refusal preserves the submitted file on ${replace ? "Replace" : "Save as"}`, {
    skip: missing,
  }, async (t) => {
    const { a, b, file, url, folder } = await windows(t, linked("hold"));
    const part = path.join(folder, "part.pss");
    fs.writeFileSync(part, subsystem);
    await a.goto(url);
    await row(a, "hold").waitFor();
    assert.deepEqual(await displays(a), ["52", "53"]);
    await rename(a, "hold", "changed");
    const bytes = fs.readFileSync(file);
    fs.chmodSync(file, 0o444);
    const refused = fileReply(a);
    await a.keyboard.press(shortcut("s"));
    const response = await refused;
    assert.equal(response.status(), 403);
    const intended = JSON.parse(response.request().postDataJSON().text);
    const wanted = linked("changed");
    // the link had no sum: a Save writes the one of the file it was opened with
    wanted.flow.groups![0].source!.sha256 = createHash("sha256").update(subsystem).digest("hex");
    assert.deepEqual(intended, wanted);
    assert.deepEqual(await autosave(a), intended);
    assert.deepEqual(fs.readFileSync(file), bytes);
    fs.chmodSync(file, 0o600);
    await a.reload();
    await button(a, "Restore").click();
    await row(a, "changed").waitFor();
    await a.locator(".pg-flow .dirty").waitFor();
    assert.deepEqual(await displays(a), ["52", "53"]);
    await a.keyboard.press(shortcut("s"));
    await button(a, "Replace").waitFor();
    if (!replace) await a.getByLabel("File name", { exact: true }).fill("copy");
    const accepted = fileReply(a);
    await button(a, replace ? "Replace" : "Save").click();
    const written = await accepted;
    assert.equal(written.status(), 200);
    assert.deepEqual(written.request().postDataJSON(), intended);
    const target = replace ? "same.psf" : "copy.psf";
    assert.deepEqual(JSON.parse(fs.readFileSync(path.join(folder, target), "utf8")), intended);
    if (!replace) assert.deepEqual(fs.readFileSync(file), bytes);
    assert.equal(fs.readFileSync(part, "utf8"), subsystem);
    await b.goto(url.replace("same.psf", target));
    await row(b, "changed").waitFor();
    assert.deepEqual(await displays(b), ["52", "53"]);
  });
}

test("an older draft without the file's own records cannot replace a file", { skip: missing }, async (t) => {
  const seed = structuredClone(pairFlow);
  Object.assign(seed, { note: "document" });
  Object.assign(seed.flow, { note: "graph" });
  Object.assign(seed.flow.nodes[0], { note: "block" });
  Object.assign(seed.flow.edges[0], { tag: "wire" });
  const { a, file, folder } = await ordinary(t, seed);
  const bytes = fs.readFileSync(file);
  await setValue(a, "y", "82");
  await waitFor("the kept edit", async () => (await autosave(a))?.flow.nodes[2].params?.value === 82);
  // 0.9.0 kept only what its canvas showed, and nothing said that the rest was missing (#630).
  await a.evaluate(
    ([kept, before]) => {
      const { name, savedAt, project } = JSON.parse(localStorage.getItem(kept) ?? "null");
      localStorage.removeItem(kept);
      delete project.ui;
      delete project.note;
      delete project.flow.note;
      delete project.flow.nodes[0].note;
      delete project.flow.edges[0].tag;
      localStorage.setItem(before, JSON.stringify({ name, savedAt, project }));
    },
    [await keptKey(a), KEPT_BEFORE],
  );
  for (let reload = 0; reload < 2; reload++) {
    await a.reload();
    await button(a, "Restore").click();
    await a.locator(".pg-flow .dirty").waitFor();
    await a.keyboard.press(shortcut("s"));
    await a.getByLabel("File name", { exact: true }).fill("same"); // the file it was of: a new flow names none
    await button(a, "Replace").click();
    await a
      .getByText(/Save a copy under a new name/)
      .first()
      .waitFor();
    assert.deepEqual(fs.readFileSync(file), bytes);
    assert.ok(await autosave(a));
  }
  await a.keyboard.press(shortcut("s"));
  await a.getByLabel("File name", { exact: true }).fill("copy");
  const accepted = fileReply(a);
  await button(a, "Save").click();
  assert.equal((await accepted).status(), 200);
  assert.deepEqual(fs.readFileSync(file), bytes);
  assert.equal(JSON.parse(fs.readFileSync(path.join(folder, "copy.psf"), "utf8")).flow.nodes[2].params.value, 82);
});

test("an older expanded linked draft can be rescued but cannot replace a file", { skip: missing }, async (t) => {
  const { a, b, file, folder, url } = await windows(t, linked("hold"));
  fs.writeFileSync(path.join(folder, "part.pss"), subsystem);
  const bytes = fs.readFileSync(file);
  await a.goto(url);
  await row(a, "hold").waitFor();
  await taken(a);
  await rename(a, "hold", "changed");
  await a.locator(".pg-flow .dirty").waitFor();
  // Before linked drafts included the file, only the expanded editor view survived.
  await a.evaluate(
    ([kept, before]) => {
      const { name, savedAt, expanded, project } = JSON.parse(localStorage.getItem(kept) ?? "null");
      const { paperboat, station, variables, run } = project;
      localStorage.removeItem(kept);
      localStorage.setItem(
        before,
        JSON.stringify({ name, savedAt, project: { paperboat, station, variables, run, flow: expanded } }),
      );
    },
    [await keptKey(a), KEPT_BEFORE],
  );
  for (let reload = 0; reload < 2; reload++) {
    await a.reload();
    await button(a, "Restore").click();
    await row(a, "changed").waitFor();
    await a.locator(".pg-flow .dirty").waitFor();
    await a.keyboard.press(shortcut("s"));
    await a.getByLabel("File name", { exact: true }).fill("same"); // the file it was of: a new flow names none
    await button(a, "Replace").click();
    await a
      .getByText(/Save a copy under a new name/)
      .first()
      .waitFor();
    assert.deepEqual(fs.readFileSync(file), bytes);
    assert.ok(await autosave(a));
  }
  await a.keyboard.press(shortcut("s"));
  await a.getByLabel("File name", { exact: true }).fill("copy");
  const accepted = fileReply(a);
  await button(a, "Save").click();
  const request = await accepted;
  assert.equal(request.status(), 200);
  const duplicate = await a.request.post(request.url(), { headers: { "X-Paperboat-Page": "1" }, data: {} });
  assert.equal(duplicate.status(), 409);
  assert.deepEqual(fs.readFileSync(file), bytes);
  await b.goto(url.replace("same.psf", "copy.psf"));
  await row(b, "changed").waitFor();
  assert.deepEqual(await displays(b), ["52", "53"]);
});

test("same endpoints with different wire records stay dirty across a late Save", { skip: missing }, async (t) => {
  const seed = structuredClone(pairFlow);
  seed.flow.edges = [{ from: ["y", "y"], to: ["u", "in"] }];
  const fresh = structuredClone(seed);
  Object.assign(seed.flow.edges[0], { tag: "original", meta: { preserve: 7 } });
  const { a, disk, folder } = await ordinary(t, seed);
  fs.writeFileSync(path.join(folder, "other.psf"), JSON.stringify(pairFlow));
  const hit = a.locator(".pg-flow .wire-hit");
  const point = await hit.evaluate((el: SVGPathElement) => {
    const mid = el.getPointAtLength(el.getTotalLength() / 2);
    const matrix = el.getScreenCTM();
    if (!matrix) throw new Error("wire is not visible");
    const pt = new DOMPoint(mid.x, mid.y).matrixTransform(matrix);
    return { x: pt.x, y: pt.y };
  });
  await a.mouse.click(point.x, point.y);
  await a.keyboard.press("Delete");
  await hit.waitFor({ state: "detached" });
  await save(a, disk, { ...seed, flow: { ...seed.flow, edges: [] } });
  await node(a, "y")
    .locator('[data-handleid="y"]')
    .dragTo(node(a, "u").locator('[data-handleid="in"]'), { force: true });
  await hit.waitFor({ state: "attached" });
  await duringSave(a, async () => {
    assert.deepEqual(disk(), fresh);
    await a.keyboard.press(shortcut("z"));
    await hit.waitFor({ state: "detached" });
    await a.keyboard.press(shortcut("z"));
    await hit.waitFor({ state: "attached" });
    await waitFor(
      "original wire",
      async () => JSON.stringify((await autosave(a))?.flow.edges) === JSON.stringify(seed.flow.edges),
    );
  });
  assert.equal(await a.locator(".pg-flow .dirty").count(), 1);
  assert.deepEqual(await autosave(a), seed);
  await button(a, "Edit live").click();
  await a.getByText("Save this flow and stop any run before joining.").waitFor();
  await a.keyboard.press("Escape");
  await a.keyboard.press(shortcut("w"));
  await button(a, "Don't save").waitFor();
  await button(a, /^Cancel\b/).click();
  await a.locator(".ws-well").click();
  await a.locator(".hub-fly .file-row").filter({ hasText: "other.psf" }).click();
  await button(a, "Don't save").waitFor();
  await button(a, /^Cancel\b/).click();
  await a.keyboard.press(shortcut("y"));
  await hit.waitFor({ state: "detached" });
  await a.keyboard.press(shortcut("y"));
  await hit.waitFor({ state: "attached" });
  await a.locator(".pg-flow .dirty").waitFor({ state: "hidden" });
  assert.equal(await autosave(a), undefined);
  await a.keyboard.press(shortcut("z"));
  await hit.waitFor({ state: "detached" });
  await a.keyboard.press(shortcut("z"));
  await hit.waitFor({ state: "attached" });
  await restoreDraft(a, seed);
  await a.keyboard.press(shortcut("s"));
  const reply = fileReply(a);
  await button(a, "Replace").click();
  assert.equal((await reply).status(), 200);
  assert.deepEqual(disk(), seed);
});

test("a window with changes of its own is told how to join a flow edited live, and that works", {
  skip: missing,
}, async (t) => {
  const { a, b, url, errors } = await windows(t, pairFlow);
  for (const p of [a, b]) {
    await p.goto(url);
    await node(p, "x").waitFor();
    await taken(p);
  }
  await button(b, "Edit live").click();
  await live(b, 1);
  await a.bringToFront();
  await move(a, "x", 40);
  await a.locator(".pg-flow .dirty").waitFor();
  await a.keyboard.press(shortcut("s"));
  await a
    .getByText("This flow is being edited live. Save a copy, or open it again without saving and choose Edit live.")
    .waitFor();
  await a.keyboard.press(shortcut("o"));
  await a.locator(".open-file .file-row").filter({ hasText: "same.psf" }).click();
  await a.locator(".open-file").getByRole("button", { name: "Open", exact: true }).click();
  await button(a, "Don't save").click();
  await a.locator(".pg-flow .dirty").waitFor({ state: "detached" });
  await taken(a);
  await button(a, "Edit live").click();
  await live(a, 2);
  assert.deepEqual(errors, []);
});

test("a linked instance sees its other parameters, leaves its source alone and follows undo", {
  skip: missing,
}, async (t) => {
  const before = linked("hold");
  const { a, b, disk, folder } = await pair(t, before, subsystem);
  assert.deepEqual(await displays(a), ["52", "53"]);
  await rename(a, "hold", "changed");
  await row(b, "changed").waitFor();
  assert.deepEqual(disk(), linked("changed"));
  assert.deepEqual(await displays(b), ["52", "53"]);
  await a.keyboard.press(shortcut("z"));
  await row(b, "hold").waitFor();
  assert.deepEqual(disk(), before);
  assert.equal(fs.readFileSync(path.join(folder, "part.pss"), "utf8"), subsystem);
});

test("a pending subsystem rename cannot overwrite a peer binding", { skip: missing }, async (t) => {
  const before = masked("hold", false);
  const { a, b, disk, at } = await pair(t, before);
  let release!: () => void;
  const gate = new Promise<void>((resolve) => {
    release = resolve;
  });
  await a.route("**/__paperboat/hub/live?*", async (r) => {
    if (r.request().postDataJSON().steps?.length) await gate;
    await r.continue();
  });
  const sent = a.waitForRequest((r) => r.url().includes("/hub/live?") && r.postDataJSON().steps?.length);
  try {
    await rename(a, "hold", "changed");
    await sent;
    await setValue(b, "x", "71");
    await waitFor("peer to change the binding", () => at("x").params?.value === 71);
  } finally {
    release();
  }
  await button(a, "Live conflict").waitFor();
  const peer = masked("hold", false);
  peer.flow.nodes[0].params = { value: 71 };
  assert.deepEqual(disk(), peer);
  assert.deepEqual(await draftDocument(a), masked("changed", false));
  assert.deepEqual(await displays(b), ["71", "52"]);
});

test("rename, undo and redo save definitions, formulas and bindings in one revision each", {
  skip: missing,
}, async (t) => {
  const before = binding("hold"),
    after = binding("changed");
  const { a, b, file, disk, headers, base } = await pair(t, before);
  await runBound(a);
  await row(b, "twice").click();
  const formula = b.locator('.vedit input[placeholder="kp / 5"]');
  assert.equal(await formula.inputValue(), "hold * 2");
  fs.chmodSync(file, 0o444);
  const sent = a.waitForRequest((r) => r.url().includes("/hub/live?") && r.postDataJSON().steps?.length);
  await rename(a, "hold", "changed");
  await button(a, "Not saved · retrying").waitFor();
  assert.deepEqual(disk(), before);
  await row(b, "hold").waitFor();
  assert.deepEqual(await draftDocument(a), after);
  // The writer must refuse the rename with even one stale formula and
  // keep the same revision available for the complete retry.
  const partial = (await sent).postDataJSON();
  assert.equal(partial.steps.length, 1);
  partial.steps[0].after.variables[1].expr = "hold * 2";
  const response = await ask(`${base}/__paperboat/hub/live?hub=one&path=same.psf`, {
    method: "POST",
    headers,
    body: JSON.stringify(partial),
  });
  assert.equal(response.status, 422);
  const saved = a.waitForResponse(
    (r) => r.url().includes("/hub/live?") && r.status() === 200 && r.request().postDataJSON().steps?.length,
  );
  fs.chmodSync(file, 0o644);
  assert.equal((await (await saved).json()).version, 1);
  await live(a, 2);
  assert.deepEqual(disk(), after);
  assert.equal(await a.locator(".pg-flow .dirty").count(), 0);
  await row(b, "changed").waitFor();
  assert.equal(await formula.inputValue(), "changed * 2");
  await runBound(b);
  for (const [key, name, expected] of [
    [shortcut("z"), "hold", before],
    [shortcut("y"), "changed", after],
  ] as const) {
    await a.keyboard.press(key);
    await row(b, name).waitFor();
    await live(a, 2);
    assert.deepEqual(disk(), expected);
  }
  await a.reload();
  await row(a, "changed").waitFor();
  await runBound(a);
});

test("a variable takes a name that the flow uses in both windows, and an undo leaves that name without one again", {
  skip: missing,
}, async (t) => {
  const seed = structuredClone(pairFlow);
  seed.variables = [{ name: "x", value: 52, type: "number" }];
  seed.flow.nodes[0].params = { value: { var: "x" } };
  seed.flow.nodes[2].params = { value: { var: "kq" } };
  const { a, b, disk } = await pair(t, seed);
  const before = disk();
  const after = structuredClone(before);
  assert.ok(after.variables);
  after.variables[0].name = "kq";
  after.flow.nodes[0].params = { value: { var: "kq" } };
  await rename(a, "x", "kq");
  await row(b, "kq").waitFor();
  await live(a, 2);
  assert.deepEqual(disk(), after);
  for (const [key, name, doc] of [
    [shortcut("z"), "x", before],
    [shortcut("y"), "kq", after],
    [shortcut("z"), "x", before],
  ] as const) {
    await a.keyboard.press(key);
    await row(b, name).waitFor();
    await live(a, 2);
    assert.deepEqual(disk(), doc);
  }
});

test("a rename merges with a concurrent move and conflicts with a competing rename", { skip: missing }, async (t) => {
  const { a, b, disk, at } = await pair(t, binding("hold"));
  const route = "**/__paperboat/hub/live?*";
  let gate = Promise.resolve();
  await a.route(route, async (r) => {
    if (r.request().postDataJSON().steps?.length) await gate;
    await r.continue();
  });
  const race = async (from: string, to: string, other: () => Promise<void>) => {
    let resume!: () => void;
    gate = new Promise<void>((resolve) => {
      resume = resolve;
    });
    const sent = a.waitForRequest((r) => r.url().includes("/hub/live?") && r.postDataJSON().steps?.length);
    try {
      await rename(a, from, to);
      await sent;
      await other();
    } finally {
      resume();
    }
    assert.equal((await within("the answer to the refused rename", (await sent).response()))?.status(), 409);
  };
  await race("hold", "changed", async () => {
    await b.bringToFront();
    await move(b, "u", 42);
    await waitFor("concurrent move", () => at("u").pos?.[0] !== 360);
  });
  await row(b, "changed").waitFor();
  const position = at("u").pos;
  assert.ok(position && position[0] > 360, JSON.stringify(position));
  const moved = (name: string) => {
    const doc = binding(name);
    doc.flow.nodes[1].pos = position;
    return doc;
  };
  assert.deepEqual(disk(), moved("changed"));
  await race("changed", "mine", async () => {
    await rename(b, "changed", "theirs");
    await waitFor("competing rename", () => disk().variables?.[0].name === "theirs");
  });
  await button(a, "Live conflict").waitFor();
  assert.deepEqual(disk(), moved("theirs"));
  assert.deepEqual(await draftDocument(a), moved("mine"));
  await a.keyboard.press(shortcut("w"));
  await button(a, "Don't save").click();
  assert.equal(await draft(a), undefined);
  assert.deepEqual(disk(), moved("theirs"));
  await runBound(b);
});

test("two people who make the same change at the same moment both go on", { skip: missing }, async (t) => {
  const { a, b, at } = await pair(t);
  let resume!: () => void;
  const gate = new Promise<void>((resolve) => {
    resume = resolve;
  });
  await a.route("**/__paperboat/hub/live?*", async (r) => {
    if (r.request().postDataJSON().steps?.length) await gate;
    await r.continue();
  });
  const value = (id: string) => at(id).params?.value;
  const sent = a.waitForRequest((r) => r.url().includes("/hub/live?") && r.postDataJSON().steps?.length);
  try {
    await setValue(a, "x", "15");
    await sent;
    // one more of this window's, still waiting as the other's arrives
    await setValue(a, "y", "73");
    // the other makes both, the one still waiting first
    await setValue(b, "y", "73");
    await setValue(b, "x", "15");
    await waitFor("the other's", () => value("x") === 15 && value("y") === 73);
  } finally {
    resume();
  }
  await Promise.all([live(a, 2), live(b, 2)]);

  // one undoes, the other goes on
  await a.keyboard.press(shortcut("z"));
  await waitFor("y undone", () => value("y") === 34);
  await a.keyboard.press(shortcut("z"));
  await waitFor("x undone", () => value("x") === 12);
  await node(b, "x").getByText("12", { exact: true }).waitFor();
  await node(b, "y").getByText("34", { exact: true }).waitFor();
  await setValue(b, "y", "5");
  await node(a, "y").getByText("5", { exact: true }).waitFor();
  assert.equal(value("x"), 12);
  await Promise.all([live(a, 2), live(b, 2)]);
});

test("a live flow that another program writes shows it in both windows, and what was typed meanwhile is kept", {
  skip: missing,
}, async (t) => {
  const { a, b, file, disk, at } = await pair(t);
  let resume!: () => void;
  const gate = new Promise<void>((resolve) => {
    resume = resolve;
  });
  await a.route("**/__paperboat/hub/live?*", async (r) => {
    if (r.request().postDataJSON().steps?.length) await gate;
    await r.continue();
  });
  const sent = a.waitForRequest((r) => r.url().includes("/hub/live?") && r.postDataJSON().steps?.length);
  try {
    await setValue(a, "x", "87");
    await sent;
    const theirs = disk();
    theirs.flow.nodes.push({ id: "z", type: "constant", params: { value: 5 }, pos: [360, 220] });
    fs.writeFileSync(`${file}.new`, JSON.stringify(theirs));
    fs.renameSync(`${file}.new`, file);
    await node(b, "z").waitFor();
  } finally {
    resume();
  }
  await node(a, "z").waitFor();
  await waitFor("both edits on the disk", () => at("x").params?.value === 87 && at("z").params?.value === 5);
  await setValue(b, "z", "6");
  await waitFor("an edit of what the program wrote", () => at("z").params?.value === 6);
  assert.equal(at("x").params?.value, 87);
  await Promise.all([live(a, 2), live(b, 2)]);
});

test("a new flow variable is available to bind in the other window", { skip: missing }, async (t) => {
  const { a, b, disk, at } = await pair(t);
  await button(a, "Variable").click();
  await row(b, "x").waitFor();
  await setValue(b, "x", "x");
  await waitFor("new binding", () => typeof at("x").params?.value === "object");
  assert.deepEqual(at("x").params?.value, { var: "x" });
  assert.deepEqual(disk().variables?.at(-1), { name: "x", type: "number", value: 0 });
  await live(b, 2);
});

test("ordinary variable renames still wait for Save", { skip: missing }, async (t) => {
  const before = binding("hold");
  const { a, url, disk, errors } = await windows(t, before);
  await a.goto(url);
  await node(a, "x").waitFor();
  await rename(a, "hold", "changed");
  await a.locator(".pg-flow .dirty").waitFor();
  assert.deepEqual(disk(), before);
  await a.keyboard.press(shortcut("s"));
  await waitFor("ordinary save", () => disk().variables?.[0].name === "changed");
  assert.deepEqual(disk().variables, binding("changed").variables);
  assert.deepEqual(disk().flow.nodes[0].params, { value: { var: "changed" } });
  await a.goto(url);
  await row(a, "changed").waitFor();
  await runBound(a);
  assert.deepEqual(errors, []);
});

test("an edit in a live flow keeps every block and wire in sight, in both windows", { skip: missing }, async (t) => {
  const { a, b, at } = await pair(t);
  const from = await left(b, "x");
  const vanished = await Promise.all([a, b].map(watchVanished));
  await move(a, "x", 40, 30);
  await waitFor("the peer to see the drag", async () => (await left(b, "x")) !== from);
  await setValue(b, "x", "19");
  await waitFor("the peer's value", () => at("x").params?.value === 19);
  await node(a, "x").getByText("19", { exact: true }).waitFor();
  await a.keyboard.press(shortcut("z"));
  await waitFor("the peer to see it undone", async () => (await left(b, "x")) === from);
  for (const seen of vanished) assert.deepEqual(await seen(), []);
});

test("undo skips a disconnected wire when a peer occupies its input and stays live", { skip: missing }, async (t) => {
  const { a, b, disk, at } = await pair(t);
  await setValue(a, "x", "15");
  await node(b, "x").getByText("15", { exact: true }).waitFor();
  const wire = (p: Page) => p.locator(".pg-flow .wire-hit");
  const point = await wire(a).evaluate((el: SVGPathElement) => {
    const mid = el.getPointAtLength(el.getTotalLength() / 2);
    const matrix = el.getScreenCTM();
    if (!matrix) throw new Error("wire is not visible");
    const pt = new DOMPoint(mid.x, mid.y).matrixTransform(matrix);
    return { x: pt.x, y: pt.y };
  });
  await a.mouse.click(point.x, point.y);
  await a.keyboard.press("Delete");
  await wire(b).waitFor({ state: "detached" });
  await node(b, "y")
    .locator('[data-handleid="y"]')
    .dragTo(node(b, "u").locator('[data-handleid="in"]'), { force: true });
  await wire(a).waitFor();
  const peer = [{ from: ["y", "y"], to: ["u", "in"] }];
  assert.deepEqual(disk().flow.edges, peer);
  await a.keyboard.press(shortcut("z"));
  await waitFor(
    "unrelated undo or conflict",
    async () => at("x").params?.value === 12 || (await button(a, "Live conflict").isVisible()),
  );
  assert.equal(await button(a, "Live conflict").isVisible(), false);
  await live(a, 2);
  assert.equal(await a.locator(".pg-flow .dirty").count(), 0);
  assert.equal(await draft(a), undefined);
  assert.deepEqual(disk().flow.edges, peer);
  await node(b, "x").getByText("12", { exact: true }).waitFor();
  await setValue(b, "y", "88");
  await node(a, "y").getByText("88", { exact: true }).waitFor();
  await a.keyboard.press(shortcut("y"));
  await node(b, "x").getByText("15", { exact: true }).waitFor();
  assert.equal(at("y").params?.value, 88);
  assert.deepEqual(disk().flow.edges, peer);
});

test("hub presence requires the gateway, groups windows by actor and revokes only the intended session", {
  skip: missing,
}, async (t) => {
  const tmp = tempDir("people"),
    cli = path.join(tmp, "paperboat"),
    folder = path.join(tmp, "demo");
  fs.mkdirSync(folder);
  fs.mkdirSync(path.join(folder, ".paperboat"), { recursive: true }); // a shared hub is a hub
  fs.writeFileSync(path.join(folder, ".paperboat/hub.toml"), `schema = 3\nid = "one"\n`);
  fs.writeFileSync(path.join(folder, "demo.psf"), JSON.stringify(initial));
  const apps = path.join(tmp, "apps.json");
  fs.writeFileSync(
    cli,
    `#!/bin/sh
if [ "$*" = "app list --json" ]; then cat "${apps}"; exit; fi
[ "$*" = "hub list --json" ] || exit 1
echo '${JSON.stringify([{ id: "one", path: folder }])}'
`,
    { mode: 0o755 },
  );
  const web = await port(),
    base = `http://127.0.0.1:${web}`,
    token = "x".repeat(48);
  const child = spawnServer(web, folder, testEnv(tmp, { PAPERBOAT_BIN: cli, PAPERBOAT_GATEWAY_TOKEN: token }));
  t.after(() => stopAll([child]).then(() => removeTemp(tmp)));
  await waitForServer(web);
  const headers = (actor: string) => ({
    "X-Paperboat-Gateway": token,
    "X-Paperboat-Page": "1",
    "X-Paperboat-Hub-Id": "one",
    "X-Paperboat-Session-Id": "s" + actor,
    "X-Paperboat-Person-Id": actor,
    "X-Paperboat-Person-Name": "Alex",
    "X-Paperboat-Person-Color": actor === "a" ? "2" : "3",
    "content-type": "application/json",
  });
  const url = base + "/__paperboat/hub/presence?hub=one";
  const post = (actor: string, window: string, flow = "demo.psf", action = "heartbeat") =>
    ask(url, { method: "POST", headers: headers(actor), body: JSON.stringify({ window, flow, action }) });
  assert.equal((await ask(base)).status, 403);
  assert.equal((await ask(base, { headers: { ...headers("a"), "X-Paperboat-Gateway": "bad" } })).status, 403);
  assert.equal((await ask(base + "/__paperboat/hub/files?hub=two", { headers: headers("a") })).status, 403);
  const descriptor = { name: "malachite", label: "Malachite", opens: ["md"] };
  for (const installed of [{ path: "/private/app", version: "0.12.0" }, null, true, false]) {
    fs.writeFileSync(
      apps,
      JSON.stringify([
        { ...descriptor, installed },
        { name: "other", installed: true },
      ]),
    );
    const response = await ask(base + "/__paperboat/hub/apps", { headers: headers("a") });
    assert.equal(response.status, 200);
    assert.deepEqual(await response.json(), [{ ...descriptor, installed: !!installed }]);
  }
  assert.equal((await post("a", "w1")).status, 200);
  assert.equal((await post("b", "w1")).status, 403);
  await post("a", "w2");
  const report = async () =>
    (await (await post("b", "w3", "../hidden.psf")).json()) as {
      participants: { name: string; actor: string; color: number; online: boolean; documents: (string | null)[] }[];
    };
  const first = await report();
  assert.equal(first.participants.filter((p) => p.actor === "a" && p.color === 2).length, 2);
  assert.deepEqual(first.participants.find((p) => p.actor === "b")?.documents, [null]);
  await post("a", "w1", "", "disconnect");
  assert.equal((await report()).participants.filter((p) => !p.online).length, 1);
  await post("a", "w1");
  assert.ok((await report()).participants.every((p) => p.online));
  assert.equal(
    (
      await ask(base + "/_paperboat/revoke", {
        method: "POST",
        headers: headers("a"),
        body: JSON.stringify({ sessionId: "sa" }),
      })
    ).status,
    200,
  );
  assert.deepEqual(
    (await report()).participants.map((p) => p.actor),
    ["b"],
  );
});

test("a live flow of 0.14 shows its Matrix and Boolean as Constants, and writes the one that is edited", {
  skip: missing,
}, async (t) => {
  const seed = structuredClone(initial);
  Object.assign(seed.flow.nodes[0], { type: "matrix_constant", params: { values: "1 2; 3 4" } });
  Object.assign(seed.flow.nodes[2], { type: "boolean", params: { value: true } });
  const { a, b, at, url, errors } = await windows(t, seed);
  await Promise.all([open(a, url), open(b, url)]);
  await Promise.all([live(a, 2), live(b, 2)]);
  const plate = (p: Page, id: string) => node(p, id).locator(".plate .icon-art text").allTextContents();
  for (const p of [a, b]) assert.deepEqual(await plate(p, "n"), ["1", "2", "3", "4"]);
  await setValue(b, "n", "2 0; 0 2");
  await waitFor("the edit in the file", () => at("n").type === "constant");
  assert.deepEqual(at("n").params, { form: "matrix", value: "2 0; 0 2" });
  assert.equal(at("n").comment, "stays");
  assert.equal(at("m").type, "boolean", "nobody touched it");
  await waitFor("the peer's cells", async () => (await plate(a, "n")).join() === "2,0,0,2");
  await run(a);
  await waitFor("the run's values", async () => {
    const cells = await a.locator(".display td").allTextContents(); // the matrix, row by row
    return cells.join() === "2,0,0,2" && (await a.locator(".display output").allTextContents()).includes("1");
  });
  await b.keyboard.press(shortcut("z"));
  await waitFor("the edit undone", () => String(at("n").params?.value ?? at("n").params?.values) === "1 2; 3 4");
  assert.deepEqual(errors, []);
});
