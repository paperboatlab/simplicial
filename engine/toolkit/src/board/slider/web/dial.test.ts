import assert from "node:assert/strict";
import { test } from "node:test";
import { number, start, unworked } from "../../web/settings.ts";

test("a number setting: as it stands, a text's, or its bound variable's", () => {
  assert.equal(number(2.5), 2.5);
  assert.equal(number(true), 1);
  assert.equal(number(" 0.5 "), 0.5);
  assert.equal(number(""), undefined);
  assert.equal(number("1 cm"), undefined);
  assert.equal(number(undefined), undefined);
  const flow = { variables: [{ name: "top", value: 20 }, { name: "twice" }], varValues: { twice: 40 } };
  assert.equal(number({ var: "top" }, flow), 20);
  assert.equal(number({ var: "twice" }, flow), 40, "a variable that is a formula: what the engine made of it");
  assert.equal(number({ var: "top" }, { ...flow, varValues: { top: 30 } }), 30, "changed during a run");
  assert.equal(number({ var: "gone" }, flow), undefined);
  assert.equal(number({ expr: "2 * top" }, flow), undefined);
});

test("where a control stands before a run is where the engine starts it", () => {
  // as the engine's test (interactive_test.cpp) has them
  assert.equal(start(12, 0, 10, undefined), 10);
  assert.equal(start(0, 1, 10, undefined), 1);
  assert.equal(start(4.4, 0, 10, 3), 3);
  assert.equal(start(2.6, 1, 11, 3), 4);
  assert.equal(start(10.9, 1, 11, 3), 10);
  assert.equal(start(0.3, 0, 1, 0.1), 0.3);
  assert.equal(start(1.5, -5, 5, 0), 1.5);
});

test("a range or start the page has no number for is not drawn as some other one", () => {
  const flow = { variables: [{ name: "top", value: 20 }], varValues: {} };
  assert.equal(unworked({ expr: "2 * top" }, flow), true);
  assert.equal(unworked({ var: "twice" }, flow), true, "the station hasn't said it");
  assert.equal(unworked({ var: "top" }, flow), false);
  assert.equal(unworked(3, flow), false);
  assert.equal(unworked(undefined, flow), false, "a setting left alone has its default");
});
