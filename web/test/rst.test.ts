// The reStructuredText of a toolkit in a repository of its own as Markdown (web/scripts/rst.ts), and where the
// toolkits' docs find it in the toolkit's folder (sourceOf).
import assert from "node:assert/strict";
import path from "node:path";
import { test } from "node:test";
import { rstToMarkdown } from "../scripts/rst.ts";
import { sourceOf } from "../scripts/toolkitDocs.ts";

test("titles, literals, links, lists, code blocks and tables; a toctree is left to the hub", () => {
  const md = rstToMarkdown(
    [
      "math",
      "====",
      "",
      "Pointwise ``erf`` and `elementwise <https://example.org/a.html#b>`_ and",
      "see `Flows",
      "<https://example.org/flow>`_. A `base <../base/>`_ block.",
      "",
      ".. toctree::",
      "   :maxdepth: 1",
      "",
      "   blocks/index",
      "",
      "Matrices",
      "--------",
      "",
      "- ``a`` joins ``b``",
      "  and more",
      "- *c*",
      "",
      ".. code-block:: toml",
      "",
      "   [[blocks]]",
      '   use = "x"',
      "",
      ".. list-table::",
      "   :header-rows: 1",
      "",
      "   * - Block",
      "     - form",
      "   * - ``if``",
      "     - a | b",
      "",
      "Run it::",
      "",
      "   $ run",
      "",
    ].join("\n"),
  );
  assert.equal(
    md,
    [
      "# math",
      "",
      "Pointwise `erf` and [elementwise](https://example.org/a.html#b) and",
      "see [Flows](https://example.org/flow). A [base](../base/index.md) block.",
      "",
      "## Matrices",
      "",
      "- `a` joins `b`",
      "  and more",
      "- *c*",
      "",
      "```toml",
      "[[blocks]]",
      'use = "x"',
      "```",
      "",
      "| Block | form |",
      "| --- | --- |",
      "| `if` | a \\| b |",
      "",
      "Run it:",
      "",
      "```",
      "$ run",
      "```",
      "",
    ].join("\n"),
  );
});

test("a block's prose starts its titles under the page's own", () => {
  assert.equal(rstToMarkdown("Kind\n----\n\nText.\n", { level: 2 }), "## Kind\n\nText.\n");
});

test("a construct it lacks fails, naming it", () => {
  assert.throws(() => rstToMarkdown(".. note::\n\n   hi\n", { file: "x.rst" }), /x\.rst:1: .*note/);
  assert.throws(() => rstToMarkdown("See :ref:`x`.\n", { file: "x.rst" }), /role/);
  assert.throws(() => rstToMarkdown("Title\n===\n", { file: "x.rst" }), /shorter/);
});

test("a toolkit's folder gives its texts as Markdown, whichever way they are written", () => {
  const rig = sourceOf(path.join(import.meta.dirname, "fixtures/toolkit/src/rig"));
  // the toolkit's own page, a block with a doc.rst, one with a page under docs/blocks, one with a doc.md, one with none
  assert.match(rig.text("docs/index.md") ?? "", /^# rig\n\nA fixture toolkit: [\s\S]*\n## Water\n\nA flow of `1` is/);
  assert.match(
    rig.text("start/doc.md") ?? "",
    /^A run has one `start`\.\n\n## Kind\n\nIt has no input: see \[Flows\]\(/,
  );
  assert.equal(rig.text("valves/doc.md"), "An output for each of `names`, open while `u` is above `0`.\n");
  assert.match(rig.text("pump/doc.md") ?? "", /^Moves water into the tank/);
  assert.equal(rig.text("tank_level/doc.md"), undefined);
  assert.ok(!rig.text("docs/index.md")?.includes("toctree"));
});
