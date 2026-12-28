import assert from "node:assert/strict";
import { test } from "node:test";
import schema from "../../protocol/schema/paperboat-0.schema.json" with { type: "json" };
import { initial, reduce } from "../src/engine.ts";

// The protocol's list of what a station sends (`toUI`) against what the page takes: a type that is there and unknown
// here is a warning in the Console at every such message (run.seeds, from a run with a noise block).
test("the page knows every message a station sends, as the protocol lists them", () => {
  const unknown = schema.$defs.toUI.properties.type.enum.filter((type) => {
    try {
      const said = reduce(initial, { type } as never).logs;
      return said.some((line) => line.text.startsWith("ignored unknown message type"));
    } catch {
      return false; // it has a handler, which wants the message's fields
    }
  });
  assert.deepEqual(unknown, []);
});
