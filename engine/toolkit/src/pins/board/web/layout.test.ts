// Where the words of a board's picture stand (layout.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import { layout, sideOf, spread, wires } from "./layout.ts";

test("a pin's side is the edge it is nearest to", () => {
  const board: [number, number] = [100, 50];
  assert.equal(sideOf([50, 3], board), "top");
  assert.equal(sideOf([50, 47], board), "bottom");
  assert.equal(sideOf([3, 25], board), "left");
  assert.equal(sideOf([97, 25], board), "right");
});

test("words stand where they would, and aside where two would touch or one would leave the line", () => {
  const at = (at: number) => ({ at, size: 20 });
  assert.deepEqual(spread([at(20), at(60)], 0, 100), [20, 60]);
  // two on one spot: pushed apart, half given back
  assert.deepEqual(spread([at(50), at(50)], 0, 100), [40, 60]);
  assert.deepEqual(spread([at(0)], 0, 100), [10]);
  assert.deepEqual(spread([at(99)], 0, 100), [90]);
  assert.deepEqual(spread([], 0, 100), []);
});

const PICTURE = {
  size: [100, 50] as [number, number],
  shapes: [{ rect: [-30, 10, 40, 10] as [number, number, number, number], look: "metal" as const }],
  pins: [
    { pin: "1", at: [40, 3] as [number, number] },
    { pin: "2", at: [60, 3] as [number, number] },
    { pin: "3", at: [97, 25] as [number, number] },
    { pin: "4", at: [50, 47] as [number, number] },
  ],
};

test("a block has one name at each side its pins are on, and the box holds what sticks out", () => {
  const { box, names } = layout(PICTURE, [
    { pin: "1", block: "e", label: "Encoder" },
    { pin: "2", block: "e", label: "Encoder" },
    { pin: "3", block: "s", label: "Servo" },
  ]);
  assert.deepEqual(
    names.map((n) => [n.block, n.side, n.pins.length]),
    [
      ["e", "top", 2],
      ["s", "right", 1],
    ],
  );
  const [encoder, servo] = names;
  assert.deepEqual([encoder.x, encoder.y], [50, -20]);
  assert.deepEqual(wires(encoder, PICTURE.size), ["M40 2.5V-4L40 -15", "M60 2.5V-4L60 -15"]);
  assert.deepEqual([servo.x, servo.y], [120, 25]);
  // the connector at -30, and room for the name at the right
  assert.equal(box[0], -34);
  assert.ok(box[0] + box[2] > servo.x + 30);
});

test("a board with nothing on its sides takes no room for them", () => {
  const { box } = layout(PICTURE, [{ pin: "4", block: "a", label: "Analog input" }]);
  assert.deepEqual(box, [-34, -34, 140, 118]);
});
