// The two pictures of a shared hub need two signed-in browsers, which a shots scene can't give. With the hub shared
// from inside the copy, so that $HOME is the copy's own (flows/motor-speed.psf is the page's docs/motor-speed.psf):
//   $PBD_ENV/bin/inhome sh -c 'exec paperboat share "$HOME/Furuta Lab"'
//   HUB=<the address it prints> CODEFILE=<its .code file> ONLY=together|run THEME=light|dark \
//     NODE_OPTIONS=--experimental-strip-types node "$PBD_ENV/bin/drive.mjs" about:blank /tmp/out.png shots/shared-hub.mjs
// Once for each theme, each with a share started anew (or the discs of the browsers that left are still there).
// `run` needs "run": { "duration": 60 } in the flow. The number marks are drawn by shots' own renderer.
import fs from "node:fs";
import path from "node:path";

const SHOTS = path.join(process.env.PBD_ENV, "shots/src/");

export default async (page) => {
  const { renderPage, dataUri } = await import(SHOTS + "render.ts");
  const { resolveMarks } = await import(SHOTS + "kitcore.ts");
  const browser = page.context().browser();
  const HUB = process.env.HUB;
  const join = async (name, colorScheme, viewport) => {
    const p = await (await browser.newContext({ viewport, deviceScaleFactor: 2, colorScheme })).newPage();
    await p.goto(HUB);
    await p.fill("#code", fs.readFileSync(process.env.CODEFILE, "utf8").trim());
    await p.fill("#name", name);
    await p.click("button[type=submit]");
    await p.waitForTimeout(4000);
    await p.goto(HUB + "simplicial/?open=flows%2Fmotor-speed.psf");
    await p.locator(".react-flow__node[data-id=controller]").waitFor();
    await p.addStyleTag({ content: ".react-flow__minimap{display:none}" });
    await p.waitForTimeout(3000);
    return p;
  };
  const box = (p, css) => p.locator(css).first().boundingBox();
  // the screenshot's clip in CSS pixels, the numbers at points of the window
  const save = async (p, name, theme, clip, points) => {
    const raw = `/tmp/${name}-${theme}.raw.png`;
    await p.screenshot({ path: raw, clip });
    const scene = {
      app: "simplicial",
      name,
      size: [clip.width, clip.height],
      marks: points.map(([x, y], i) => ({ kind: "number", n: i + 1, at: [x - clip.x, y - clip.y] })),
    };
    const r = await (
      await browser.newContext({ viewport: { width: clip.width, height: clip.height }, deviceScaleFactor: 2 })
    ).newPage();
    await r.setContent(renderPage(scene, theme, resolveMarks(scene, new Map(), { gap: 0 }), dataUri(raw)), {
      waitUntil: "load",
    });
    await r.evaluate(() => document.fonts.ready);
    await r.waitForTimeout(500);
    await r.screenshot({ path: `/tmp/${name}-${theme}.png`, omitBackground: true });
    await r.context().close();
  };

  for (const theme of [process.env.THEME]) {
    if (process.env.ONLY === "together") {
      const view = { width: 1200, height: 700 };
      const mei = await join("Mei", theme, view),
        tom = await join("Tomas", theme, view);
      await mei.locator(".react-flow__node[data-id=controller]").click();
      const b = await box(mei, ".react-flow__node[data-id=controller]");
      for (const p of [mei, tom]) await p.keyboard.press("Control+Alt+b");
      await tom.waitForTimeout(3000);
      await mei.mouse.move(b.x + b.width + 48, b.y - 6, { steps: 8 });
      await tom.waitForTimeout(2000);
      const disc = await box(tom, ".pb-person.here");
      const live = await tom.getByText("Live · saved").boundingBox();
      const n = await box(tom, ".react-flow__node[data-id=controller]");
      await save(tom, "simplicial-share-together", theme, { x: 0, y: 0, width: 1200, height: 700 }, [
        [disc.x + disc.width / 2, disc.y + disc.height + 20],
        [live.x - 24, live.y + live.height / 2],
        [n.x - 56, n.y + 6],
      ]);
      await mei.context().close();
      await tom.context().close();
    }
    if (process.env.ONLY === "run") {
      const view = { width: 1440, height: 900 };
      const mei = await join("Mei", theme, view),
        tom = await join("Tomas", theme, view);
      await mei
        .getByRole("button", { name: "Station and Flow side by side, the Board under them" })
        .or(mei.getByText("Commander", { exact: true }))
        .first()
        .click();
      await mei.waitForTimeout(2000);
      await tom.keyboard.press("Control+.");
      await tom.locator('[data-help="simplicial.panel.run-controls"]').hover();
      await tom.getByLabel("Speed", { exact: true }).click();
      await tom.getByText("1×", { exact: true }).last().click();
      await tom.waitForTimeout(1000);
      await tom.keyboard.press("Control+r");
      await mei.waitForTimeout(3000);
      await mei.keyboard.press("Control+.");
      await mei.locator('[data-help="simplicial.panel.run-controls"]').hover();
      await mei.waitForTimeout(19000);
      await mei.screenshot({ path: "/tmp/run-full.png" });
      const board = await box(mei, '[data-help="simplicial.panel.board"]');
      const bar = await box(mei, '[data-help="simplicial.panel.run-controls"]');
      const scope = await box(mei, "figure .u-over");
      const disc = await box(mei, '[data-help="simplicial.panel.run-controls"] .pb-person');
      const clip = {
        x: board.x - 4,
        y: board.y - 4,
        width: bar.x + bar.width + 40 - board.x,
        height: bar.y + bar.height + 8 - board.y,
      };
      await save(mei, "simplicial-work-in-a-shared-hub-run", theme, clip, [
        [scope.x + scope.width + 30, scope.y + 14],
        [disc.x + disc.width / 2, disc.y - 22],
      ]);
      await mei.context().close();
      await tom.context().close();
    }
  }
};
