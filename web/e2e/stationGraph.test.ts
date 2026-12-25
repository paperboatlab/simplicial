// The Station's Graph view as the page is served: a package that asks for the graph, as Articula exports one, opens on
// its station page, with the graph behind it, out of sight. A new flow, then the Station: the graph fits. With no objects
// there is no graph, and the page says what draws the scene, if anything does.
import assert from "node:assert/strict";
import path from "node:path";
import { test } from "node:test";
import type { Page } from "playwright-core";
import { missing, port, removeTemp, tempDir } from "./harness.ts";
import { packStation, Services, skip } from "./stationFixture.ts";

/** Where the canvas and its one card are on the screen, and the view's zoom. */
const look = (page: Page) =>
  page.locator(".pg-station .react-flow").evaluate((canvas) => {
    const box = (e: Element) => {
      const b = e.getBoundingClientRect();
      return { x: b.x, y: b.y, w: b.width, h: b.height };
    };
    const view = canvas.querySelector<HTMLElement>(".react-flow__viewport");
    const card = canvas.querySelector(".react-flow__node");
    if (!view || !card) throw new Error("the graph has no card");
    return {
      canvas: box(canvas),
      card: box(card),
      view: view.style.transform,
      zoom: new DOMMatrix(getComputedStyle(view).transform).a,
    };
  });
type Look = Awaited<ReturnType<typeof look>>;

/** Waits until two looks in a row are the same: the page's slide and the fit are over. */
async function still(page: Page) {
  let last = await look(page);
  for (;;) {
    await page.waitForTimeout(250);
    const now = await look(page);
    if (JSON.stringify(now) === JSON.stringify(last)) return now;
    last = now;
  }
}
/** The card is whole, at its own size and in the middle of the canvas. */
function fits({ canvas, card, zoom }: Look, when: string) {
  assert.equal(zoom, 1, `${when}: the zoom`);
  const off = [card.x + card.w / 2 - (canvas.x + canvas.w / 2), card.y + card.h / 2 - (canvas.y + canvas.h / 2)];
  assert.ok(Math.abs(off[0]) < 2 && Math.abs(off[1]) < 2, `${when}: ${off} px from the middle`);
}

test("a station's graph fits when it is first seen, and when the window changes size, until somebody moves it", {
  skip,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("station-graph");
  const sv = new Services();
  const env = sv.env(tmp);
  packStation(tmp, path.join(tmp, "bench/tiny.pst"), env, 1, true);
  let web = 0;
  try {
    web = await sv.server(path.join(tmp, "bench"), env);
    const page = await (await sv.open(tmp)).newPage();
    await page.goto(`http://127.0.0.1:${web}/?open=:tiny.pst`);
    await page.getByRole("button", { name: "New blank flow" }).click();
    await page.locator(".pg-flow .react-flow__node").first().waitFor();
    await page.keyboard.press("Alt+1");
    fits(await still(page), "first seen");

    for (const [width, height] of [
      [900, 560],
      [1500, 950],
    ]) {
      await page.setViewportSize({ width, height });
      fits(await still(page), `a window of ${width} × ${height}`);
    }

    // a card moved by hand is an edit of the station: the view stays
    const fitted = await look(page);
    const drag = async (x: number, y: number) => {
      await page.mouse.move(x, y);
      await page.mouse.down();
      await page.mouse.move(x - 90, y - 60, { steps: 5 });
      await page.mouse.up();
    };
    await drag(fitted.card.x + fitted.card.w / 2, fitted.card.y + 12);
    const moved = await still(page);
    assert.ok(moved.card.x < fitted.card.x - 40, "the card moved");
    assert.equal(moved.view, fitted.view, "the view after a card was moved");

    // Backspace leaves a picked card there: its object can't be deleted here
    await page.mouse.click(moved.card.x + moved.card.w / 2, moved.card.y + 12);
    await page.locator(".pg-station .react-flow__node.selected").waitFor();
    await page.keyboard.press("Backspace");
    await page.waitForTimeout(250);
    assert.equal(await page.locator(".pg-station .react-flow__node").count(), 1, "the card after Backspace");

    // the canvas moved by hand: another size of the window leaves the view as it is
    await drag(moved.canvas.x + 200, moved.canvas.y + moved.canvas.h - 120);
    const own = await still(page);
    assert.notEqual(own.view, moved.view, "the view was moved");
    await page.setViewportSize({ width: 1200, height: 800 });
    assert.equal((await still(page)).view, own.view, "the view somebody moved, in another window size");
  } finally {
    await sv.end(`http://127.0.0.1:${web}`, env, tmp);
    removeTemp(tmp);
  }
});

test("the Graph of a station without objects says whether its code draws anything", { skip: missing }, async (t) => {
  const tmp = tempDir("no-objects");
  const sv = new Services();
  t.after(() => sv.end().then(() => removeTemp(tmp)));
  const web = await sv.server(tmp, sv.env(tmp));
  const page = await (await sv.open(tmp)).newPage();
  const at = await port();
  let draw = () => {};
  await page.routeWebSocket(new RegExp(`localhost:${at}`), (socket) => {
    const send = (message: object) => socket.send(JSON.stringify(message));
    send({ type: "hello", protocol: "paperboat/0", engine: "rig", station: { view: "graph" }, run: { duration: 10 } });
    send({ type: "catalog", blocks: [], objects: [], connectors: {} });
    send({ type: "scene", entities: [] });
    send({ type: "graph.load", graph: { nodes: [], edges: [] } });
    send({ type: "variables.load", variables: [] });
    draw = () => send({ type: "scene", entities: [{ id: "arm", shape: "box", size: [1, 1, 1], pos: [0, 0, 0] }] });
  });
  await page.goto(`http://127.0.0.1:${web}/?station=ws://localhost:${at}`);
  await page.keyboard.press("Alt+1");
  await page.getByText("This station has no objects", { exact: true }).waitFor();
  draw();
  await page.getByText("No station objects: this station draws its scene from code", { exact: true }).waitFor();
});
