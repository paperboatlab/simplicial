// The run's keys (src/runKeys.ts): which key going down is for the run's Key blocks.
import assert from "node:assert/strict";
import { test } from "node:test";
import { runKey } from "../src/runKeys.ts";

/** What has the focus: a tag, inside what `within` matches. */
const at = (tagName: string, ...within: string[]) =>
  ({ tagName, closest: (s: string) => (within.includes(s) ? {} : null) }) as unknown as EventTarget;
const body = at("BODY");
const press = (code: string, more: Partial<KeyboardEvent> = {}) => ({
  key: code === "Space" ? " " : code.replace("Key", "").toLowerCase(),
  code,
  repeat: false,
  isComposing: false,
  defaultPrevented: false,
  target: body,
  ctrlKey: false,
  metaKey: false,
  altKey: false,
  ...more,
});

test("a key is the run's once, not again as it repeats", () => {
  assert.ok(runKey(press("KeyW"), null));
  assert.ok(runKey(press("Space"), null));
  assert.ok(runKey(press("ShiftLeft", { key: "Shift" }), null));
  assert.ok(!runKey(press("KeyW", { repeat: true }), null));
});

test("typing, the menus' keys, a shortcut and a key the page took are not the run's", () => {
  assert.ok(!runKey(press("KeyW", { target: at("INPUT") }), null));
  assert.ok(!runKey(press("KeyW", { isComposing: true }), null));
  assert.ok(!runKey(press("KeyW", { target: at("DIV", "[data-own-keys]") }), null));
  for (const m of ["ctrlKey", "metaKey", "altKey", "defaultPrevented"] as const)
    assert.ok(!runKey(press("KeyW", { [m]: true }), null), m);
  assert.ok(runKey(press("AltLeft", { key: "Alt", altKey: true }), null)); // Alt and Shift by themselves are keys too
  assert.ok(!runKey(press("ControlLeft", { key: "Control", ctrlKey: true }), null)); // Ctrl and Cmd are the window's
  assert.ok(!runKey(press("MetaRight", { key: "Meta", metaKey: true }), null));
});

test("Space presses the button the keyboard is on; the one a click left the focus on lets the run have it", () => {
  const stop = at("BUTTON", "[data-own-keys]", ".run-player");
  assert.ok(!runKey(press("Space", { target: stop }), null));
  assert.ok(!runKey(press("Enter", { key: "Enter", target: stop }), null));
  assert.ok(runKey(press("Space", { target: stop }), stop));
  assert.ok(runKey(press("KeyW", { target: stop }), null));
});
