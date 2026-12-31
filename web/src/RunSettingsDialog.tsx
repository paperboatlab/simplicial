// Run › Run settings… (legacy's Solver settings, #196): how the next run goes, on the kit's Dialog with Settings' rows:
// its length, speed and clock step, the solver that integrates the blocks and station objects (but one with another
// of its own), and that solver's options. A change applies as made, to the next run (speed: to this one too, as the run notch's); the
// flow keeps only what differs from the station's defaults (runSettings.ts), in its file.
import { useState } from "react";
import { Dialog, formatNumber, Key, NumberField, Select, SettingRow, SettingsSection } from "@paperboatlab/ui";
import type { RunSettings, TargetDef } from "./protocol.ts";
import {
  changed,
  ENGINE,
  OPTION,
  READS,
  settingHint as hint,
  SOLVERS,
  solverOf,
  solversOf,
  type SolverOption,
  varies,
} from "./runSettings.ts";
import { HELP } from "./docs.ts";
import type { BoardNeed } from "./fileNeeds.tsx";
import { LENGTH_ASKED } from "./runLength.ts";
import { RunLengthField } from "./RunLengthField.tsx";
import { inSentences, stepRefusal, stepSays, targetOf, type TargetState } from "./target.ts";
import { CodeSection, TargetSection } from "./TargetSettings.tsx";

/** A run's pacing, times real time: 0 is as fast as it can (the default: then replay it on the timeline), 1 real time. */
export const SPEEDS = [0, 0.1, 0.5, 1, 2, 10];
/** A row's hint, and the station's value when the flow's differs. */

export function RunSettingsDialog({
  defaults,
  value,
  onChange,
  onClose,
  name,
  integrated,
  targets = [],
  target = null,
  flowName,
  missing = null,
}: {
  /** The station's (hello.run). */
  defaults: RunSettings;
  /** The flow's own: what differs from `defaults`. */
  value: RunSettings;
  onChange: (v: RunSettings) => void;
  onClose: () => void;
  /** The station's name, beside the title. */
  name?: string;
  /** How the last run's solver took part (run.finished.integrated): none disables the solver's rows, and says why. */
  integrated?: "none" | "clock" | "solver";
  /** The boards the station lists (catalog.targets). */
  targets?: TargetDef[];
  /** How a board stands (target.state): the flow's, when it names that one. */
  target?: TargetState | null;
  /** The flow file's name without .psf; absent: it isn't saved. */
  flowName?: string;
  /** The board the flow names and the station hasn't (fileNeeds.tsx). */
  missing?: BoardNeed | null;
}) {
  const set = (change: RunSettings) => onChange(changed({ ...value, ...change }, defaults));
  const [refused, setRefused] = useState(false); // the length typed is none
  // The dialog opens at its head, on Target's first key or else the ×: left to itself the focus goes to a key in the
  // foot, and a short window scrolls down to it.
  const [first] = useState(() => (targets.length || value.on ? 'button[aria-label="Runs on"]' : ".dialog-head button"));
  // with a board as the target the flow runs there: fixed steps and real time, on an emulated one too, whose emulator
  // keeps the chip to the computer's clock
  const onBoard = !!value.on;
  const emulated = onBoard && !!value.emulated;
  const picked = targetOf(targets, value.on);
  const board = picked && inSentences(picked, emulated);
  const short = board?.short ?? (emulated ? "emulated board" : "board");
  const state = target?.on === value.on ? target : null;
  const solver = solverOf(value, defaults);
  const clock = defaults.mode !== "once";
  const duration = value.duration ?? defaults.duration ?? 10,
    speed = value.speed ?? defaults.speed ?? 0,
    dt = value.dt ?? defaults.dt ?? ENGINE.dt;
  const refine = value.refine ?? defaults.refine ?? 1,
    outputStep = value.output_step ?? defaults.output_step ?? 0;
  const opt = (k: SolverOption) => value.solver_options?.[k] ?? defaults.solver_options?.[k] ?? ENGINE[k];
  const setOpt = (k: SolverOption, v: number) => set({ solver_options: { ...value.solver_options, [k]: v } });
  const own = Object.keys(value).length > 0;
  const unused = clock && integrated === "none";
  // an adaptive solver held to the clock (discrete blocks): a max step above the clock step changes nothing
  const held = integrated === "clock" && READS[solver].includes("max_step");
  const badStep = board ? stepRefusal(board, dt, emulated) : "";
  return (
    <Dialog
      type="sheet"
      help={HELP["run-settings"]}
      title="Run settings"
      tags={[name]}
      className="run-settings"
      focus={first}
      onClose={onClose}
      quietKey={
        <span title={own ? "Back to the station's defaults" : "Nothing differs from the station's"}>
          <Key size="sm" kind="quiet" disabled={!own} onClick={() => onChange({})}>
            Reset to the station's
          </Key>
        </span>
      }
    >
      <p className="settings-note">For the next run; the flow keeps what differs from its station in its file.</p>
      <TargetSection value={value} set={set} targets={targets} state={state} missing={missing} />
      {clock && (
        <SettingsSection title="Time">
          <SettingRow
            label="Length"
            changed={value.duration === undefined ? undefined : `Set here; the station's: ${defaults.duration} s`}
            hint={
              refused ? (
                <span className="field-error" role="alert">
                  {LENGTH_ASKED}
                </span>
              ) : (
                hint(
                  onBoard
                    ? `How long Run stays with the ${short}${emulated ? "" : ". An uploaded flow goes on without an end"}`
                    : "∞ runs until cancelled",
                  value.duration,
                  defaults.duration,
                  " s",
                  (d) => (d === 0 ? "∞" : `${formatNumber(d)} s`),
                )
              )
            }
          >
            <RunLengthField
              className="well"
              duration={duration}
              whenFinite={defaults.duration}
              onChange={(duration) => set({ duration })}
              onRefused={setRefused}
            />
          </SettingRow>
          <SettingRow
            label="Speed"
            hint={
              onBoard
                ? `The ${short} runs in real time`
                : hint(
                    "max: as fast as it can, then replay it on the timeline; or paced, times real time. During a run it changes the run at once. A flow with a Key, a Switch, a Speaker or a tunable variable, or one run until cancelled, runs live, in real time",
                    value.speed,
                    defaults.speed ?? 0,
                    "×",
                  )
            }
          >
            <Select
              label="Speed"
              value={onBoard ? 1 : speed}
              disabled={onBoard}
              onChange={(speed) => set({ speed })}
              options={
                onBoard
                  ? [{ value: 1, label: "real time" }]
                  : SPEEDS.map((x) => ({ value: x, label: x === 0 ? "max" : x === 1 ? "1× (real time)" : `${x}×` }))
              }
            />
            <small className="unit" />
          </SettingRow>
          <SettingRow
            label="Clock step"
            changed={value.dt === undefined ? undefined : `Set here; the station's: ${defaults.dt} s`}
            hint={
              badStep ? (
                <span className="field-error" role="alert">
                  {badStep}
                </span>
              ) : (
                hint(
                  board ? stepSays(board, dt, state) : "How often blocks run and monitors sample",
                  value.dt,
                  defaults.dt ?? ENGINE.dt,
                  " s",
                )
              )
            }
          >
            <NumberField
              className="well"
              aria-label="Clock step, s"
              value={dt}
              valid={(v) => v > 0}
              onChange={(v) => set({ dt: v })}
            />
            <small className="unit">s</small>
          </SettingRow>
        </SettingsSection>
      )}
      {/* a board sends what it measures once a step: these only shape how this computer logs a run */}
      {clock && !onBoard && (
        <SettingsSection title="Output">
          <SettingRow
            label="Refine"
            hint={hint(
              "How finely Scopes and Graphs draw: this many points per solver step, the continuous signals evaluated inside it (1: at the steps only)",
              value.refine,
              defaults.refine ?? 1,
            )}
          >
            <NumberField
              className="well"
              aria-label="Refine"
              value={refine}
              valid={(v) => Number.isInteger(v) && v >= 1 && v <= 1000}
              disabled={outputStep > 0}
              onChange={(v) => set({ refine: v })}
            />
            <small className="unit" />
          </SettingRow>
          <SettingRow
            label="Output step"
            hint={hint(
              "Scopes and Graphs draw at its multiples only, the continuous signals evaluated there; 0: at the solver's steps",
              value.output_step,
              defaults.output_step ?? 0,
              " s",
            )}
          >
            <NumberField
              className="well"
              aria-label="Output step, s"
              value={outputStep}
              valid={(v) => v >= 0}
              onChange={(v) => set({ output_step: v })}
            />
            <small className="unit">s</small>
          </SettingRow>
        </SettingsSection>
      )}
      <SettingsSection title="Solver">
        {unused && (
          <p className="settings-note solver-unused">
            The last run had nothing for the solver to integrate: no station object is a Model and nothing in the flow
            is continuous (a Sine, a block that integrates), so every block ran once per clock step. The solver and its
            options change nothing here; the clock step does. Add a source of time (a Sine, a Ramp) or a block that
            integrates (an Integrator, a PID, a transfer function) and run again.
          </p>
        )}
        <SettingRow
          label="Solver"
          hint={
            onBoard
              ? `Fixed steps only: the ${short} has no time to try a step twice`
              : SOLVERS.find(([s]) => s === solver)?.[2]
          }
        >
          <Select
            label="Solver"
            value={solver}
            disabled={unused}
            onChange={(solver) => set({ solver })}
            options={solversOf(defaults).map((s) => ({
              value: s,
              label: SOLVERS.find(([x]) => x === s)![1],
              ...(onBoard && varies(s)
                ? { disabled: true, meta: "steps vary", why: `Its steps vary, and the ${short} needs fixed ones` }
                : {}),
            }))}
          />
          <small className="unit" />
        </SettingRow>
        {READS[solver].map((k) => {
          const o = OPTION[k];
          const why =
            k === "max_step" && held
              ? `. The last run's steps stopped at every clock step (${formatNumber(dt)} s: discrete blocks, or a Step flow, hold it to the clock), so only a max step below that changes it`
              : "";
          return (
            <SettingRow
              key={k}
              label={o.label}
              hint={hint(
                `${o.hint}${o.zero ? `; 0: ${o.zero}` : ""}${why}`,
                value.solver_options?.[k],
                defaults.solver_options?.[k] ?? ENGINE[k],
                o.unit ? ` ${o.unit}` : "",
              )}
            >
              <NumberField
                className="well"
                aria-label={o.label}
                value={opt(k)}
                valid={o.valid}
                disabled={unused}
                onChange={(v) => setOpt(k, v)}
              />
              <small className="unit">{o.unit}</small>
            </SettingRow>
          );
        })}
        {READS[solver].length === 0 && (
          <p className="settings-note">{SOLVERS.find(([s]) => s === solver)![1]} has no options of its own.</p>
        )}
      </SettingsSection>
      <CodeSection value={value} set={set} flowName={flowName} />
    </Dialog>
  );
}
