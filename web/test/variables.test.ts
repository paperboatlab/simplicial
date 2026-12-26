import assert from "node:assert/strict";
import { test } from "node:test";
import { makeNode, type BlockNode } from "../src/flow/flowModel.ts";
import type { BlockDef, ParamValue, Station, Variables } from "../src/protocol.ts";
import { renameDefinitions } from "../src/flow/variableBindings.ts";
import { diff } from "../src/project.ts";
import {
  keptByObjects,
  newVariable,
  renamedIn,
  renamedKept,
  renamedObjects,
  renameRef,
  restoredObjects,
  usedAnew,
  withObjects,
  withVariable,
} from "../src/variableEdits.ts";

test("a new variable takes a free name; a rename follows into formulas and bound params", () => {
  const list: Variables = [
    { name: "x", type: "number", value: 1 },
    { name: "k", type: "number", expr: "x * 2" },
  ];
  assert.equal(newVariable(list).name, "x_2");
  // another app's live variables keep their names too
  assert.equal(newVariable(list, [{ name: "x_2", type: "number", value: 4 }]).name, "x_3");
  assert.deepEqual(newVariable([]), { name: "x", type: "number", value: 0 });
  const renamed = withVariable(list, "x", { name: "mass", type: "number", value: 1 });
  assert.deepEqual(
    renamed.map((v) => v.name),
    ["mass", "k"],
  );
  assert.equal(renamed[1].expr, "mass * 2");
  assert.deepEqual(renameRef({ var: "x" }, "x", "mass"), { var: "mass" });
  assert.deepEqual(renameRef({ expr: "x + 1" }, "x", "mass"), { expr: "mass + 1" });
  assert.equal(renameRef(3, "x", "mass"), 3);
});

test("a rename rebinds the blocks that use the variable; the others stay the same nodes", () => {
  const def: BlockDef = {
    type: "gain",
    label: "Gain",
    kind: "function",
    inputs: [],
    outputs: [],
    params: [{ id: "k", type: "number", default: 1 }],
  };
  const bound = makeNode(def, "g1", 0, 0, { k: { var: "x" } });
  const plain = makeNode(def, "g2", 0, 0, { k: 3 });
  const formula = makeNode(def, "g3", 0, 0, { k: { expr: "x * 2" } });
  const [a, b, c] = renamedIn([bound, plain, formula], "x", "mass") as BlockNode[];
  assert.deepEqual(a.data.params, { k: { var: "mass" } });
  assert.equal(b, plain);
  assert.deepEqual(c.data.params, { k: { expr: "mass * 2" } });
  assert.deepEqual(bound.data.params, { k: { var: "x" } }); // the old nodes untouched
});

const bound = (props: Record<string, ParamValue>): Station => ({
  objects: [
    { id: "cart", type: "cart", props },
    { id: "rail", type: "rail", props: { length: 2 } },
  ],
});
const named = (...names: string[]): Variables => names.map((name) => ({ name, type: "number", value: 1 }));

test("a rename follows into the station objects; a variable one uses can't be removed", () => {
  const station = bound({ mass: { var: "m" }, damping: { expr: "m / 10" }, colour: "red" });
  const renamed = renamedObjects(station, "m", "weight") as Station;
  assert.deepEqual(renamed.objects[0].props, {
    mass: { var: "weight" },
    damping: { expr: "weight / 10" },
    colour: "red",
  });
  assert.equal(renamed.objects[1], station.objects[1]);
  assert.equal(renamedObjects(station, "g", "gravity"), station);
  assert.equal(renamedObjects(station, "g"), station);
  assert.equal(renamedObjects(null, "m", "weight"), null);
  assert.throws(() => renamedObjects(station, "m"), /^Error: The flow still uses "m"\. Change its bindings first\.$/);
  // a live variable's name that a property uses is taken, as for a block's param
  assert.throws(() => renamedObjects(station, "g", "m", named("m")), /already uses "m"/);
  // the station binds the property itself: the flow gets an override with the new name
  const starter = { station, variables: named("m") };
  assert.deepEqual(diff(starter, { station: renamed, variables: named("weight") }).overrides, {
    objects: { cart: { props: { mass: { var: "weight" }, damping: { expr: "weight / 10" } } } },
  });
});

test("in a live flow a variable that an object uses keeps its name, whether the file or this window says so", () => {
  const saved = {
    objects: { cart: { props: { mass: { var: "m" } } } },
    added: [{ id: "rail-2", type: "rail", props: { length: { expr: "2 * g" } } }],
  };
  const window = bound({ damping: { var: "c" } });
  const says = (name: string, change: "rename" | "remove") =>
    new RegExp(`^Error: The station uses "${name}": ${change} it when this flow isn't edited live\\.$`);
  for (const name of ["m", "g", "c"]) {
    assert.throws(() => keptByObjects(name, "rename", saved, window), says(name, "rename"));
  }
  // for a removal only the file is asked: what this window alone says, its own refusal tells
  assert.throws(() => keptByObjects("m", "remove", saved), says("m", "remove"));
  assert.throws(() => keptByObjects("g", "remove", saved), says("g", "remove"));
  assert.doesNotThrow(() => keptByObjects("c", "remove", saved));
  assert.doesNotThrow(() => keptByObjects("x", "rename", saved, window));
  assert.doesNotThrow(() => keptByObjects("x", "rename", undefined, null));
});

test("Undo and Redo take a rename back in the station objects, and nothing else there", () => {
  // `mass` used the new name before the rename, `both` the old one beside it
  const before = bound({ k: { var: "m" }, mass: { var: "weight" }, both: { expr: "m + weight" }, colour: "red" });
  const after = renamedObjects(before, "m", "weight") as Station;
  // then the Station page changed another property and bound one more
  const later: Station = {
    objects: [{ ...after.objects[0], props: { ...after.objects[0].props, colour: "blue" } }, after.objects[1]],
  };
  const undone = restoredObjects(later, before, named("weight"), named("m")) as Station;
  assert.deepEqual(undone.objects[0].props, { ...before.objects[0].props, colour: "blue" });
  const redone = restoredObjects(undone, later, named("m"), named("weight")) as Station;
  assert.deepEqual(redone.objects[0].props, later.objects[0].props);
  // bound to the new name since the rename, on an object it had and on one added after: both take the old name
  const since: Station = {
    objects: [
      { ...after.objects[0], props: { ...after.objects[0].props, colour: { var: "weight" } } },
      { id: "new", type: "cart", props: { k: { expr: "2 * weight" } } },
    ],
  };
  const back = restoredObjects(since, before, named("weight"), named("m")) as Station;
  assert.deepEqual(back.objects[0].props, { ...before.objects[0].props, colour: { var: "m" } });
  assert.deepEqual(back.objects[1].props, { k: { expr: "2 * m" } });
  assert.deepEqual(
    (restoredObjects(back, after, named("m"), named("weight")) as Station).objects.map((o) => o.props),
    since.objects.map((o) => o.props),
  );
  // a property that used the new name before the rename keeps it, changed since or not
  const own: Station = { objects: [{ ...after.objects[0], props: { mass: { expr: "weight * 3" } } }] };
  assert.equal(restoredObjects(own, before, named("weight"), named("m")), own);
  // a step that is no rename leaves the station as it is
  assert.equal(restoredObjects(later, before, named("weight", "g"), named("weight")), later);
  assert.equal(restoredObjects(later, before, named("weight"), named("weight")), later);
});

test("the changes that don't fit the station follow a rename, and a variable they use stays", () => {
  const gone = {
    key: "objects.gone",
    why: "no object gone",
    part: { objects: { gone: { props: { k: { var: "m" } } } } },
  };
  const own = {
    key: "added.cart",
    why: "it has its own cart",
    part: { added: [{ id: "cart", type: "cart", props: { k: { expr: "2 * m" } } }] },
  };
  const other = { key: "variables.g", why: "no variable g", part: { variables: { g: 1 } } };
  const [a, b, c] = renamedKept([gone, own, other], "m", "w");
  assert.deepEqual(a.part, { objects: { gone: { props: { k: { var: "w" } } } } });
  assert.deepEqual(b.part.added?.[0].props, { k: { expr: "2 * w" } });
  assert.equal(c, other);
  assert.throws(() => renamedKept([gone], "m"), /^Error: The flow still uses "m"\. Change its bindings first\.$/);
  assert.throws(() => renamedKept([own], "m"), /still uses "m"/);
  assert.doesNotThrow(() => renamedKept([gone, own, other], "g"));
});

test("the station is told its objects again when a name they use is new", () => {
  const station = bound({ mass: { var: "m" } });
  assert.equal(usedAnew(station, [], named("m")), true);
  assert.equal(usedAnew(station, named("x"), named("m")), true);
  assert.equal(usedAnew(station, [{ name: "m", type: "text", value: "" }], named("m")), true);
  assert.equal(usedAnew(station, named("m"), [{ name: "m", type: "number", value: 7 }]), false);
  assert.equal(usedAnew(station, [], named("x")), false);
  assert.equal(usedAnew(null, [], named("m")), false);
});

test("a name that no variable has is still refused when it would make a loop", () => {
  const list: Variables = [
    { name: "kp", type: "number", expr: "kq / 5" },
    { name: "a", type: "number", expr: "p + 1" },
    { name: "p", type: "number", value: 1 },
  ];
  assert.throws(() => renameDefinitions(list, "kp", "kq"), /^Error: A formula already uses "kq"/);
  // through another formula too: what `a` uses is named after it
  const chain: Variables = [...list.slice(1, 2), { name: "p", type: "number", expr: "kq * 2" }];
  assert.throws(() => renameDefinitions(chain, "a", "kq"), /^Error: A formula already uses "kq"/);
  // no loop: the name is free to take
  assert.equal(renameDefinitions(list, "p", "kq")[0].expr, "kq / 5");
});

test("the station is told the variables and the objects so that neither is checked against what is gone", () => {
  const station = bound({ mass: { var: "weight" } });
  const [first, second, third] = withObjects(named("m", "g"), named("weight"), station);
  // both names while the objects change, then the list as it is
  assert.deepEqual(first, { type: "variables.set", variables: [...named("weight"), ...named("m", "g")] });
  assert.deepEqual(second, { type: "station.set", station });
  assert.deepEqual(third, { type: "variables.set", variables: named("weight") });
  assert.equal(withObjects(named("m"), named("m", "g"), station).length, 2);
});
