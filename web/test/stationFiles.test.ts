// The files a station's meshes are in, asked for over its WebSocket a piece at a time (stationFiles.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import type { ClientMsg } from "../src/protocol.ts";
import { filePiece, stationFiles, stationMeshes } from "../src/stationFiles.ts";

/** A `file` message as the station sends it: the length of its JSON, the JSON, the bytes. */
function binary(msg: object, bytes: Uint8Array): ArrayBuffer {
  const json = new TextEncoder().encode(JSON.stringify(msg));
  const out = new Uint8Array(4 + json.length + bytes.length);
  new DataView(out.buffer).setUint32(0, json.length, true);
  out.set(json, 4);
  out.set(bytes, 4 + json.length);
  return out.buffer;
}

/** A station's files on the other end: `piece` bytes a message, and what it was asked. */
function station(files: Record<string, Uint8Array>, piece = 4) {
  const asked: [string, number][] = [];
  const page = stationFiles((m: ClientMsg) => {
    assert.equal(m.type, "file.get");
    const { name, at = 0 } = m as Extract<ClientMsg, { type: "file.get" }>;
    asked.push([name, at]);
    const bytes = files[name];
    queueMicrotask(() =>
      page.heard(
        bytes
          ? filePiece(binary({ type: "file", name, at, size: bytes.length }, bytes.slice(at, at + piece)))
          : { type: "file", name, error: "it isn't in the station's folder" },
      ),
    );
  }, true);
  return { page, asked, files };
}

const text = (s: string) => new TextEncoder().encode(s);

test("a binary message is the length of its JSON, the JSON, then the bytes", () => {
  const piece = filePiece(binary({ type: "file", name: "meshes/é.stl", at: 0, size: 3 }, new Uint8Array([1, 0, 255])));
  assert.equal(piece.name, "meshes/é.stl");
  assert.deepEqual([...(piece.bytes ?? [])], [1, 0, 255]);
});

test("a file comes whole, each piece asked for once the one before is there", async () => {
  const { page, asked } = station({ "arm.stl": text("0123456789"), "none.stl": text("") });
  assert.equal(await (await page.bring("arm.stl")).text(), "0123456789");
  assert.deepEqual(asked, [
    ["arm.stl", 0],
    ["arm.stl", 4],
    ["arm.stl", 8],
  ]);
  assert.equal((await page.bring("none.stl")).size, 0);
});

test("two that want the same file at once ask for it once, and files come side by side", async () => {
  const { page, asked } = station({ "a.stl": text("aaaa"), "b.stl": text("bbbb") });
  const [a, again, b] = await Promise.all([page.bring("a.stl"), page.bring("a.stl"), page.bring("b.stl")]);
  assert.deepEqual([await a.text(), await again.text(), await b.text()], ["aaaa", "aaaa", "bbbb"]);
  assert.equal(asked.length, 2);
});

test("why the page can't have a file", async () => {
  const { page, files } = station({ "arm.stl": text("0123456789") });
  await assert.rejects(page.bring("lost.stl"), { message: "it isn't in the station's folder" });

  // written anew while it is read: another length
  const reading = page.bring("arm.stl");
  files["arm.stl"] = text("0123");
  await assert.rejects(reading, { message: "it was written while it was read" });

  const old = stationFiles(() => assert.fail("a station that doesn't know file.get is asked nothing"), false);
  await assert.rejects(old.bring("arm.stl"), { message: "the Paperboat that runs this station is too old to send it" });

  const large = stationFiles(() => large.heard({ type: "file", name: "a.stl", at: 0, size: 201e6 }), true);
  await assert.rejects(large.bring("a.stl"), {
    message: "a.stl is too large to show: 201 MB, and the limit is 200 MB.",
  });
});

test("a connection that ends leaves nobody waiting", async () => {
  const page = stationFiles(() => {}, true);
  const reading = page.bring("arm.stl");
  page.close();
  await assert.rejects(reading, { message: "the station has stopped" });
  await assert.rejects(page.bring("arm.stl"), { message: "the station has stopped" });
});

test("the Console has each file that can't be shown, once", async () => {
  const said: string[] = [];
  const meshes = stationMeshes(station({}).page, (level, line) => said.push(`${level}: ${line}`));
  await Promise.all(["meshes/lost.stl", "meshes/lost.stl", "meshes/arm.dxf"].map((name) => meshes.hold(name).ready));
  await new Promise((done) => setTimeout(done));
  assert.deepEqual(said.sort(), [
    "error: meshes/arm.dxf isn't a 3D file of a kind shown here: STL, OBJ, PLY, GLB or glTF.",
    "error: meshes/lost.stl can't be opened: it isn't in the station's folder",
  ]);
});
