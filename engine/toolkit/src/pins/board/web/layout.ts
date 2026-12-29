// Where the words of a board's picture stand (BoardDrawing.tsx): each pin's name inward of its pad, each block's name
// outside the board, on the side its pins are nearest to, moved aside where two would touch. Pure; layout.test.ts.
import type { TargetPicture } from "@paperboat/host";

export type Side = "top" | "bottom" | "left" | "right";
export type At = [number, number];

/** A pin a block is on, as the page says it. */
export type Used = { pin: string; block: string; label: string };

/** The edge of a board of this size that a point is nearest to. */
export function sideOf([x, y]: At, [w, h]: At): Side {
  const off: Record<Side, number> = { top: y, bottom: h - y, left: x, right: w - x };
  return (Object.keys(off) as Side[]).reduce((a, b) => (off[b] < off[a] ? b : a));
}

/**
 * Where words of these sizes go along a line from `lo` to `hi`, each as near as it can to where it would stand (`at`,
 * in order): pushed apart, pulled back from the end, and half of the first push given back, so that the row stands over
 * its pins.
 */
export function spread(wanted: readonly { at: number; size: number }[], lo: number, hi: number): number[] {
  const out = wanted.map((w) => w.at);
  let end = lo;
  for (const [i, { size }] of wanted.entries()) {
    out[i] = Math.max(out[i], end + size / 2);
    end = out[i] + size / 2;
  }
  end = hi;
  for (let i = wanted.length - 1; i >= 0; i--) {
    out[i] = Math.min(out[i], end - wanted[i].size / 2);
    end = out[i] - wanted[i].size / 2;
  }
  if (!wanted.length) return out;
  const pushed = out.reduce((a, v, i) => a + v - wanted[i].at, 0) / out.length;
  const back = Math.max(0, Math.min(pushed, out[0] - wanted[0].size / 2 - lo));
  return out.map((v) => v - back);
}

/** How wide a block's name is, near enough. */
const wide = (text: string) => text.length * 6.1 + 12;

/** A block's name at one side of the board, and where its pins there are. `x`, `y`: where the name stands. */
export type Name = { block: string; text: string; side: Side; pins: At[]; mid: number; x: number; y: number };

export type Layout = {
  /** The drawing's box: left, top, width, height. */
  box: [number, number, number, number];
  names: Name[];
};

/** The box the picture takes and each block's name in it. */
export function layout(picture: TargetPicture, used: readonly Used[]): Layout {
  const [w, h] = picture.size;
  const uses = new Map(used.map((u) => [u.pin, u]));
  const rects = picture.shapes.flatMap((s) => ("rect" in s ? [s.rect] : []));
  // how far the board's parts reach: a connector may stick out
  const reach = { left: Math.min(0, ...rects.map((r) => r[0])), right: Math.max(w, ...rects.map((r) => r[0] + r[2])) };
  const names: Name[] = [];
  for (const { pin, at } of picture.pins) {
    const use = uses.get(pin);
    if (!use) continue;
    const side = sideOf(at, picture.size);
    const name = names.find((n) => n.block === use.block && n.side === side);
    if (name) name.pins.push(at);
    else names.push({ block: use.block, text: use.label, side, pins: [at], mid: 0, x: 0, y: 0 });
  }
  const across = (side: Side) => side === "top" || side === "bottom";
  for (const name of names)
    name.mid = name.pins.reduce((a, p) => a + p[across(name.side) ? 0 : 1], 0) / name.pins.length;
  const widest = (side: Side) => Math.max(0, ...names.filter((n) => n.side === side).map((n) => wide(n.text)));
  const left = widest("left") ? reach.left - 24 - widest("left") : reach.left - 4;
  const right = widest("right") ? reach.right + 24 + widest("right") : reach.right + 6;
  // side by side, each in the order its names stand: where two wires cross, the later one lies on top
  const rows = (["top", "bottom", "left", "right"] as const).map((side) =>
    names.filter((n) => n.side === side).sort((a, b) => a.mid - b.mid),
  );
  for (const row of rows) {
    if (!row.length) continue;
    const { side } = row[0];
    const places = spread(
      row.map((n) => ({ at: n.mid, size: across(side) ? wide(n.text) : 14 })),
      across(side) ? left + 6 : -28,
      across(side) ? right - 3 : h + 28,
    );
    for (const [i, name] of row.entries()) {
      name.x = across(side) ? places[i] : side === "left" ? reach.left - 20 : reach.right + 20;
      name.y = side === "top" ? -20 : side === "bottom" ? h + 28 : places[i];
    }
  }
  return { box: [left, -34, right - left, h + 68], names: rows.flat() };
}

/** The wires from a block's name to each of its pins: out of the board first, then to the name. */
export function wires(name: Name, [w, h]: At): string[] {
  return name.pins.map(([x, y]) => {
    if (name.side === "top") return `M${x} ${y - 0.5}V-4L${name.x + (x - name.mid)} ${name.y + 5}`;
    if (name.side === "bottom") return `M${x} ${y + 0.5}V${h + 4}L${name.x + (x - name.mid)} ${name.y - 12}`;
    if (name.side === "left") return `M${x - 0.5} ${y}H-4L${name.x + 4} ${name.y + (y - name.mid)}`;
    return `M${x + 0.5} ${y}H${w + 4}L${name.x - 4} ${name.y + (y - name.mid)}`;
  });
}
