import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { StationFlow } from "../src/protocol.ts";
import { missing, waitFor } from "./harness.ts";
import {
  KEPT_BEFORE,
  annotated,
  ask,
  autosave,
  button,
  displays,
  draft,
  draftDocument,
  duringSave,
  fileReply,
  keptKey,
  gate,
  left,
  live,
  masked,
  move,
  node,
  ordinary,
  pair,
  rename,
  restoreDraft,
  row,
  save,
  setValue,
  within,
  taken,
  watchVanished,
  wires,
} from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

// The open flow's Save, Restore and Undo. A file of its own: with liveFlow.test.ts's it passed the file's time limit.
test("late Save keeps the newer value dirty through a rename and live join", { skip: missing }, async (t) => {
  const doc = (name: string, value: number) => {
    const d = annotated(name, true);
    d.flow.nodes[2].params = { value };
    return d;
  };
  const { a, b, disk, url, fresh } = await ordinary(t, doc("hold", 34));
  await setValue(a, "y", "73");
  const first = await duringSave(a, () => setValue(a, "y", "87"));
  const dirty = await a.locator(".pg-flow .dirty").count();
  const autosave = await a.evaluate((key) => localStorage.getItem(key), await keptKey(a));
  assert.equal(dirty, 1);
  assert.ok(autosave);
  assert.deepEqual(JSON.parse(autosave).project, doc("hold", 87));
  assert.deepEqual(first, doc("hold", 73));
  assert.deepEqual(disk(), first);
  await button(a, "Edit live").click();
  await a.getByText("Save this flow and stop any run before joining.").waitFor();
  await a.keyboard.press("Escape");
  await rename(a, "hold", "changed");
  await save(a, disk, doc("changed", 87));
  assert.equal(await a.evaluate((key) => localStorage.getItem(key), await keptKey(a)), null);
  const c = await fresh();
  await c.goto(url);
  await row(c, "changed").waitFor();
  assert.deepEqual(await displays(c), ["52", "87"]);
  await b.goto(url);
  await row(b, "changed").waitFor();
  await taken(b);
  for (const p of [a, b]) await button(p, "Edit live").click();
  for (const p of [a, b]) {
    await live(p, 2);
    await node(p, "y").getByText("87", { exact: true }).waitFor();
    assert.deepEqual(await displays(p), ["52", "87"]);
    assert.equal(await draft(p), undefined);
  }
});

test("a reply for a closed file cannot settle or retarget another project", { skip: missing }, async (t) => {
  const { a, folder, disk } = await ordinary(t, annotated("hold"));
  const other = path.join(folder, "more.psf");
  const read = () => JSON.parse(fs.readFileSync(other, "utf8"));
  fs.writeFileSync(other, JSON.stringify(annotated("other")));
  await rename(a, "hold", "changed");
  await duringSave(a, async () => {
    await a.locator(".ws-well").click();
    await a.locator(".hub-fly .file-row").filter({ hasText: "more.psf" }).click();
    await button(a, "Don't save").click();
    await row(a, "other").waitFor();
    await taken(a);
    await rename(a, "other", "latest");
  });
  assert.deepEqual(disk(), annotated("changed"));
  assert.deepEqual(read(), annotated("other"));
  assert.equal(await a.locator(".pg-flow .dirty").count(), 1);
  await save(a, read, annotated("latest"));
  assert.deepEqual(disk(), annotated("changed"));
});

test("ordinary Save refuses a removed variable still in use and Undo restores the draft", {
  skip: missing,
}, async (t) => {
  const before = annotated("hold");
  const { a, disk, file } = await ordinary(t, before);
  const original = fs.readFileSync(file);
  await rename(a, "hold", "changed");
  const variable = row(a, "changed");
  if ((await variable.getAttribute("aria-expanded")) !== "true") await variable.click();
  await button(a, "Remove changed").click();
  await variable.waitFor({ state: "hidden" });
  const posts: string[] = [];
  a.on("request", (r) => {
    if (r.method() === "POST" && r.url().includes("/hub/file?")) posts.push(r.url());
  });
  await a.keyboard.press(shortcut("s"));
  await a
    .getByText(/still uses "changed"/)
    .first()
    .waitFor();
  assert.deepEqual(posts, []);
  assert.deepEqual(fs.readFileSync(file), original);
  assert.equal(await a.locator(".pg-flow .dirty").count(), 1);
  const draft = annotated("changed");
  draft.variables?.shift();
  const auto = await a.evaluate((key) => localStorage.getItem(key), await keptKey(a));
  assert.ok(auto);
  assert.deepEqual(JSON.parse(auto).project, draft);
  await a.keyboard.press(shortcut("z"));
  await save(a, disk, annotated("changed"));
});

// Undo puts back the blocks as they were. One put back without its size is hidden, and its wires are not drawn, until it
// has been measured again: the whole flow blinked at each Undo.
test("Undo and Redo of a drag keep every block and wire in sight", { skip: missing }, async (t) => {
  const { a } = await ordinary(t, annotated("hold"));
  await wires(a).first().waitFor({ state: "attached" });
  const from = await left(a, "x");
  await move(a, "x", 40, 30);
  await waitFor("the drag", async () => (await left(a, "x")) !== from);
  const to = await left(a, "x");
  const vanished = await watchVanished(a);
  await a.keyboard.press(shortcut("z"));
  await waitFor("the drag undone", async () => (await left(a, "x")) === from);
  await a.keyboard.press(shortcut("y"));
  await waitFor("the drag done again", async () => (await left(a, "x")) === to);
  await taken(a);
  assert.deepEqual(await vanished(), []);
});

for (const replace of [true, false]) {
  const name = replace ? "hold" : "changed";
  test(`Restore keeps dangling ${name} bindings out of ${replace ? "Replace" : "Save as"}`, {
    skip: missing,
  }, async (t) => {
    const { a, b, file, folder, url, fresh } = await ordinary(t, annotated("hold", replace));
    const original = fs.readFileSync(file);
    const copy = path.join(folder, "recovered.psf");
    const posts: string[] = [];
    a.on("request", (r) => {
      if (r.method() === "POST" && r.url().includes("/hub/file?")) posts.push(r.url());
    });
    if (!replace) await rename(a, "hold", name);
    const variable = row(a, name);
    if ((await variable.getAttribute("aria-expanded")) !== "true") await variable.click();
    await button(a, `Remove ${name}`).click();
    await variable.waitFor({ state: "hidden" });
    const draft = annotated(name, replace);
    draft.variables?.shift();
    const refused = async () => {
      await waitFor(
        "binding refusal or unexpected submission",
        async () => !!posts.length || (await a.getByText(`still uses "${name}"`, { exact: false }).first().isVisible()),
      );
      assert.deepEqual(posts, []);
      assert.deepEqual(fs.readFileSync(file), original);
      assert.equal(fs.existsSync(copy), false);
      assert.equal(await a.locator(".pg-flow .dirty").count(), 1);
      assert.deepEqual(await autosave(a), draft);
    };
    await a.keyboard.press(shortcut("s"));
    await refused();
    // Old drafts contain only the document, time and name; they come back as a new flow, which has no file to replace.
    if (!replace)
      await a.evaluate(
        ({ project, kept, before }) => {
          localStorage.removeItem(kept);
          localStorage.setItem(before, JSON.stringify({ project, savedAt: Date.now(), name: "same.psf" }));
        },
        { project: draft, kept: await keptKey(a), before: KEPT_BEFORE },
      );
    const write = button(a, replace ? "Replace" : "Save");
    await restoreDraft(a, draft);
    await a.keyboard.press(replace ? shortcut("s") : shortcut("Shift+s"));
    await write.waitFor();
    if (!replace) await a.getByLabel("File name", { exact: true }).fill("recovered");
    await write.click();
    await refused();
    await restoreDraft(a, draft);
    await b.goto(url);
    await row(b, "hold").waitFor();
    assert.deepEqual(await displays(b), ["52", "52"]);
    await a.bringToFront();
    await row(a, "twice").click();
    const formula = a.locator('.vedit input[placeholder="kp / 5"]');
    await formula.fill("104");
    await formula.press("Enter");
    await a.keyboard.press("Escape");
    await setValue(a, "x", "52");
    // The last use alone, either a block formula or a subsystem value,
    // still blocks the write after repairing the global formula and x.
    await a.keyboard.press(shortcut("s"));
    await write.click();
    const field = replace ? "y.value" : "inner.localGain";
    await a.getByText(`${field} still uses "${name}"`, { exact: false }).first().waitFor();
    assert.deepEqual(posts, []);
    assert.deepEqual(fs.readFileSync(file), original);
    const repaired = structuredClone(draft);
    assert.ok(repaired.variables);
    repaired.variables[0].expr = "104";
    repaired.flow.nodes[0].params = { value: 52 };
    if (replace) {
      await setValue(a, "y", "52");
      repaired.flow.nodes[2].params = { value: 52 };
    } else {
      const gain = node(a, "inner").getByLabel("localGain", { exact: true });
      await gain.fill("52");
      await gain.press("Enter");
      assert.ok(repaired.flow.groups);
      repaired.flow.groups[0].values = { localGain: 52 };
    }
    await a.keyboard.press(shortcut("s"));
    await write.waitFor();
    if (!replace) await a.getByLabel("File name", { exact: true }).fill("recovered");
    const reply = fileReply(a);
    await write.click();
    assert.equal((await reply).status(), 200);
    await a.locator(".pg-flow .dirty").waitFor({ state: "hidden" });
    assert.equal(await autosave(a), undefined);
    if (!replace) assert.deepEqual(fs.readFileSync(file), original);
    assert.deepEqual(JSON.parse(fs.readFileSync(replace ? file : copy, "utf8")), repaired);
    const c = await fresh();
    await c.goto(replace ? url : url.replace("same.psf", "recovered.psf"));
    await row(c, "twice").waitFor();
    assert.deepEqual(await displays(c), ["52", "52"]);
  });
}

test("Restore accepts references to a local mask after removing the global of the same name", {
  skip: missing,
}, async (t) => {
  const seed = masked("hold", true);
  seed.flow.nodes[0].params = { value: 52 };
  seed.variables = seed.variables?.slice(0, 1);
  const { a, b, disk, url } = await ordinary(t, seed);
  await row(a, "hold").click();
  await button(a, "Remove hold").click();
  await row(a, "hold").waitFor({ state: "hidden" });
  const expected = structuredClone(seed);
  delete expected.variables;
  await restoreDraft(a, expected);
  await a.keyboard.press(shortcut("s"));
  const reply = fileReply(a);
  await button(a, "Replace").click();
  assert.equal((await reply).status(), 200);
  assert.deepEqual(disk(), expected);
  await b.goto(url);
  await node(b, "x").waitFor();
  assert.deepEqual(await displays(b), ["52", "19"]);
});

function numbered(y: number) {
  const doc = annotated("hold", true);
  doc.flow.nodes[2].params = { value: y };
  return doc;
}

for (const action of ["Undo", "type", "rename"]) {
  test(`pending Save protects a return to the original by ${action}`, { skip: missing }, async (t) => {
    const renaming = action === "rename";
    const original = renaming ? annotated("hold") : numbered(34);
    const { a, b, url, folder, disk } = await ordinary(t, original);
    fs.writeFileSync(path.join(folder, "other.psf"), JSON.stringify(annotated("other")));
    if (renaming) await rename(a, "hold", "changed");
    else await setValue(a, "y", "73");
    await duringSave(a, async () => {
      assert.deepEqual(disk(), renaming ? annotated("changed") : numbered(73));
      if (action === "type") await setValue(a, "y", "34");
      else await a.keyboard.press(shortcut("z"));
      if (renaming) await row(a, "hold").waitFor();
      else await node(a, "y").getByText("34", { exact: true }).waitFor();
      assert.equal(await a.locator(".pg-flow .dirty").count(), 1);
      assert.deepEqual(await autosave(a), original);
      if (action === "type") {
        await a.locator(".ws-well").click();
        await a.locator(".hub-fly .file-row").filter({ hasText: "other.psf" }).click();
      } else await a.keyboard.press(shortcut("w"));
      await button(a, "Don't save").waitFor();
      await button(a, /^Cancel\b/).click();
      assert.equal(await a.locator(".pg-flow .dirty").count(), 1);
      assert.deepEqual(await autosave(a), original);
    });
    assert.deepEqual(await autosave(a), original);
    if (action === "type") {
      await restoreDraft(a, original);
      assert.deepEqual(await displays(a), ["52", "34"]);
    } else {
      await save(a, disk, original);
      await b.goto(url);
      await row(b, "hold").waitFor();
      assert.deepEqual(await displays(b), ["52", renaming ? "52" : "34"]);
    }
  });
}

for (const outcome of ["refused", "lost", "redo", "discard", "reload"] as const) {
  test(`pending Save after Undo with ${outcome}`, { skip: missing }, async (t) => {
    const { a, file, disk } = await ordinary(t, numbered(34));
    const refused = outcome === "refused";
    if (refused) fs.chmodSync(file, 0o444);
    await setValue(a, "y", "73");
    await duringSave(
      a,
      async () => {
        assert.deepEqual(disk(), numbered(refused ? 34 : 73));
        await a.keyboard.press(shortcut("z"));
        await node(a, "y").getByText("34", { exact: true }).waitFor();
        assert.deepEqual(await autosave(a), numbered(34));
        if (outcome === "redo") {
          await a.keyboard.press(shortcut("y"));
          await node(a, "y").getByText("73", { exact: true }).waitFor();
          assert.deepEqual(await autosave(a), numbered(73));
        } else if (outcome === "discard") {
          await a.keyboard.press(shortcut("w"));
          await button(a, "Don't save").click();
        } else if (outcome === "reload") {
          await a.keyboard.press(shortcut("w"));
          await button(a, /^Cancel\b/).click();
          await restoreDraft(a, numbered(34));
        }
      },
      refused ? "refused" : outcome === "lost" || outcome === "reload" ? "lost" : "success",
    );

    if (outcome === "lost" || outcome === "reload") {
      if (outcome === "lost") {
        await a
          .getByText(/did not confirm the save/)
          .first()
          .waitFor();
        // A later refusal cannot resolve the earlier lost reply.
        const conflict = fileReply(a);
        await a.keyboard.press(shortcut("s"));
        assert.equal((await conflict).status(), 409);
        await a.keyboard.press(shortcut("w"));
        await button(a, /^Cancel\b/).click();
        await restoreDraft(a, numbered(34));
      }
      assert.equal(await a.locator(".pg-flow .dirty").count(), 1);
      assert.deepEqual(await displays(a), ["52", "34"]);
      assert.deepEqual(disk(), numbered(73));
      return;
    }
    assert.equal(await a.locator(".pg-flow .dirty").count(), 0);
    assert.equal(await autosave(a), undefined);
    assert.deepEqual(disk(), numbered(refused ? 34 : 73));
    if (refused) {
      fs.chmodSync(file, 0o600);
      await a.keyboard.press(shortcut("y"));
      await save(a, disk, numbered(73));
    }
  });
}

test("ordinary deletion across Save restores complete blocks and wires in order", { skip: missing }, async (t) => {
  const original = annotated("hold");
  Object.assign(original.flow.nodes[0], { ext: 611 });
  const { a, b, disk, url } = await ordinary(t, original);
  const deleted = structuredClone(original);
  deleted.flow.nodes.shift();
  deleted.flow.edges.shift();
  await node(a, "x").locator(".plate").click();
  await a.keyboard.press("Delete");
  await save(a, disk, deleted);
  for (const key of ["z", "y", "z"]) {
    await a.keyboard.press(shortcut(key));
    await save(a, disk, key === "z" ? original : deleted);
  }
  await b.goto(url);
  await node(b, "x").waitFor();
  assert.deepEqual(await displays(b), ["52", "52"]);
  assert.deepEqual(disk(), original);
});

test("a new block reusing a deleted ID starts without its extensions", { skip: missing }, async (t) => {
  const original = annotated("hold");
  const id = "sine-1";
  original.flow.nodes.unshift({ id, type: "sine", pos: [0, -180] });
  Object.assign(original.flow.nodes[0], { ext: 611 });
  const { a, disk } = await ordinary(t, original);
  await node(a, id).locator(".plate").click();
  await a.keyboard.press("Delete");
  await node(a, id).waitFor({ state: "detached" });
  await button(a, "Add block").click();
  await a.getByLabel("Search blocks").fill("sine");
  await a.locator(".tk-block[aria-selected=true] b").getByText("Sine", { exact: true }).waitFor();
  await a.keyboard.press("Enter");
  await node(a, id).waitFor();
  const reply = fileReply(a);
  await a.keyboard.press(shortcut("s"));
  assert.equal((await reply).status(), 200);
  const added = disk().flow.nodes.find((n) => n.id === id);
  assert.ok(added);
  assert.equal("ext" in added, false);
  assert.deepEqual(disk().flow.nodes.slice(0, -1), original.flow.nodes.slice(1));
  await a.keyboard.press(shortcut("z"));
  await a.keyboard.press(shortcut("z"));
  await save(a, disk, original);
});

for (const direct of [false, true]) {
  const kind = direct ? "formula" : "mask";
  test(`late Save keeps the last of three renames with a ${kind}`, { skip: missing }, async (t) => {
    const { a, b, disk, url } = await ordinary(t, annotated("hold", direct));
    await rename(a, "hold", "firstName");
    const first = await duringSave(a, () => rename(a, "firstName", "secondName"));
    assert.deepEqual(first, annotated("firstName", direct));
    const dirty = await a.locator(".pg-flow .dirty").count();
    await rename(a, "secondName", "thirdName");
    await save(a, disk, annotated("thirdName", direct));
    assert.equal(dirty, 1);
    await b.goto(url);
    await row(b, "thirdName").waitFor();
    assert.deepEqual(await displays(b), ["52", "52"]);
  });

  test(`ordinary rename with a ${kind} stays atomic across Save, Undo and Redo`, { skip: missing }, async (t) => {
    const before = annotated("hold", direct);
    const after = annotated("changed", direct);
    const { a, b, disk, url } = await ordinary(t, before);
    await rename(a, "hold", "changed");
    await save(a, disk, after);
    await a.keyboard.press(shortcut("z"));
    await save(a, disk, before);
    await b.goto(url);
    await row(b, "hold").waitFor();
    assert.deepEqual(await displays(b), ["52", "52"]);
    await a.keyboard.press(shortcut("y"));
    await save(a, disk, after);
  });
}

test("ordinary consecutive renames, move and repeated Save preserve the whole file", { skip: missing }, async (t) => {
  const before = annotated("hold");
  const after = annotated("changed");
  const { a, b, disk, url } = await ordinary(t, before);
  await rename(a, "hold", "changed");
  await rename(a, "twice", "doublePower");
  await a.keyboard.press(shortcut("z"));
  await save(a, disk, after);
  await save(a, disk, after);
  const both = structuredClone(after);
  assert.ok(both.variables);
  both.variables[1].name = "doublePower";
  await a.keyboard.press(shortcut("y"));
  await save(a, disk, both);
  await a.keyboard.press(shortcut("z"));
  await save(a, disk, after);
  await a.keyboard.press(shortcut("z"));
  await save(a, disk, before);
  await move(a, "x", 50, 25);
  await rename(a, "hold", "changed");
  const moved = structuredClone(after);
  const reply = fileReply(a);
  await a.keyboard.press(shortcut("s"));
  assert.equal((await reply).status(), 200);
  moved.flow.nodes[0].pos = disk().flow.nodes[0].pos;
  assert.ok(moved.flow.nodes[0].pos && moved.flow.nodes[0].pos[0] > 0);
  assert.deepEqual(disk(), moved);
  await a.keyboard.press(shortcut("z"));
  before.flow.nodes[0].pos = moved.flow.nodes[0].pos;
  await save(a, disk, before);
  await a.keyboard.press(shortcut("z"));
  await save(a, disk, annotated("hold"));
  await a.keyboard.press(shortcut("y"));
  await a.keyboard.press(shortcut("y"));
  await save(a, disk, moved);
  await setValue(a, "x", "71");
  await a.keyboard.press(shortcut("z"));
  await save(a, disk, moved);
  await b.goto(url);
  await row(b, "changed").waitFor();
  assert.deepEqual(await displays(b), ["52", "52"]);
});

test("ordinary unchanged Save preserves explicit flags, ordering and implicit defaults", {
  skip: missing,
}, async (t) => {
  const seed = annotated("hold");
  const { a, disk } = await ordinary(t, seed);
  await save(a, disk, seed);
  await save(a, disk, seed);
});

test("recover a queued rename and move as separate steps after reload", { skip: missing }, async (t) => {
  const seed = annotated("hold");
  const { a, b, disk } = await pair(t, seed);
  const release = gate();
  const held = gate();
  let paused = false;
  await a.route("**/__paperboat/hub/live?*", async (route) => {
    if (paused || !route.request().postDataJSON().steps?.length) return route.continue();
    paused = true;
    held.resolve();
    await release.promise;
    await route.abort();
  });
  try {
    await rename(a, "hold", "changed");
    await within("the request of the rename to be held", held.promise);
    await move(a, "x", 49, 24);
    await a.reload();
  } finally {
    release.resolve();
  }
  await button(a, "Recover live draft").waitFor();
  const renamed = annotated("changed");
  const target = structuredClone(renamed);
  target.flow.nodes[0].pos = (await draftDocument(a)).flow.nodes[0].pos;
  assert.ok(target.flow.nodes[0].pos && target.flow.nodes[0].pos[0] > 0);
  assert.deepEqual(await draftDocument(a), target);
  assert.deepEqual(disk(), seed);
  await a.waitForTimeout(500);
  const batches: unknown[] = [];
  a.on("request", (r) => {
    if (r.url().includes("/hub/live?") && r.postDataJSON().steps) batches.push(r.postDataJSON().steps);
  });
  await button(a, "Recover live draft").click();
  await button(a, /Live conflict|Live · saved/).waitFor();
  assert.deepEqual(disk(), target);
  const shared = ({ flow, variables }: StationFlow) => ({ flow, variables });
  assert.deepEqual(batches, [
    [
      { before: shared(seed), after: shared(renamed) },
      { before: shared(renamed), after: shared(target) },
    ],
  ]);
  assert.equal(await draft(a), undefined);
  await row(b, "changed").waitFor();
  assert.deepEqual(await displays(b), ["52", "52"]);
});

function nested(name: string) {
  const doc = masked(name, false);
  assert.ok(doc.flow.groups);
  const inner = doc.flow.groups[0];
  inner.parent = "outer";
  inner.values = { localGain: { expr: `${name} + offset - 1` } };
  doc.flow.nodes[2].params = { value: { expr: "localGain + offset - 1" } };
  doc.flow.groups.push({
    id: "outer",
    kind: "subsystem",
    nodes: [],
    pos: [-80, 140],
    mask: [{ name: "offset", type: "number", value: 1 }],
  });
  return doc;
}

test("a nested instance formula refuses capture and partial writes, retries once and joins a stale view", {
  skip: missing,
}, async (t) => {
  const before = nested("hold"),
    after = nested("changed");
  const { a, b, base, headers, file, disk, fresh, url } = await pair(t, before);
  const original = fs.readFileSync(file);
  const c = await fresh();
  await c.goto(url);
  await row(c, "hold").waitFor();
  await row(a, "hold").click();
  const field = a.locator(".vedit input").first();
  await field.fill("offset");
  await field.press("Enter");
  await a.getByText(/local parameter.*Choose another name/).waitFor();
  assert.equal(await field.inputValue(), "offset");
  assert.equal(await draft(a), undefined);
  assert.deepEqual(fs.readFileSync(file), original);

  fs.chmodSync(file, 0o444);
  const sent = a.waitForRequest((r) => r.url().includes("/hub/live?") && r.postDataJSON().steps?.length);
  await field.fill("changed");
  await field.press("Enter");
  await button(a, "Not saved · retrying").waitFor();
  assert.deepEqual(await draftDocument(a), after);
  await row(b, "hold").waitFor();
  const request = (await sent).postDataJSON();
  assert.equal(request.steps.length, 1);
  const { before: prev, after: next } = request.steps[0];
  const submit = (steps: unknown[]) =>
    ask(`${base}/__paperboat/hub/live?hub=one&path=same.psf`, {
      method: "POST",
      headers,
      body: JSON.stringify({ ...request, steps }),
    });
  const groups = after.flow.groups;
  assert.ok(groups);
  const invalid = [
    { ...next, flow: before.flow },
    { ...next, flow: { ...after.flow, groups: before.flow.groups } },
    { ...next, flow: { ...after.flow, groups: groups.slice(0, 1) } },
    { ...next, flow: { ...after.flow, groups: groups.map((g) => ({ ...g, label: "changed" })) } },
    { ...next, flow: { ...after.flow, groups: groups.map((g) => ({ ...g, mask: [] })) } },
    {
      ...next,
      flow: {
        ...after.flow,
        groups: groups.map((g) => ({ ...g, source: { name: "x", path: "other.pss" } })),
      },
    },
    { ...next, flow: { ...after.flow, groups: groups.map((g) => ({ ...g, values: { localGain: 71 } })) } },
    { ...next, variables: nested("offset").variables, flow: nested("offset").flow },
  ];
  for (const bad of invalid) assert.equal((await submit([{ before: prev, after: bad }])).status, 422);
  // A bad tail must also keep a valid first step off disk.
  const inItself = { ...next, flow: { ...after.flow, groups: groups.map((g) => ({ ...g, parent: g.id })) } };
  assert.equal((await submit([...request.steps, { before: next, after: inItself }])).status, 422);
  assert.deepEqual(fs.readFileSync(file), original);
  assert.deepEqual(await draftDocument(a), after);
  const ack = a.waitForResponse(
    (r) => r.url().includes("/hub/live?") && r.status() === 200 && r.request().postDataJSON().steps?.length,
  );
  fs.chmodSync(file, 0o644);
  assert.equal((await (await ack).json()).version, 1);
  await live(a, 2);
  assert.equal(await draft(a), undefined);
  assert.deepEqual(disk(), after);
  await row(b, "changed").waitFor();
  assert.deepEqual(await displays(b), ["52", "52"]);
  await button(c, "Edit live").click();
  await live(c, 3);
  await row(c, "changed").waitFor();
  assert.deepEqual(await displays(c), ["52", "52"]);
  assert.deepEqual(disk(), after);
});

test("Replace keeps the restored station when station lookup is unavailable", { skip: missing }, async (t) => {
  const { a, file, disk } = await ordinary(t, numbered(34));
  await setValue(a, "y", "86");
  const failed = fileReply(a);
  await a.route("**/__paperboat/hub/file?*", (route) => route.fulfill({ status: 500, body: "No space left" }), {
    times: 1,
  });
  await a.keyboard.press(shortcut("s"));
  assert.equal((await failed).status(), 500);
  assert.deepEqual(disk(), numbered(34));
  await a.route("**/__paperboat/station/find?*", (route) =>
    route.fulfill({ json: { missing: { name: "scratchpad" }, looked: [] } }),
  );
  await restoreDraft(a, numbered(86));
  await a.keyboard.press(shortcut("s"));
  const written = fileReply(a);
  await button(a, "Replace").click();
  assert.equal((await written).status(), 200);
  assert.deepEqual(JSON.parse(fs.readFileSync(file, "utf8")), numbered(86));
});
