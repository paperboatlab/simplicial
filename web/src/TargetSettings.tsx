// Run settings' two groups for a board (simplicial#229): Target, where the flow runs and on which port, and Code, what
// the program that goes to the board does. They show once the station lists a board, or the flow names one.
import { Key, Segmented, Select, SettingRow, SettingsSection, Switch } from "@paperboatlab/ui";
import type { RunSettings, TargetDef } from "./protocol.ts";
import { kilobytes, portChoices, targetOf, type TargetState } from "./target.ts";
import { inTheWay } from "./targetRun.ts";

type Props = { value: RunSettings; set: (change: RunSettings) => void };

export function TargetSection({
  value,
  set,
  targets,
  state,
  copy,
}: Props & {
  targets: TargetDef[];
  /** How the flow's board stands (target.state). */
  state: TargetState | null;
  /** Puts a command on the clipboard. */
  copy?: (text: string, what: string) => void;
}) {
  if (!targets.length && !value.on) return null;
  const board = targetOf(targets, value.on);
  const short = board?.short ?? "board";
  const ports = state?.ports ?? [];
  const blocked = inTheWay(state);
  return (
    <SettingsSection title="Target">
      <SettingRow
        label="Runs on"
        hint={
          board
            ? `${kilobytes(board.flash)} for the program, ${kilobytes(board.ram)} of memory${board.mhz ? `, ${board.mhz} MHz` : ""}`
            : value.on
              ? "No package here has this board"
              : "Simulates the flow; a stand-in takes the place of the hardware"
        }
      >
        <Select
          label="Runs on"
          value={value.on ?? ""}
          // another board has other ports, and this computer keeps nothing of a board's
          onChange={(on) => {
            if (on === (value.on ?? "")) return;
            set(on ? { on, port: undefined } : { on: undefined, port: undefined, late: undefined, keep: undefined });
          }}
          options={[
            { value: "", label: "This computer" },
            ...targets.map((t) => ({ value: t.id, label: t.name })),
            ...(value.on && !board ? [{ value: value.on, label: value.on, meta: "not installed" }] : []),
          ]}
        />
        <small className="unit" />
      </SettingRow>
      {value.on && (
        <SettingRow
          label="Port"
          hint={
            blocked ? (
              <>
                {blocked.text}
                {blocked.command && (
                  <span className="board-way">
                    <code className="board-command">{blocked.command}</code>
                    <Key size="sm" onClick={() => copy?.(blocked.command!, "Command")}>
                      Copy
                    </Key>
                  </span>
                )}
              </>
            ) : !value.port && ports.length && !ports.some((p) => p.board) ? (
              "Automatic only takes a board that says itself what it is"
            ) : (
              `Automatic takes the ${short} that is plugged in`
            )
          }
        >
          <Select
            label="Port"
            value={value.port ?? ""}
            onChange={(port) => set({ port: port || undefined })}
            options={portChoices(state, value.port)}
          />
          <small className="unit" />
        </SettingRow>
      )}
    </SettingsSection>
  );
}

export function CodeSection({
  value,
  set,
  flowName,
}: Props & {
  /** The flow file's name without .psf; absent: it isn't saved. */
  flowName?: string;
}) {
  if (!value.on) return null;
  const late = value.late ?? "count";
  return (
    <SettingsSection title="Code">
      <SettingRow
        label="Late step"
        hint={
          late === "count"
            ? "A step that takes too long is counted, and the run goes on"
            : "A step that takes too long switches every output off"
        }
      >
        <Segmented
          label="Late step"
          options={[
            { value: "count", label: "Count" },
            { value: "stop", label: "Stop" },
          ]}
          value={late}
          // count is the default: the flow writes only what differs from it
          onChange={(late) => set({ late: late === "count" ? undefined : late })}
        />
        <small className="unit" />
      </SettingRow>
      <SettingRow
        label="Keep the sketch"
        hint={`Writes ${flowName ? `the folder ${flowName}` : "a folder"} beside the flow: the program and the library it calls`}
      >
        <Switch label="Keep the sketch" checked={!!value.keep} onChange={(keep) => set({ keep: keep || undefined })} />
        <small className="unit" />
      </SettingRow>
    </SettingsSection>
  );
}
