// End to end: two windows edit one hub flow with subsystems in it. A subsystem is moved, edited inside, made and taken
// apart in one window while the other works on, and one linked to a .pss file is placed in one and seen in both.
import assert from "node:assert/strict";
import { test } from "node:test";
import type { Page } from "playwright-core";
import type { StationFlow } from "../src/protocol.ts";
import { missing, waitFor } from "./harness.ts";
import {
  button,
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
