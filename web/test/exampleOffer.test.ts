// An example of a package you don't have: what the toast says when its install is refused.
import assert from "node:assert/strict";
import { test } from "node:test";
import { failed } from "../src/docs.ts";

test("a refused install says why, not the steps before it, and has all of it behind Details", () => {
  const said = `paperboat: index lab: offline: using the cache from yesterday
checking scipy against your packages (python)…
paperboat: pendulum 0.2.0 was not installed: scipy can't be installed: it conflicts with your packages, or can't be resolved; nothing was changed:
scipy 1.11 needs numpy below 1.28; you have 2.1 (from vision)`;
  const news = failed("simplicial.msg.package-not-installed", new Error(said), { package: "pendulum" });
  assert.deepEqual(
    [news.title, news.detail, news.state, news.msg],
    [
      "pendulum wasn't installed",
      "pendulum 0.2.0 was not installed: scipy can't be installed: it conflicts with your packages, or can't be resolved; nothing was changed",
      "failed",
      "simplicial.msg.package-not-installed",
    ],
  );
  assert.deepEqual(
    news.actions?.map((a) => a.label),
    ["Details"],
  );
});

test("a refusal of one line is that line, with nothing more to show", () => {
  const news = failed("simplicial.msg.package-not-installed", new Error("no network"), { package: "pendulum" });
  assert.deepEqual([news.detail, news.actions], ["no network", undefined]);
});
