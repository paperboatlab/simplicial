// The board in the run controls, in the place of the replay, the time and the speed (protocol/README.md "Boards"): the
// kit's NotchWell with our own drawing of a board, how it stands, and Upload, or End it while it runs this flow alone.
import { Key, NotchTime, NotchWell } from "@paperboatlab/ui";
import { emulatedName } from "./behindPins.ts";
import type { TargetDef } from "./protocol.ts";
import type { Well } from "./targetRun.ts";

export type TargetControls = {
  /** The board's names; of one the station hasn't, the flow's word for it. */
  def: Pick<TargetDef, "name" | "short">;
  /** The flow runs on the board's emulator: no port, and nothing to upload to. */
  emulated?: boolean;
  well: Well;
  /** The port the board is on, as the station says. */
  port?: string;
  /** The station follows the board's run: the well says its time. */
  live: boolean;
  /** The board runs this flow alone: the key is End it. */
  alone: boolean;
  /** Why the flow can't go to the board, or "". */
  cantUpload: string;
  onUpload: () => void;
  onEnd: () => void;
  /** Run settings, where the board is chosen. */
  onSettings?: () => void;
};

/** A board: its edge, the plug, the pins and the chip. */
const art = (
  <svg className="target-art" viewBox="0 0 22 16" aria-hidden="true">
    <rect x="3.5" y="2.5" width="17" height="11" rx="1.5" />
    <path className="plug" d="M1.5 5H6v3.5H1.5z" />
    <path className="pins" d="M9.5 3v2M12 3v2M14.5 3v2M17 3v2" />
    <path className="chip" d="M10 9h7.5v2H10z" />
  </svg>
);

/** A flow with pins on its station: the board's name says what is behind them too, and opens the two choices. */
export type PinsName = { says: string; real: boolean; open: boolean; onToggle: () => void };

export function TargetWell({
  time,
  pins,
  ...p
}: TargetControls & { /** The run's time, s. */ time: number; pins?: PinsName }) {
  const { def, well } = p;
  const called = (name: string) => (p.emulated ? emulatedName(name) : name);
  return (
    <NotchWell
      art={art}
      name={pins?.says ?? called(def.short)}
      title={`${called(def.name)}${p.port ? ` on ${p.port}` : ""}. Opens ${pins ? "where the flow runs and what is behind its pins" : "the target in Run settings"}`}
      onOpen={pins?.onToggle ?? p.onSettings}
      expanded={pins?.open}
      className={pins?.real ? "is-real-pins" : undefined}
      state={well.state}
      says={<span className="target-says">{p.live ? <NotchTime value={time.toFixed(1)} unit="s" /> : well.says}</span>}
      progress={well.progress}
    >
      {p.emulated ? null : p.alone && !well.busy ? (
        <Key
          size="sm"
          disabled={!!well.why}
          title={well.why || `Ends the program on the ${def.short}`}
          onClick={p.onEnd}
        >
          End it
        </Key>
      ) : (
        <Key
          size="sm"
          icon="arrow-up"
          aria-label="Upload"
          disabled={!!p.cantUpload}
          title={`Upload: ${
            p.cantUpload ||
            (p.live
              ? `leaves the flow on the ${def.short} with the values it has now`
              : `sends the flow to the ${def.short} and leaves it there, to go on without this computer`)
          }`}
          onClick={p.onUpload}
        >
          <span className="run-word">Upload</span>
        </Key>
      )}
    </NotchWell>
  );
}
