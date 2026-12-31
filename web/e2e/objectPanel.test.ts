// End to end: the properties of a station's object, over the 3D view. A number's well is as wide as its text, so a long
// number or formula beside a unit made the whole panel scroll sideways, every value cut at its right edge.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { type TestContext, test } from "node:test";
import { startApp, tempDir, testEnv } from "./harness.ts";
import { HOST, skip as noStation, STATION_SOURCE } from "./stationFixture.ts";

/** The properties of the test station's object with `unit` on its `k`, and what of them lies past the panel. */
async function panel(t: TestContext, unit: string) {
  const tmp = tempDir("object-panel");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  const descriptor = path.join(tmp, "descriptor.toml");
  const source = fs.readFileSync(path.join(STATION_SOURCE, "descriptor.toml"), "utf8");
  fs.writeFileSync(
    descriptor,
    // another domain than the station's own: its object is then only the one taken here, with units of its own
    `${source.slice(0, source.indexOf("[station]")).replace('domain = "tiny"', 'domain = "own"')}[station]
objects = [{ id = "tiny-1", type = "own", props = { k = 0.30000000000000004 } }]

[[objects]]
use = "tiny/tiny"
type = "own"
units = { k = "${unit}" }
`,
  );
  fs.writeFileSync(
    path.join(folder, "rig.psf"),
    `${JSON.stringify({
      paperboat: 1,
      station: { name: "tiny" },
      flow: { nodes: [{ id: "tiny-1", type: "tiny", params: {}, pos: [0, 0] }], edges: [] },
    })}\n`,
  );
  const station = { bin: HOST, args: ["--descriptor", descriptor] };
  const app = await startApp(tmp, { folder, env: testEnv(tmp), station });
  t.after(app.stop);
  const { page } = app;
  const { cmd, run, until, mouse, key, settled } = page;
  await cmd("Page.navigate", { url: app.url("rig.psf") });
  await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40_000);
  await key("1", "Digit1", 49, 1); // Alt 1: the Station
  await settled();
  const view = async (name: string) => {
    const b = `[...document.querySelectorAll(".pg-station .seg button")].find((b) => b.textContent.trim() === "${name}")`;
    await mouse(b);
    await until(`the ${name} view`, `${b}.ariaChecked === "true"`);
    await settled();
  };
  // picked by its card on the Graph, then over the 3D view
  await view("Graph");
  const card = `document.querySelector('.pg-station .react-flow__node[data-id="tiny-1"] .block-name')`;
  await until("the object's card", card);
  await mouse(card);
  await view("3D");
  await until("its properties", `document.querySelector('.pg-station .fprops .param-label')`);
  await app.shot(`object-panel-${unit.length}`);
  const measured = await run<{ width: number; sideways: number; past: number; hidden: number }>(`(() => {
    const panel = document.querySelector('.pg-station .fprops'), box = panel.getBoundingClientRect();
    const edge = box.left + panel.clientLeft + panel.clientWidth;
    const well = panel.querySelector('input[aria-label="k"]');
    const ends = [...panel.querySelectorAll(".block-params *")].map((e) => e.getBoundingClientRect().right);
    return {
      width: Math.round(box.width),
      sideways: panel.scrollWidth - panel.clientWidth,
      past: Math.max(0, Math.ceil(Math.max(...ends) - edge)),
      hidden: well.scrollWidth - well.clientWidth,
    };
  })()`);
  assert.deepEqual(page.errors, []);
  return measured;
}

test("a station object's panel widens to show a long value beside its unit", {
  skip: noStation,
  timeout: 240_000,
}, async (t) => {
  const wide = await panel(t, "N·m·s²/rad²");
  assert.ok(wide.width > 260 && wide.width < 380, `the panel is as wide as its row: ${wide.width}`);
  assert.deepEqual([wide.sideways, wide.past, wide.hidden], [0, 0, 0], "nothing cut, nothing to scroll");
});

test("at its widest, a station object's panel narrows the value's well instead of cutting it", {
  skip: noStation,
  timeout: 240_000,
}, async (t) => {
  const widest = await panel(t, "N·m·s²/rad²/per_metre_of_wire");
  assert.equal(widest.width, 380);
  assert.deepEqual([widest.sideways, widest.past], [0, 0], "nothing past the panel's edge");
  assert.ok(widest.hidden > 0, "the text scrolls in the well");
});
