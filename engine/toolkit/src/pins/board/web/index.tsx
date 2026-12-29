// The Board picture block's instrument: the flow's board as its target file draws it, with the pins the flow uses (the
// kit's Pinout), and how full the program, the memory and a step are, nothing before the first build and run. The page
// bundles this file and calls register(host).
import type { InstrumentProps, TargetDef, TargetPicture, ToolkitWebHost } from "@paperboat/host";
import { Pinout } from "@paperboatlab/ui/pinout";
import { Instrument } from "@paperboatlab/ui/plot";
import "./board.css";

/** One bar: what is used of what there is. */
function Full({ name, value, part }: { name: string; value: string; part: number }) {
  return (
    <div>
      <dt>{name}</dt>
      <dd>
        <span className="board-meter" aria-hidden="true">
          <i style={{ width: `${Math.min(1, part) * 100}%` }} />
        </span>
        <span>{value}</span>
      </dd>
    </div>
  );
}

/** The picture with a PWM pin's name written "~3", as boards print it. */
const marked = (target: TargetDef, picture: TargetPicture): TargetPicture => ({
  ...picture,
  pins: picture.pins.map((p) => (target.pins.pwm.includes(p.pin) ? { ...p, text: `~${p.text ?? p.pin}` } : p)),
});

/** "8.3 of 32 KB", or "of 32 KB" before anything was built. */
const kilobytes = (used: number | undefined, all: number) =>
  `${used === undefined ? "" : `${(used / 1024).toFixed(1)} `}of ${Math.round(all / 1024)} KB`;

function BoardPictureInstrument({ name, board, onBlock }: InstrumentProps) {
  const target = board?.target;
  const step = board ? Number((board.dt * 1000).toFixed(3)) : 0;
  return (
    <Instrument
      name={name}
      className="board-picture"
      value={board && `${board.target.short}${board.plugged ? "" : " · not plugged in"}`}
    >
      {board && target ? (
        <>
          {target.picture && (
            <Pinout
              picture={marked(target, target.picture)}
              label={target.name}
              lit={board.plugged}
              names={board.pins.map(({ pin, block, label }) => ({ pin, id: block, name: label }))}
              picked={board.picked}
              onPick={onBlock}
            />
          )}
          <dl className="board-full">
            <Full
              name="Program"
              value={kilobytes(board.size?.flash, target.flash)}
              part={(board.size?.flash ?? 0) / target.flash}
            />
            <Full
              name="Memory"
              value={kilobytes(board.size?.ram, target.ram)}
              part={(board.size?.ram ?? 0) / target.ram}
            />
            <Full
              name="Step"
              value={`${board.step_us === undefined ? "" : `${(board.step_us / 1000).toFixed(1)} `}of ${step} ms`}
              part={(board.step_us ?? 0) / (board.dt * 1e6)}
            />
          </dl>
        </>
      ) : (
        <p className="board-none">Set a board under Runs on in Run settings to see its pins.</p>
      )}
    </Instrument>
  );
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("board_picture", BoardPictureInstrument, {
    size: "xlarge",
    // taller than XL, so that the board's words can be read as the block comes
    span: [3, 4],
    order: 1,
    resizable: true,
  });
}
