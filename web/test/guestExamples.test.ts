// The examples for a person of a shared hub (src/guestExamples.ts): the kit's rows, worded as what they can do here.
import assert from "node:assert/strict";
import { test } from "node:test";
import type { Example } from "@paperboatlab/ui";
import { guestExampleCommands } from "../src/guestExamples.ts";

const example = (id: string, name: string, more: Partial<Example> = {}): Example => ({
  id,
  name,
  app: "simplicial",
  kind: "folder",
  description: "",
  path: "",
  ...more,
});

test("an example copies into the hub; one of a package the host doesn't have only says so", () => {
  const copied: string[] = [];
  const missing: string[] = [];
  const commands = guestExampleCommands(
    [
      example("simplicial/cart", "Cart", { source: "bundled", package: "simplicial" }),
      example("optimization/sweep", "Sweep", { source: "index", package: "optimization", version: "0.2.0" }),
    ],
    (id, name) => copied.push(`${id} ${name}`),
    (e) => missing.push(e.package!),
  );
  assert.deepEqual(
    commands.map((c) => c.label),
    ["Copy example: Cart", "Copy example: Sweep"],
  );
  assert.equal(commands[1].meta, "needs optimization");
  commands[0].run!();
  commands[1].run!();
  assert.deepEqual(copied, ["simplicial/cart Cart"]);
  assert.deepEqual(missing, ["optimization"]);
});
