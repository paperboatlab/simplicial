// The run notch (simplicial#204): the run player in the bay's bottom edge, on the kit's Notch, so the pages keep their
// full height. At rest, the run as its key visual (runNotch.ts `peekOf`): a glyph or a ring, a grabber that fills, the
// time. Open (hover, focus or its key, Ctrl . or Run › Run controls, or a run's start): Run or Stop, the replay's play key, the run's
// one line (progress while it runs, the replay's timeline after: ReplayBar.tsx), the speed, the fidelity (it opens Run
// settings) and ⋯ (the next run's length and ∞, loop, Run settings…). On a board the replay, the time and the speed
// give way to the board's well (TargetWell.tsx). It never covers the Flow's canvas tools; the minimap steps aside when
// there is no room.
import { useEffect, useRef, useState, type Ref } from "react";
import {
  describe,
  Key,
  Notch,
  NotchChip,
  NotchError,
  NotchRider,
  NotchSep,
  NotchTime,
  PersonDisc,
  Popover,
  Select,
  type NotchAvoid,
  type NotchHandle,
} from "@paperboatlab/ui";
import { nameOf, someoneElses, type RunState } from "./engine.ts";
import type { RunSettings } from "./protocol.ts";
import { REPLAY_SPEEDS, type Playback, type ReplayState } from "./replay.ts";
import { digitsOf, RunLine, type ReplayControls } from "./ReplayBar.tsx";
import { SPEEDS } from "./RunSettingsDialog.tsx";
import { LENGTH_ASKED } from "./runLength.ts";
import { RunLengthField } from "./RunLengthField.tsx";
import { aheadOf, failureShown, fidelity, ownerOf, peekOf, stopsIn } from "./runNotch.ts";
import { changed } from "./runSettings.ts";
import { BehindPins, type PinChoice } from "./BehindPins.tsx";
import { realPinsNeed, targetSays } from "./behindPins.ts";
import { inSentences } from "./target.ts";
import { TargetWell, type TargetControls } from "./TargetWell.tsx";
import { HELP } from "./docs.ts";

// Lookout's drawers folded to their slim bars in the bay (by hand, or for want of room: the kit's usePanelFit) reach
// its foot: the notch fits between them
const AVOID: NotchAvoid[] = [
  ".hub-fly",
  ".pg-flow .canvas-tools",
  { selector: ".pg-flow .react-flow__panel.bottom.right", yieldTo: true },
  ".pg-station > .panel.side.hidden",
  ".pg-flow > .panel.side.hidden",
];
/** What a narrow room drops, in turn (the kit's Notch `drops`, app.css), once the run's line has given what it can (it
 *  shrinks from 140 to 64 px, #299): the fidelity (Run settings is under ⋯ too); then the time's length and the keys'
 *  words; then the time and the speed (under ⋯). */
const DROPS = ["fidelity", "short", "tight"];
/** On a board: the well's words go last, its dot stays. */
const BOARD_DROPS = [...DROPS, "words"];

type Next = { defaults: RunSettings; value: RunSettings; onChange: (v: RunSettings) => void };
/** Only what changed from the station's defaults goes with the run. */
const setter =
  ({ defaults, value, onChange }: Next) =>
  (change: RunSettings) =>
    onChange(changed({ ...value, ...change }, defaults));

/**
 * How long the next run goes (legacy RunOptions): the station's default until changed; ∞ (0 s) runs until cancelled.
 * `speed`: how fast too, here, when the player's own speed is the replay's.
 */
function RunLength(p: Next & { speed?: boolean }) {
  const duration = p.value.duration ?? p.defaults.duration ?? 10;
  const [refused, setRefused] = useState(false);
  const set = setter(p);
  return (
    <>
      <span
        className="run-options"
        title="The next run's length and speed (the station's defaults until changed; ∞ runs until cancelled)"
      >
        for
        <RunLengthField
          duration={duration}
          whenFinite={p.defaults.duration}
          onChange={(duration) => set({ duration })}
          onRefused={setRefused}
        />
        {p.speed && (
          <>
            <label>at</label>
            <RunSpeed defaults={p.defaults} value={p.value} onChange={p.onChange} />
          </>
        )}
      </span>
      {refused && (
        <small className="field-error" role="alert">
          {LENGTH_ASKED}
        </small>
      )}
    </>
  );
}

/** How fast the next run goes; during a run it changes the run at once. `theirs`: another person's run is going, at
 *  its starter's speed. */
function RunSpeed(p: Next & { theirs?: { name: string; speed?: number } }) {
  const speed = p.theirs?.speed ?? p.value.speed ?? p.defaults.speed ?? 0,
    set = setter(p);
  return (
    <Select
      label="Speed"
      value={speed}
      disabled={!!p.theirs}
      title={
        p.theirs
          ? `Only ${p.theirs.name} can change the speed`
          : "max: as fast as it can, then replay it; else times real time (1×: real time). During a run, it changes the run at once"
      }
      onChange={(speed) => set({ speed })}
      options={SPEEDS.map((x) => ({ value: x, label: x === 0 ? "max" : `${x}×` }))}
    />
  );
}

/** A replay speed of the user's own (the speed Select's Custom…): 0.1× to 100×, ↑ ↓ 0.1, Shift 1. */
const CUSTOM_SPEED = { min: 0.1, max: 100, step: 0.1, unit: "×" };

export type RunNotchProps = Next & {
  run: RunState | null;
  running: boolean;
  /** Who this connection is among those who watch runs (hello.person). */
  person?: string;
  /** Why the flow can't run, if it can't. */
  whyNot: string;
  onRun: () => void;
  onCancel: () => void;
  /** The station runs on a clock (length, speed and a replay); else it evaluates once. */
  clock: boolean;
  replay: ReplayState | null;
  playback: Playback;
  /** A finished clock run's span on the timeline, null without one. */
  span: [number, number] | null;
  controls: ReplayControls;
  /** Under ⋯ on the timeline: how much of the run the Station's replay keeps, once it thinned (`thinNote`, #289). */
  note?: string;
  /** Why the station runs natively, not from its module (hello.native, paperboat#392): a toolkit Paperboat's build image
   *  doesn't carry yet, named. A "native" chip says so; under ⋯, the line in full. */
  native?: string;
  /** The station has not started: it starts with the first run, or which of its files changed (waits.ts). A press
   *  starts it (onStart), with no run. */
  waits?: string;
  onStart?: () => void;
  /** What failed, in words: the run's host's reason (run.finished.error), else "pid1 failed", else the run's own
   *  error when no block failed it. */
  failed?: string;
  onSettings?: () => void;
  /** Save results… under ⋯ (simplicial#466): why it can't now ("" when it can). */
  saveResults?: { why: string; run: () => void };
  /** For Run › Run controls (Ctrl ., the page's registry): opens it with focus in, or closes it. */
  handle?: Ref<NotchHandle>;
  /** The flow is for a board: `running` is then a program on its way there too. */
  target?: TargetControls;
  /** The flow has pins on its station: what is behind them is chosen here. */
  pins?: PinChoice;
};

export function RunNotch(p: RunNotchProps) {
  const duration = Number(p.value.duration ?? p.defaults.duration ?? 0);
  const { target } = p;
  // a board's run is watched as it goes: there is no replay of it in the controls
  const timeline = !target && !p.running && !!p.span && p.span[1] > p.span[0];
  const playing = !!p.replay?.playing;
  // the run's own length: another person's isn't this window's next one
  const length = p.run?.duration ?? duration;
  const [from, to] = p.replay ? [p.replay.from, p.replay.to] : timeline ? p.span! : [0, p.running ? length : duration];
  // (a program on its way to a board is no run yet: there may be none, and the last one's time is not its own)
  const at = target && p.run?.status !== "running" ? null : p.run;
  const time = timeline
    ? (p.replay?.time ?? to)
    : p.running
      ? length > 0
        ? (at?.progress ?? 0) * length
        : (at?.simTime ?? 0)
      : 0;
  const digits = timeline ? digitsOf(from, to) : 1;
  // a run whose starter is gone counts down: the clock is read again as the seconds pass
  const [now, setNow] = useState(Date.now);
  const stopsAt = p.run?.stopsAt;
  useEffect(() => {
    if (stopsAt === undefined) return;
    setNow(Date.now());
    const timer = window.setInterval(() => setNow(Date.now()), 500);
    return () => window.clearInterval(timer);
  }, [stopsAt]);
  const peek = peekOf(p.run, length, p.replay, p.person, now, timeline ? to : undefined);
  const owner = ownerOf(p.run, p.person);
  const ahead = aheadOf(p.run, p.person);
  const left = stopsIn(p.run, now);
  // (a program on its way to a board is no run yet: the last one says nothing of whose it is)
  const theirs = p.running && p.run?.status === "running" && someoneElses(p.run, p.person) ? p.run.by! : undefined;
  // a run this window didn't start never opens its notch
  const opens = useRef(p.run?.by ? undefined : p.run?.id);
  if (!p.run?.by) opens.current = p.run?.id;
  const failed = !p.running && p.run?.status === "failed";
  const failure = failureShown(p.run, p.running, p.replay);
  const [more, setMore] = useState(false);
  const moreRef = useRef<HTMLSpanElement>(null);
  const [choosing, setChoosing] = useState(false);
  const targetRef = useRef<HTMLSpanElement>(null);
  const pins = p.pins && {
    says: targetSays(p.pins.value, target?.def),
    real: p.pins.value.behind === "real",
    open: choosing,
    onToggle: () => setChoosing((o) => !o),
  };
  // What the notch avoids (the Flow's canvas tools) moves when the pages slide (Navigator's page, a mode's layout); the
  // kit measures again on the bay's resize, or when told (`pb:avoid`): told when a slide ends, its room is the page's
  // as it now is, not as it was mid-slide (#299)
  const stateRef = useRef<HTMLSpanElement>(null);
  useEffect(() => {
    const bay = stateRef.current?.closest<HTMLElement>(".bay");
    if (!bay) return;
    const slid = (e: TransitionEvent) => {
      if ((e.target as Element).matches?.(".pcol")) bay.dispatchEvent(new Event("pb:avoid"));
    };
    bay.addEventListener("transitionend", slid);
    return () => bay.removeEventListener("transitionend", slid);
  }, []);
  // ⋯ is the kit's Popover, over its key and ending at its right edge: the notch's content may scroll and would clip
  // it. It also takes the player's speed when the notch is too narrow to show it (app.css)
  const [speedInMore, setSpeedInMore] = useState(false);
  const toggleMore = () => {
    const inline = moreRef.current?.closest(".run-player")?.querySelector(".run-speed");
    if (!more) setSpeedInMore(!!inline && getComputedStyle(inline).display === "none");
    setMore(!more);
  };
  const status = p.running
    ? p.run?.waiting
      ? "queued"
      : "running"
    : failed
      ? (p.failed ?? "failed")
      : (p.run?.status ?? "");
  // the player's speed: the replay's once one is on the timeline, else the run's (in a narrow notch, under ⋯)
  const speed = timeline ? (
    <Select
      label="Replay speed"
      title="Replay speed, times real time"
      value={p.playback.speed}
      onChange={p.controls.speed}
      options={REPLAY_SPEEDS.map((x) => ({ value: x, label: `${x}×` }))}
      custom={CUSTOM_SPEED}
    />
  ) : (
    p.clock && (
      <RunSpeed
        defaults={p.defaults}
        value={p.value}
        onChange={p.onChange}
        theirs={theirs && { name: nameOf(theirs), speed: p.run?.speed }}
      />
    )
  );
  return (
    <>
      <span
        ref={stateRef}
        className={`pb-said run-state run-status${p.run ? ` status-${p.run.status}` : ""}${ahead ? " after" : ""}`}
        data-status={p.run?.status ?? ""}
        aria-live="polite"
        aria-atomic="true"
      >
        {status}
      </span>
      <Notch
        help={HELP["run-controls"]}
        label="Run controls"
        shortcut={null}
        keys="Ctrl ."
        handle={p.handle}
        openOn={opens.current}
        avoid={AVOID}
        peek={peek}
        drops={target ? BOARD_DROPS : DROPS}
      >
        {/* Esc closes the notch while it is open (the kit handles it); only a closed notch leaves Esc to stop a run */}
        <span className="run-player" data-own-keys>
          {p.running ? (
            <Key
              kind="primary"
              icon="debug-stop"
              aria-label={p.run?.waiting ? "Cancel queued run" : "Stop"}
              title={
                p.run?.waiting
                  ? "Cancel queued run (Esc)"
                  : theirs
                    ? `Stop ${nameOf(theirs)}'s run (Esc)`
                    : "Stop the run (Esc)"
              }
              onClick={p.onCancel}
            >
              <span className="run-word">{p.run?.waiting ? "Queued · Cancel" : "Stop"}</span>
            </Key>
          ) : (
            <Key
              kind="primary"
              icon="play"
              aria-label="Run"
              disabled={!!p.whyNot}
              // on a board it is a picture in a narrow window, beside another: its title says which it is, greyed too
              title={
                target
                  ? `Run: ${p.whyNot || `${target.emulated ? "runs the flow on" : "sends the flow to"} the ${inSentences(target.def, target.emulated).short}, plots what it measures and takes new values (${describe("Ctrl R")})`}`
                  : p.whyNot || `Run (${describe("Ctrl R")})`
              }
              onClick={p.onRun}
            >
              <span className="run-word">Run</span>
            </Key>
          )}
          {timeline && (
            <Key
              kind="quiet"
              round
              icon={playing ? "debug-pause" : "play"}
              label={playing ? "Pause the replay" : "Replay the run"}
              onClick={() => p.controls.play(!playing)}
            />
          )}
          {/* Pause and Step for a run in progress go here once paperboat/0 has run.pause and run.step (simplicial#204) */}
          {(target || pins) && (
            <span ref={targetRef} className="run-target">
              {target ? (
                <TargetWell {...target} time={time} pins={pins} />
              ) : (
                <>
                  <NotchChip
                    aria-expanded={choosing}
                    title="Opens where the flow runs and what is behind its pins"
                    onClick={pins!.onToggle}
                  >
                    {pins!.says}
                  </NotchChip>
                  <Key
                    size="sm"
                    icon="arrow-up"
                    aria-label="Upload"
                    disabled
                    title={`Upload: needs ${realPinsNeed(p.pins!.targets)} and its real pins`}
                  >
                    <span className="run-word">Upload</span>
                  </Key>
                </>
              )}
              {choosing && p.pins && <BehindPins anchor={targetRef} onClose={() => setChoosing(false)} {...p.pins} />}
            </span>
          )}
          {!target && <NotchSep />}
          {target ? null : failure ? (
            <>
              {owner && <PersonDisc small {...owner} />}
              <NotchError title={p.failed}>{p.failed ?? "failed"}</NotchError>
            </>
          ) : (
            <>
              {ahead && (
                <span className="run-ahead">
                  after <PersonDisc small {...ahead} />
                </span>
              )}
              {left === undefined ? (
                <NotchTime
                  className="run-time"
                  value={time.toFixed(digits)}
                  unit={`/ ${to > 0 || timeline ? `${+to.toFixed(digits)} s` : "∞"}`}
                />
              ) : (
                <NotchTime className="run-lost" value={`stops in ${left}`} unit="s" />
              )}
              {/* their disc rides where the line has got to, and stays at its end once the run is over */}
              <NotchRider owner={owner} at={p.running ? (to > from ? (time - from) / (to - from) : 0) : 1}>
                <RunLine
                  from={from}
                  to={to}
                  time={time}
                  playing={playing}
                  controls={timeline ? p.controls : undefined}
                />
              </NotchRider>
            </>
          )}
          {!target && <span className="run-speed">{speed}</span>}
          {/* the well stands on its own: no rule between it and the fidelity */}
          {!target && <NotchSep className="before-fidelity" />}
          {p.waits && (
            <NotchChip className="run-waits" title={`Start station: ${p.waits}`} onClick={p.onStart}>
              {p.waits}
            </NotchChip>
          )}
          {p.native && (
            <NotchChip className="run-native" title={p.native} onClick={toggleMore}>
              native
            </NotchChip>
          )}
          <NotchChip
            className="run-fidelity"
            disabled={!p.onSettings}
            title="Run settings: the solver and the clock step"
            onClick={p.onSettings}
          >
            {fidelity(p.value, p.defaults)}
          </NotchChip>
          <span ref={moreRef} className="run-more">
            <Key
              kind="quiet"
              round
              icon="kebab-vertical"
              label="More: the run's length, loop, run settings, save results"
              aria-expanded={more}
              onClick={toggleMore}
            />
            {more && (
              <Popover
                anchor={moreRef}
                label="More"
                side="above"
                align="end"
                gap={12}
                className="run-more-pop"
                onClose={() => setMore(false)}
              >
                {speedInMore && speed}
                {p.clock && <RunLength defaults={p.defaults} value={p.value} onChange={p.onChange} speed={timeline} />}
                {timeline && (
                  <Key
                    size="sm"
                    kind="quiet"
                    className="run-loop"
                    icon="debug-restart"
                    aria-pressed={p.playback.loop}
                    onClick={() => p.controls.loop(!p.playback.loop)}
                  >
                    Loop the replay
                  </Key>
                )}
                {p.onSettings && (
                  <Key
                    size="sm"
                    kind="quiet"
                    onClick={() => {
                      setMore(false);
                      p.onSettings!();
                    }}
                  >
                    Run settings…
                  </Key>
                )}
                {p.saveResults && (
                  <span
                    title={
                      p.saveResults.why || `The run's results, every sample, as a .pbr (${describe("Ctrl Alt S")})`
                    }
                  >
                    <Key
                      size="sm"
                      kind="quiet"
                      className="run-save-results"
                      disabled={!!p.saveResults.why}
                      onClick={() => {
                        setMore(false);
                        p.saveResults!.run();
                      }}
                    >
                      Save results…
                    </Key>
                  </span>
                )}
                {timeline && p.note && <p className="run-note">{p.note}</p>}
                {p.native && <p className="run-note run-native-note">{p.native}</p>}
              </Popover>
            )}
          </span>
        </span>
      </Notch>
    </>
  );
}
