// End to end: the menus of a selection's own keys. Escape closes the menu, and only the next one ends the selection.
import assert from "node:assert/strict";
import { test } from "node:test";
import { missing } from "./harness.ts";
import { node, ordinary, pairFlow } from "./liveFixture.ts";

test("Escape in a selection's menu leaves the selection", { skip: missing }, async (t) => {
  const { a } = await ordinary(t, pairFlow);
  const picked = a.locator(".pg-flow .react-flow__node.selected");
  await node(a, "x").locator(".plate").click();
  await picked.waitFor();
  for (const menu of ["Comment", "Group"]) {
    await a.locator(".selection-dialog").getByRole("button", { name: menu }).click();
    await a.locator(".sel-pop").waitFor();
    await a.keyboard.press("Escape");
    await a.locator(".sel-pop").waitFor({ state: "detached" });
    await a.waitForTimeout(100); // the selection would end just after the key
    assert.equal(await picked.count(), 1, menu);
  }
  await a.keyboard.press("Escape");
  await picked.waitFor({ state: "detached" });
});
