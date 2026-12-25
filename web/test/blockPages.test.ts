import assert from "node:assert/strict";
import { test } from "node:test";
import helpIds from "../../docs/export/help-ids.json" with { type: "json" };
import { blockPages, pageNodes } from "../src/flow/blockPages.ts";
import type { FlowNode } from "../src/flow/flowModel.ts";
import type { BlockDef, ToolkitStatus } from "../src/protocol.ts";

const def = (type: string, group: string) => ({ type, group }) as BlockDef;
const node = (id: string, d: BlockDef) =>
  ({ id, type: "block", position: { x: 0, y: 0 }, data: { def: d } }) as FlowNode;
const station = [{ name: "builtin", builtin: true, packages: ["base", "continuous"] }] as ToolkitStatus[];
const listed = new Set(["simplicial.block.constant", "simplicial.block.state-space", "simplicial.block.gain"]);

test("a block of a built-in toolkit has a page when the list names it", () => {
  const page = blockPages(station, listed);
  assert.equal(page(def("constant", "base")), "simplicial.block.constant");
  assert.equal(page(def("state_space", "continuous")), "simplicial.block.state-space", "a hyphen for each _");
  assert.equal(page(def("pid", "continuous")), undefined, "not listed");
  assert.equal(page(def("gain", "rig")), undefined, "a station's own block, whatever its type");
  assert.equal(page(def("gain", "math")), undefined, "a package this station doesn't have built in");
});

test("by default the list is docs/export/help-ids.json", () => {
  const listedNow = helpIds.ids.some((e) => e.id === "simplicial.block.constant");
  assert.equal(blockPages(station)(def("constant", "base")), listedNow ? "simplicial.block.constant" : undefined);
});

test("the canvas's nodes carry the id on React Flow's element, a node made once", () => {
  const mark = pageNodes(blockPages(station, listed));
  const constant = node("c", def("constant", "base")),
    own = node("s", def("spring", "rig"));
  const [first, second] = mark([constant, own]);
  assert.deepEqual(first.domAttributes, { "data-help": "simplicial.block.constant" });
  assert.equal(second, own, "a block with no page is left as it is");
  assert.equal(mark([constant])[0], first, "the same object for the same node");
});
