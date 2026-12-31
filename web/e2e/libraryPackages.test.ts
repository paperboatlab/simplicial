// End to end: a package's blocks go under the package's label, and the block library, quick add and Ctrl K find them by
// its name and by the words its description gives (Paperboat's list, `paperboat list`). The real engine, station and
// page; two blocks of a package put into the station's catalog, and the list answered for them.
import assert from "node:assert/strict";
import { test } from "node:test";
import type { BlockDef, ServerMsg } from "../src/protocol.ts";
import { missing } from "./harness.ts";
import { pairFlow, taken, windows } from "./liveFixture.ts";
import { shortcut } from "./shortcuts.ts";

const GROUP = "greenhouse-kit";
const row = (id: string, label: string, more: object) => ({
  id,
  kind: id.split(":")[0],
  label,
  installed: true,
  ...more,
});
const LIST = [
  row(`package:${GROUP}`, "Water and Air", { package: GROUP, alias: ["horticulture"] }),
  row(`block:${GROUP}/greenhouse_fan`, "Greenhouse fan", { package: GROUP, alias: ["airflow"] }),
  row(`block:${GROUP}/soil_probe`, "Soil probe", { package: GROUP, alias: ["moisture"] }),
];

test("a package's blocks: its label as their heading, found by its name and its words", {
  skip: missing,
  timeout: 120_000,
}, async (t) => {
  const { a, station, url, errors } = await windows(t, pairFlow);
  await a.route(/__paperboat\/list/, (route) => route.fulfill({ json: LIST }));
  await a.routeWebSocket(new RegExp(`localhost:${station}`), (socket) => {
    const server = socket.connectToServer();
    socket.onMessage((m) => server.send(m));
    server.onMessage((m) => {
      if (typeof m !== "string") return socket.send(m);
      const message = JSON.parse(m) as ServerMsg;
      if (message.type !== "catalog") return socket.send(m);
      const like = message.blocks.find((b) => b.type === "gain") as BlockDef;
      const of = (type: string, label: string): BlockDef => ({ ...like, type, label, group: GROUP, description: "" });
      const blocks = [...message.blocks, of("greenhouse_fan", "Greenhouse fan"), of("soil_probe", "Soil probe")];
      socket.send(JSON.stringify({ ...message, blocks }));
    });
  });
  await a.goto(url);
  await taken(a);
  await a.locator(".pg-flow").getByRole("button", { name: "Add block" }).click();
  const library = a.locator(".block-library");
  await library.locator(".tk-block").first().waitFor();

  const heading = library.locator(".lib-cards .tk-section-head .group-label").filter({ hasText: /Water/ });
  await heading.waitFor();
  assert.equal(await heading.textContent(), "Water and Air");
  await library.locator('.lib-nav .tk-row[data-toolkit="Water and Air"]').click();
  const names = () => library.locator(".lib-cards .tk-block b").allTextContents();
  assert.deepEqual(await names(), ["Greenhouse fan", "Soil probe"]);
  await library.locator(".lib-nav .tk-row").first().click(); // All

  const search = library.locator('input[aria-label="Search blocks"]');
  for (const [typed, found] of [
    ["water", ["Greenhouse fan", "Soil probe"]],
    ["horticulture", ["Greenhouse fan", "Soil probe"]],
    ["moisture", ["Soil probe"]],
  ] as const) {
    await search.fill(typed);
    await a.waitForFunction(
      (n) => document.querySelectorAll(".block-library .lib-cards .tk-block").length === n,
      found.length,
    );
    assert.deepEqual(await names(), [...found], typed);
  }
  // the first Escape takes the typed words out (the kit's find field), the second closes
  await a.keyboard.press("Escape");
  assert.equal(await search.inputValue(), "");
  await a.keyboard.press("Escape");
  await library.waitFor({ state: "detached" });

  // quick add at the pointer, and Ctrl K
  for (const open of ["/", shortcut("k")]) {
    const canvas = a.locator(".pg-flow .react-flow__pane");
    await canvas.hover({ position: { x: 300, y: 300 } });
    await a.keyboard.press(open);
    const box = a.locator(".search");
    await box.locator("input").fill("water");
    await box.locator(".search-row").filter({ hasText: "Soil probe" }).waitFor();
    await box.locator(".search-row").filter({ hasText: "Greenhouse fan" }).waitFor();
    // quick add heads them with the package's label; Ctrl K says it on each block's row
    const label =
      open === "/" ? box.locator(".search-group") : box.locator(".search-row").filter({ hasText: "Soil probe" });
    assert.match((await label.allTextContents()).join(), /Water and Air/, open);
    await box.locator("input").fill("moisture");
    await box.locator(".search-row").filter({ hasText: "Soil probe" }).waitFor();
    await a.keyboard.press("Escape");
    await box.waitFor({ state: "detached" });
  }
  assert.deepEqual(errors, []);
});
