// Where the words of a board's picture stand (layout.ts).
import assert from "node:assert/strict";
import { test } from "node:test";
import { LINE, layout, sideOf, spread, wires } from "./layout.ts";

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

/** What a name takes, as the layout reckons it: [left, top, right, bottom]. */
const taken = (n: ReturnType<typeof layout>["names"][number]) => {
  const long = n.shown.length * 6.1 + 12;
  if (n.turned)
    return n.side === "top"
      ? [n.x - LINE / 2, n.y - long, n.x + LINE / 2, n.y]
      : [n.x - LINE / 2, n.y, n.x + LINE / 2, n.y + long];
  const left = n.side === "left" ? n.x - long : n.side === "right" ? n.x : n.x - long / 2;
  return [left, n.y - 10, left + long, n.y + 6];
};
const inside = (names: ReturnType<typeof layout>["names"], [x, y, w, h]: number[]) => {
  for (const n of names) {
    const [l, t, r, b] = taken(n);
    assert.ok(l >= x - 1e-9 && r <= x + w + 1e-9 && t >= y - 1e-9 && b <= y + h + 1e-9, `${n.text}: ${[l, t, r, b]}`);
  }
};
const apart = (row: ReturnType<typeof layout>["names"], least: (i: number) => number) => {
  for (let i = 1; i < row.length; i++) assert.ok(row[i].x - row[i - 1].x >= least(i) - 1e-9, row[i].text);
};

test("a side is turned once a level name would stand so far aside that its wire runs flat, and only that side", () => {
  const sides = (apart: number) => {
    const pins = [
      { pin: "a", at: [100, 3] as [number, number] },
      { pin: "b", at: [100 + apart, 3] as [number, number] },
      { pin: "c", at: [100, 47] as [number, number] },
    ];
    const picture = { size: [300, 50] as [number, number], shapes: [], pins };
    return layout(
      picture,
      pins.map(({ pin }) => ({ pin, block: pin, label: "PWM output" })),
    ).names;
  };
  // two names of 73: 30 apart, each stands 21.5 aside of its pin; 28 apart, 22.5
  assert.deepEqual(
    sides(30).map((n) => n.turned),
    [false, false, false],
  );
  assert.deepEqual([sides(30)[0].x, sides(30)[0].y], [78.5, -20]);
  assert.deepEqual(
    sides(28).map((n) => [n.side, n.turned]),
    [
      ["top", true],
      ["top", true],
      ["bottom", false],
    ],
  );
  assert.deepEqual(
    sides(28).map((n) => n.x),
    [100, 128, 100],
  );
  // a level name goes past the board to stand over its pin: two at the ends of the Uno's analogue header stay level
  const header = [254, 317.5].map((x, i) => ({ pin: `A${i}`, at: [x, 259] as [number, number] }));
  const uno = { size: [343, 266.5] as [number, number], shapes: [], pins: header };
  const two = layout(
    uno,
    header.map(({ pin }) => ({ pin, block: pin, label: "Analog input" })),
  );
  assert.deepEqual(
    two.names.map((n) => n.turned),
    [false, false],
  );
  assert.ok(two.names.every((n) => Math.abs(n.x - n.mid) < 12));
  assert.ok(two.box[0] + two.box[2] >= two.names[1].x + 42);
});

test("turned names don't touch, a very long one is cut short, and the box holds them all", () => {
  // a board with a block on every pin, names longer than a turned one is written, and a column at the side
  const top = Array.from({ length: 12 }, (_, i) => ({ pin: `t${i}`, at: [40 + 20 * i, 8] as [number, number] }));
  const side = Array.from({ length: 3 }, (_, i) => ({ pin: `l${i}`, at: [8, 60 + 30 * i] as [number, number] }));
  const picture = { size: [300, 200] as [number, number], shapes: [], pins: [...top, ...side] };
  const used = picture.pins.map(({ pin }) => ({ pin, block: pin, label: `Front left wheel encoder ${pin}` }));
  const all = layout(picture, used);
  assert.equal(all.names.length, 15);
  const upper = all.names.filter((n) => n.side === "top");
  assert.ok(upper.every((n) => n.turned && n.shown === "Front left wheel encode…" && n.text.endsWith(n.block)));
  assert.deepEqual(
    upper.map((n) => n.x),
    top.map((p) => p.at[0]), // each right over its pin
  );
  apart(upper, () => LINE);
  assert.ok(all.names.filter((n) => n.side === "left").every((n) => !n.turned && n.shown === n.text));
  inside(all.names, all.box);
  // as wide as the board with its column, however many names stand over it
  assert.ok(all.box[2] < 300 + 24 + 200);

  // eight on the Uno's pins, 12.7 apart: each over its own, its wire upright, none crossing
  const uno = {
    size: [343, 266.5] as [number, number],
    shapes: [],
    pins: [] as { pin: string; at: [number, number] }[],
  };
  uno.pins = Array.from({ length: 8 }, (_, i) => ({ pin: `${i}`, at: [289.6 - 12.7 * i, 7.5] as [number, number] }));
  const eight = layout(
    uno,
    uno.pins.map(({ pin }) => ({ pin, block: pin, label: "Digital output" })),
  );
  assert.ok(eight.names.every((n) => n.turned && n.shown === "Digital output"));
  apart(eight.names, () => LINE);
  for (const n of eight.names) {
    assert.ok(Math.abs(n.x - n.pins[0][0]) < 1e-9, `${n.block} at ${n.x}`);
    assert.deepEqual(wires(n, uno.size), [`M${n.x} 7V-4L${n.x} -9`]);
  }
  inside(eight.names, eight.box);
  // nothing under it: no room is kept there, so that the drawing gets the height
  assert.ok(eight.box[1] + eight.box[3] < uno.size[1] + 10);
  // with level names, the room over and under the board is as it was, used or not
  const one = layout(uno, [{ pin: "0", block: "0", label: "Digital output" }]);
  assert.deepEqual([one.box[1], one.box[1] + one.box[3]], [-34, uno.size[1] + 34]);
});

test("a row or a column longer than the board stands over its middle, and the box holds it", () => {
  const column = Array.from({ length: 9 }, (_, i) => ({ pin: `l${i}`, at: [3, 8 + 4 * i] as [number, number] }));
  const picture = { size: [100, 50] as [number, number], shapes: [], pins: column };
  const got = layout(
    picture,
    column.map(({ pin }) => ({ pin, block: pin, label: "Analog input" })),
  );
  for (let i = 1; i < got.names.length; i++) assert.ok(got.names[i].y - got.names[i - 1].y >= 14 - 1e-9);
  assert.ok(Math.abs((got.names[0].y + got.names[8].y) / 2 - 25) < 1e-9);
  inside(got.names, got.box);
});
