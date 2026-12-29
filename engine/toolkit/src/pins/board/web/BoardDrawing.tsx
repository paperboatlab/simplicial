// A board as its target file draws it (TargetDef.picture), with each block's name at the pins it is on: what goes
// where. The page knows no board: shapes, places and names all come from the file, the colours and letters are ours.
import type { TargetDef, TargetPicture, TargetShape } from "@paperboat/host";
import { layout, type Name, sideOf, type Used, wires } from "./layout.ts";

const at = { top: "middle", bottom: "middle", left: "end", right: "start" } as const;

function Shape({ shape }: { shape: TargetShape }) {
  const className = `look-${shape.look}`;
  if ("path" in shape) return <path className={className} d={shape.path} />;
  if ("rect" in shape) {
    const [x, y, width, height] = shape.rect;
    return <rect className={className} x={x} y={y} width={width} height={height} rx={shape.round} />;
  }
  return (
    <text className={className} x={shape.at[0]} y={shape.at[1]} textAnchor={shape.align}>
      {shape.text}
    </text>
  );
}

/** A pin's pad and its name, written inward of it; `name` is the whole of it ("~3"). */
function Pin({ place: [x, y], side, name }: { place: [number, number]; side: Name["side"]; name: string }) {
  return (
    <>
      <rect x={x - 3.5} y={y - 3.5} width={7} height={7} rx={1.5} />
      {side === "top" || side === "bottom" ? (
        <text
          transform={`translate(${x + 3.6} ${side === "top" ? y + 10.5 : y - 10.5}) rotate(-90)`}
          textAnchor={side === "top" ? "end" : "start"}
        >
          {name}
        </text>
      ) : (
        <text x={side === "left" ? x + 10.5 : x - 10.5} y={y + 3.6} textAnchor={side === "left" ? "start" : "end"}>
          {name}
        </text>
      )}
    </>
  );
}

export function BoardDrawing({
  target,
  picture,
  pins,
  picked,
  on,
  pick,
}: {
  target: TargetDef;
  picture: TargetPicture;
  pins: readonly Used[];
  /** The blocks selected on the Flow: their names are marked. */
  picked: readonly string[];
  /** The board is plugged in: its power light is lit. */
  on: boolean;
  pick?: (block: string) => void;
}) {
  const uses = new Map(pins.map((u) => [u.pin, u]));
  const { box, names } = layout(picture, pins);
  const marked = (block: string) => (picked.includes(block) ? " picked" : "");
  return (
    // biome-ignore lint/a11y/useSemanticElements: an SVG drawing with buttons in it, not a <fieldset>
    <svg
      className="board-drawing"
      viewBox={box.join(" ")}
      role="group"
      aria-label={`${target.name}. ${pins.map((u) => `Pin ${u.pin}: ${u.label}`).join(". ")}`}
    >
      {picture.shapes.map((shape, i) => (
        // biome-ignore lint/suspicious/noArrayIndexKey: the file's list, which never changes its order
        <Shape key={i} shape={shape} />
      ))}
      {picture.light && (
        <circle className={on ? "led on" : "led"} cx={picture.light[0]} cy={picture.light[1]} r={3.5} />
      )}
      {picture.pins.map(({ pin, text = pin, at: place }) => {
        const used = uses.get(pin);
        return (
          // biome-ignore lint/a11y/noStaticElementInteractions: the name over the pin is this button for the keyboard
          <g
            key={`${pin} ${place.join(" ")}`}
            className={used ? `pin used${marked(used.block)}` : "pin"}
            onClick={() => used && pick?.(used.block)}
          >
            <Pin
              place={place}
              side={sideOf(place, picture.size)}
              name={target.pins.pwm.includes(pin) ? `~${text}` : text}
            />
          </g>
        );
      })}
      {names.map((name) => (
        // biome-ignore lint/a11y/useSemanticElements: SVG has no <button>, and the name is the block's button
        <g
          key={`${name.block} ${name.side}`}
          className={`use${marked(name.block)}`}
          role="button"
          // a name cut short is said whole, to a screen reader and in the tooltip
          aria-label={name.shown === name.text ? undefined : name.text}
          tabIndex={0}
          onClick={() => pick?.(name.block)}
          onKeyDown={(e) => {
            if (e.key !== "Enter" && e.key !== " ") return;
            e.preventDefault();
            pick?.(name.block);
          }}
        >
          {name.shown !== name.text && <title>{name.text}</title>}
          {wires(name, picture.size).map((d) => (
            <path key={d} d={d} />
          ))}
          {name.turned ? (
            // reading upwards: from the board over it, up to the board under it
            <text
              transform={`translate(${name.x + 4} ${name.y}) rotate(-90)`}
              textAnchor={name.side === "top" ? "start" : "end"}
            >
              {name.shown}
            </text>
          ) : (
            <text
              x={name.x}
              y={name.side === "left" || name.side === "right" ? name.y + 4 : name.y}
              textAnchor={at[name.side]}
            >
              {name.shown}
            </text>
          )}
        </g>
      ))}
    </svg>
  );
}
