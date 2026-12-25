// End to end: a station's mesh from a file in its folder. The page asks the station for it over the WebSocket, reads it
// in mesh-worker.js and draws it on the Board; a file that isn't there is said in the Console, and only that one is
// not drawn. The station is stationPage.test.ts's, started on a descriptor beside the files.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, shot, startApp, tempDir } from "./harness.ts";
import { HOST, skip } from "./stationFixture.ts";

/** A binary STL of a box round the origin, `side` across: the numbers a drawing in millimetres has. */
function box(side: number): Buffer {
  const h = side / 2;
  const at = (i: number) => [i & 1 ? h : -h, i & 2 ? h : -h, i & 4 ? h : -h];
  const faces = [
    0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5,
  ];
  const out = Buffer.alloc(84 + (faces.length / 3) * 50);
  out.writeUInt32LE(faces.length / 3, 80);
  faces.forEach((corner, n) => {
    const from = 84 + Math.floor(n / 3) * 50 + 12 + (n % 3) * 12;
    for (const [k, v] of at(corner).entries()) out.writeFloatLE(v, from + 4 * k);
  });
  return out;
}

const descriptor = `domain = "tiny"
import = ["base", "board"]

[station]
objects = [
  { id = "tiny-1", type = "tiny", props = { mesh = "meshes/arm.stl" } },
  { id = "tiny-2", type = "tiny", props = { mesh = "meshes/lost.stl" } },
]

[graph]
nodes = [{ id = "view", type = "view3d", pos = [0, 0], params = { grid = false } }]
edges = []
`;

test("a station's mesh is drawn from the file in its folder, and a file that isn't there is said in the Console", {
  skip: missing || skip,
  timeout: 120_000,
}, async () => {
  const tmp = tempDir("mesh-files");
  const [folder, station] = [path.join(tmp, "flows"), path.join(tmp, "station")];
  fs.mkdirSync(folder);
  fs.mkdirSync(path.join(station, "meshes"), { recursive: true });
  fs.writeFileSync(path.join(station, "descriptor.toml"), descriptor);
  fs.writeFileSync(path.join(station, "meshes/arm.stl"), box(1500));
  const args = ["--descriptor", path.join(station, "descriptor.toml")];
  const app = await startApp(tmp, { folder, station: { bin: HOST, args } });
  const { page } = app;
  try {
    await page.cmd("Page.navigate", { url: app.url() });
    await page.until("the station", `document.body.innerText.includes("tiny")`, 40_000);
    await page.key("3", "Digit3", 51, 1); // Alt 3: the Board
    // how much of the view isn't its background (the corner's colour): nothing until the file is read, as the view has
    // no grid and the station draws nothing else
    await page.until(
      "the mesh drawn",
      `(() => {
        const c = document.querySelector(".pg-board .view3d canvas");
        if (!c?.width) return false;
        const flat = document.createElement("canvas");
        [flat.width, flat.height] = [c.width, c.height];
        const g = flat.getContext("2d");
        g.drawImage(c, 0, 0);
        const { data } = g.getImageData(0, 0, c.width, c.height);
        let n = 0;
        for (let i = 0; i < data.length; i += 4)
          if (Math.abs(data[i] - data[0]) + Math.abs(data[i + 1] - data[1]) + Math.abs(data[i + 2] - data[2]) > 12) n++;
        return n > data.length / 4 / 50;
      })()`,
      40_000,
    );
    await page.settled();
    await shot(page, "mesh-files");
    await page.key("`", "Backquote", 192, 2); // Ctrl `: the Console
    const says = `document.querySelector('[aria-label="Console"]')?.textContent.split("lost.stl can't be opened: it isn't in the station's folder").length`;
    await page.until("the Console on the other file", `${says} === 2`);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
