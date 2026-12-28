// End to end: two windows edit one hub flow with subsystems in it. A subsystem is moved, edited inside, made and taken
// apart in one window while the other works on, and one linked to a .pss file is placed in one and seen in both.
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import { missing, waitFor } from "./harness.ts";
import {
  button,
  gate,
  handle,
  left,
  live,
  move,
  node,
  pair,
  pairFlow,
  setValue,
  subsystem,
  taken,
  wires,
} from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

/** `y` inside a subsystem, `x` and `u` wired beside it. */
const nested: StationFlow = {
  ...pairFlow,
  flow: {
    ...pairFlow.flow,
    groups: [{ id: "inner", kind: "subsystem", label: "Control", nodes: ["y"], pos: [-24, 160] }],
  },
};

const enter = async (p: Page, id: string, inside: string) => {
  await handle(p, id).dblclick();
  await node(p, inside).waitFor();
  await taken(p);
};
const leave = async (p: Page) => {
  await p.locator(".crumbs .crumb").first().click();
  await node(p, "x").waitFor();
  await taken(p);
};
/** Both are still in the live flow, all of it saved. */
const together = async (...pages: Page[]) => {
  for (const p of pages) {
    assert.equal(await button(p, "Live conflict").isVisible(), false);
    await live(p, 2);
  }
};

test("two windows move a subsystem, edit inside it, make one and take it apart", { skip: missing }, async (t) => {
  const { a, b, disk, at } = await pair(t, nested);
  const group = (id: string) => disk().flow.groups?.find((g) => g.id === id);
  const from = await left(b, "inner");

  // one moves it while the other works inside it
  await enter(b, "inner", "y");
  await move(a, "inner", 60, 40);
  await waitFor("its new place", () => group("inner")!.pos![0] > nested.flow.groups![0].pos![0]);
  await setValue(b, "y", "88");
  await waitFor("the value inside it", () => at("y").params?.value === 88);
  await together(a, b);
  await leave(b);
  await waitFor("its place in the other window", async () => (await left(b, "inner")) > from);

  // undo puts back what this window did, and leaves the other's work
  await a.keyboard.press(shortcut("z"));
  await waitFor("its old place", async () => (await left(b, "inner")) === from);
  assert.deepEqual(group("inner")!.pos, nested.flow.groups![0].pos);
  assert.equal(at("y").params?.value, 88);

  // a new one round everything on the canvas, the old one with it
  await a.keyboard.press(shortcut("a"));
  await a.locator(".selection-dialog").getByRole("button", { name: "Group" }).click();
  await a.locator(".sel-pop").getByText("Subsystem", { exact: true }).click();
  await node(b, "inner").waitFor({ state: "detached" });
  const made = disk().flow.groups!.find((g) => g.id !== "inner")!;
  assert.deepEqual([...made.nodes].sort(), ["u", "x"]);
  assert.equal(group("inner")!.parent, made.id);
  await together(a, b);

  // the other takes it apart: all is where it was, in both
  await handle(b, made.id).click();
  await b.locator(".selection-dialog").getByRole("button", { name: "Group" }).click();
  await b.locator(".sel-pop").getByText("Ungroup", { exact: true }).click();
  await node(a, "inner").waitFor();
  assert.deepEqual(disk().flow.groups, nested.flow.groups);
  await together(a, b);

  // its only block deleted: the subsystem stays, empty, in both windows, and undo fills it again
  await enter(a, "inner", "y");
  await node(a, "y").locator(".plate").click();
  await a.keyboard.press("Delete");
  await waitFor("the block gone from the flow", () => !at("y"));
  assert.deepEqual(group("inner")!.nodes, []);
  await together(a, b);
  assert.equal(await node(b, "inner").count(), 1);
  await a.keyboard.press(shortcut("z"));
  await waitFor("the block back", () => at("y")?.params?.value === 88);
  assert.deepEqual(group("inner")!.nodes, ["y"]);
  await together(a, b);
});

test("a subsystem file placed in one window is in the other, with its inside", { skip: missing }, async (t) => {
  const { a, b, disk } = await pair(t, pairFlow, subsystem);
  await a.locator(".menubar .menu-title").getByText("Edit", { exact: true }).click();
  await a.locator(".menu .menu-item").getByText("Place a subsystem file").click();
  await a.locator(".open-file .file-row").filter({ hasText: "part.pss" }).click();
  await a.locator(".open-file").getByRole("button", { name: "Open", exact: true }).click();
  await waitFor("it in the flow", () => disk().flow.groups?.length === 1);
  const placed = disk().flow.groups![0];
  assert.equal(placed.source?.path, "part.pss");
  assert.deepEqual(placed.nodes, []);
  await together(a, b);

  // its inside comes from the file, never into the flow
  await enter(b, placed.id, `${placed.id}/y`);
  await leave(b);
  const from = await left(a, placed.id);
  await move(b, placed.id, 60, 30);
  await waitFor("its place in the first window", async () => (await left(a, placed.id)) > from);
  assert.equal(disk().flow.nodes.length, pairFlow.flow.nodes.length);
  assert.equal(await wires(b).count(), 1);
  await together(a, b);

  await a.keyboard.press(shortcut("z"));
  await together(a, b);
});

test("a linked file that changed gets its new sum by a Save, from either of two windows", {
  skip: missing,
}, async (t) => {
  const sum = (text: string) => createHash("sha256").update(text).digest("hex");
  const before = "0".repeat(64); // the file as it was when the flow was saved
  const seed = structuredClone(pairFlow);
  seed.flow.groups = [
    {
      id: "part",
      kind: "subsystem",
      nodes: [],
      pos: [-24, 400],
      source: { name: "part", path: "part.pss", sha256: before },
    },
  ];
  const { a, b, disk, folder, url, fresh } = await pair(t, seed, subsystem);
  const written = (at = disk()) => at.flow.groups![0].source!.sha256;
  await together(a, b);
  assert.equal(written(), before, "nobody saved: the file is as it was");

  // a copy of the live flow has the file as its window found it
  const c = await fresh();
  await c.goto(url);
  await node(c, "x").waitFor();
  await taken(c);
  await button(c, "Edit live").click();
  await live(c, 3);
  await c.locator(".menubar .menu-title").getByText("File", { exact: true }).click();
  await c.locator(".menu .menu-item").getByText("Save as…").click();
  await c.getByLabel("File name", { exact: true }).fill("copy");
  await button(c, "Save").click();
  await c.locator(".toast").filter({ hasText: "Saved copy.psf" }).waitFor();
  assert.equal(written(JSON.parse(fs.readFileSync(path.join(folder, "copy.psf"), "utf8"))), sum(subsystem));
  assert.equal(written(), before);
  await c.context().close();
  await together(a, b);

  // b hears nothing of a's Save before its own: the same source from both is no clash
  const held = gate();
  await b.route("**/__paperboat/hub/live?*", async (route) => {
    if (route.request().postDataJSON().route === "here") await held.promise;
    await route.continue();
  });
  await a.keyboard.press(shortcut("s"));
  await waitFor("the new sum", () => written() === sum(subsystem));
  await b.keyboard.press(shortcut("s"));
  await b.locator(".toast").filter({ hasText: "Saved same.psf" }).waitFor();
  held.resolve();
  await b.unroute("**/__paperboat/hub/live?*");
  await together(a, b);

  // Undo takes back what a did, never the sum
  const from = await left(b, "part");
  await move(a, "part", 60, 40);
  await waitFor("its new place", async () => (await left(b, "part")) > from);
  await a.keyboard.press(shortcut("z"));
  await waitFor("its old place", async () => (await left(b, "part")) === from);
  await together(a, b);
  assert.equal(written(), sum(subsystem));

  // the file changes again; b opens the flow anew and saves, and a, which had the old one, takes the new inside
  const next = subsystem.replace('"name":"hold",', '"name":"hold","label":"Held",');
  assert.notEqual(next, subsystem);
  fs.writeFileSync(path.join(folder, "part.pss"), next);
  await b.goto(url);
  await node(b, "x").waitFor();
  await taken(b);
  await button(b, "Edit live").click();
  await live(b, 2);
  assert.equal(written(), sum(subsystem));
  await b.keyboard.press(shortcut("s"));
  await waitFor("the newer sum", () => written() === sum(next));
  await node(a, "part").locator(".param-label").filter({ hasText: "Held" }).waitFor();
  await together(a, b);
});
