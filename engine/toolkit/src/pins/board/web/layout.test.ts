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

test("a wire ends at its own name, however far apart the name's pins are, in the order of the pins", () => {
  const own = "Servo".length * 3.05; // half of the name as written
  for (const [side, half, pins] of [
    [
      "top",
      own,
      [
        [10, 3],
        [30, 3],
        [90, 3],
      ],
    ],
    [
      "bottom",
      own,
      [
        [10, 47],
        [90, 47],
      ],
    ],
    [
      "left",
      6,
      [
        [3, 5],
        [3, 45],
      ],
    ],
    [
      "right",
      6,
      [
        [97, 5],
        [97, 20],
        [97, 45],
      ],
    ],
  ] as const) {
    const picture = {
      ...PICTURE,
      pins: pins.map((at, i) => ({ pin: `${i}`, at: [at[0], at[1]] as [number, number] })),
    };
    const used = picture.pins.map(({ pin }) => ({ pin, block: "s", label: "Servo" }));
    const [name] = layout(picture, used).names;
    assert.deepEqual([name.side, name.pins.length], [side, pins.length]);
    // a path ends at "L<x> <y>": along the edge the pins are on
    const along = side === "top" || side === "bottom" ? 0 : 1;
    const got = wires(name, picture.size).map((d) => Number(d.split("L")[1].split(" ")[along]));
    const middle = along ? name.y : name.x;
    assert.ok(
      got.every((v) => Math.abs(v - middle) <= half + 1e-9),
      `${side}: ${got} about ${middle}`,
    );
    assert.ok(
      got.every((v, i) => !i || v > got[i - 1]),
      `${side}: ${got} in the pins' order`,
    );
  }
});

test("the box is as wide and as high as the names need, with a block on every pin and long names", () => {
  const top = Array.from({ length: 12 }, (_, i) => ({ pin: `t${i}`, at: [10 + 7 * i, 3] as [number, number] }));
  const side = Array.from({ length: 9 }, (_, i) => ({ pin: `l${i}`, at: [3, 8 + 4 * i] as [number, number] }));
  const picture = { size: [100, 50] as [number, number], shapes: [], pins: [...top, ...side] };
  const used = picture.pins.map(({ pin }) => ({ pin, block: pin, label: `Front left wheel encoder ${pin}` }));
  const { box, names } = layout(picture, used);
  assert.equal(names.length, 21);
  const [x, y, width, height] = box;
  for (const n of names) {
    const long = n.text.length * 6.1 + 12;
    const from = n.side === "left" ? n.x - long : n.x - long / 2;
    assert.ok(from >= x - 1e-9 && from + long <= x + width + 1e-9, `${n.text} from ${from} in ${box}`);
    assert.ok(n.y - 10 >= y - 1e-9 && n.y + 6 <= y + height + 1e-9, `${n.text} at ${n.y} in ${box}`);
  }
  // no two of a row on each other, and a row longer than the board stands over its middle
  const row = names.filter((n) => n.side === "top");
  for (const [i, n] of row.entries())
    if (i) assert.ok(n.x - row[i - 1].x >= (n.text.length + row[i - 1].text.length) * 3.05, n.text);
  const column = names.filter((n) => n.side === "left");
  for (const [i, n] of column.entries()) if (i) assert.ok(n.y - column[i - 1].y >= 14 - 1e-9, n.text);
  const mid = (of: number[]) => (Math.min(...of) + Math.max(...of)) / 2;
  assert.ok(Math.abs(mid(column.map((n) => n.y)) - 25) < 1e-9);
});
