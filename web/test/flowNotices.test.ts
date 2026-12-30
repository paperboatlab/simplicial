// The questions before a flow opens on a station that isn't this window's (src/flowNotices.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import {
  cantFindNotice,
  hostStationNotice,
  notThisNotice,
  openStationNotice,
  otherScratchpadNotice,
  otherStationNotice,
  startedOtherNotice,
} from "../src/flowNotices.ts";

const labels = (n: { actions: { label: string; primary?: boolean }[] }) =>
  n.actions.map((a) => (a.primary ? `*${a.label}` : a.label));
const none = () => {};

test("E1: Find the station… only in a hub; Open without a station; Cancel last", () => {
  const made = { name: "cart", version: "0.2.0", path: "../cart.pst" };
  const inHub = cantFindNotice(made, "f.psf", [["../cart.pst", "not there"]], { find: none, without: none });
  assert.equal(inHub.title, "Can't find cart 0.2.0");
  assert.match(inHub.text[0], /^f\.psf is a flow on cart, and points to \.\.\/cart\.pst, which isn't there\. /);
  assert.deepEqual(labels(inHub), ["*Find the station…", "Open without a station", "Cancel"]);
  const outside = cantFindNotice({ name: "cart" }, "f.psf", undefined, { without: none });
  assert.deepEqual(labels(outside), ["Open without a station", "Cancel"]);
  assert.match(outside.text[0], /^f\.psf is a flow on cart\. No station called cart/);
});

test("a shared hub's unpackaged station: the host's to use, with the command that packages it", () => {
  const n = hostStationNotice({ name: "furuta", version: "0.1.0" }, "paperboat pack stations/furuta", none);
  assert.equal(n.title, "furuta is an unpackaged station");
  assert.deepEqual(n.text, ["Only the host can use it. To share it, the host runs:"]);
  assert.equal(n.command, "paperboat pack stations/furuta");
  assert.deepEqual(labels(n), ["Open without a station", "Cancel"]);
  const bare = hostStationNotice({ name: "py" }, undefined, none);
  assert.deepEqual(bare.text, ["Only the host can use it."]);
  assert.equal(bare.command, undefined);
});

test("another Simplicial's scratchpad on the port: it says so and what to do", () => {
  const n = otherScratchpadNotice("f.psf", 51301, none);
  assert.equal(n.title, "Another scratchpad is using port 51301");
  assert.match(n.text[0], /^f\.psf needs .* Stop the other one, then restart Simplicial\.$/);
  assert.deepEqual(labels(n), ["Open without a station", "Cancel"]);
});

test("E5 for a flow this window may take: Open on its station stands between New window and Switch", () => {
  const act = { switch: none, newWindow: none, here: none };
  const n = otherStationNotice("motor-speed.psf", "MotorRig", "scratchpad", act);
  assert.equal(n.title, "Another station");
  assert.deepEqual(n.text, [
    "motor-speed.psf is a flow on the scratchpad, and this window works on MotorRig. " +
      "Switch it to the scratchpad, or open the flow on MotorRig.",
  ]);
  // the dialog draws the list from the right: Cancel, New window, Open on MotorRig, Switch
  assert.deepEqual(labels(n).toReversed(), ["Cancel", "New window", "Open on MotorRig", "*Switch"]);
  const back = otherStationNotice("f.psf", "scratchpad", "cart", act);
  assert.equal(back.actions[1].label, "Open on the scratchpad");
});

test("E5 and a .pst: Switch, New window, Cancel", () => {
  const e5 = otherStationNotice("f.psf", "pendulum", "cart", { switch: none, newWindow: none });
  assert.equal(e5.title, "Another station"); // a noun, as every title is (#659)
  assert.match(
    e5.text[0],
    /^f\.psf is a flow on cart, and this window works on pendulum\. Switch it to cart, or open f\.psf in a new window and keep pendulum here\.$/,
  );
  assert.deepEqual(labels(e5), ["*Switch", "New window", "Cancel"]);
  const pst = openStationNotice("pendulum", "cart", { switch: none, newWindow: none });
  assert.equal(pst.title, "Another station");
  assert.match(pst.text[0], /^This window works on pendulum\. Switch it to cart to see its page/);
});

test("#263 and Find the station…'s other station: open it here, or Cancel", () => {
  assert.deepEqual(labels(startedOtherNotice("f", "cart", "cart-engine", none)), ["*Open on this station", "Cancel"]);
  const n = notThisNotice("f", { name: "cart", version: "0.3.0" }, { name: "pend" }, none);
  assert.equal(n.title, "This is cart, not pend");
  assert.match(n.text[0], /^Open f on cart 0\.3\.0\?/);
  assert.deepEqual(labels(n), ["*Use it", "Cancel"]);
});
