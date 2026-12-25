// The picture that needs Julix and Simplicial running side by side (shots runs one app in a network of its own):
//   node "$PBD_ENV/bin/drive.mjs" <simplicial url> /tmp/out.png shots/with-other-apps-from-julix.mjs
// See shots/README.md for the state.
export default async (page) => {
  const url = page.url().split("?")[0] + "?open=flows%2Fmotor-speed.psf";
  for (const scheme of ["light", "dark"]) {
    const ctx = await page
      .context()
      .browser()
      .newContext({
        viewport: { width: 1200, height: 700 },
        deviceScaleFactor: 2,
        colorScheme: scheme,
      });
    const p = await ctx.newPage();
    await p.goto(url);
    await p.getByText("From Julix").waitFor();
    await p.waitForTimeout(3000);
    await p.addStyleTag({ content: ".react-flow__minimap{display:none}" });
    await p.keyboard.press("Control+r");
    await p.waitForTimeout(5000);
    await p.locator(".react-flow__node[data-id=controller]").dblclick();
    await p.waitForTimeout(1500);
    await p.evaluate(() => document.activeElement.blur());
    await p.waitForTimeout(1500);
    await p.screenshot({ path: `/tmp/julix-${scheme}.png`, clip: { x: 0, y: 46, width: 1200, height: 654 } });
    await ctx.close();
  }
};
