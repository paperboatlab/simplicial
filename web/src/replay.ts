// Replay (#284): what a finished run looked like at any time, and moving a playhead through it.
//
// The samples are already in the trace store (traces.ts): replay reads them at t instead of at
// their end. Station changes arrive as scene.patch messages; this keeps them with the run clock,
// so the scene can be put back at t too.

import type { Entity, EntityPatch } from "./protocol.ts";
import type { TraceStore } from "./traces.ts";

/** The playhead: where a replay is and whether it runs (how fast: `Playback`). */
export type ReplayState = {
  active: boolean;
  playing: boolean;
  /** Sim time, in the run's clock. */
  time: number;
  /** The run's span (the trace store's). */
  from: number;
  to: number;
};

/** How a replay plays, as the user picked it: kept when a replay ends, so the next one plays the same. */
export type Playback = {
  /** Sim seconds per wall second. */
  speed: number;
  /** At the end, play on from the start. */
  loop: boolean;
};

/** The speeds a replay goes at (times real time), as the run notch offers for a run's pacing. */
export const REPLAY_SPEEDS = [0.1, 0.5, 1, 2, 10] as const;

/** One frame of station changes, at the run clock when it arrived. */
export type EntityFrame = { t: number; entities: EntityPatch[] };

/** The Station's history a run keeps at most (#289): this many frames or about this many bytes, whichever comes first. */
export const MAX_FRAMES = 20000;
export const MAX_BYTES = 64 * 1024 * 1024;
/** A keyframe (the whole scene) every this many frames: the scene at any time costs at most this many patches. */
export const KEY_EVERY = 256;

export type ReplayBudget = { maxFrames?: number; maxBytes?: number; keyEvery?: number };

/** About how many bytes a value takes in memory: what the budget counts (a number 8, a string 2 a character, a field 16). */
export function sizeOf(v: unknown): number {
  if (typeof v === "string") return 16 + 2 * v.length;
  if (ArrayBuffer.isView(v)) return 16 + v.byteLength;
  if (Array.isArray(v)) {
    let n = 16;
    for (const x of v) n += sizeOf(x);
    return n;
  }
  if (v && typeof v === "object") {
    let n = 32;
    for (const [, x] of Object.entries(v)) n += 16 + sizeOf(x);
    return n;
  }
  return 8;
}

/** A patch's entities with `later`'s on top, field by field by id (later fields win): the frame both together make. */
function merged(entities: EntityPatch[], later: EntityPatch[]): EntityPatch[] {
  const out = [...entities];
  const at = new Map(out.map((p, i) => [p.id, i]));
  for (const p of later) {
    const i = at.get(p.id);
    if (i === undefined) {
      at.set(p.id, out.length);
      out.push(p);
    } else out[i] = { ...out[i], ...p };
  }
  return out;
}

/** A frame's entities applied to a scene (in place): a known entity takes its fields, a whole new one joins. */
function apply(out: Record<string, Entity>, entities: EntityPatch[]): void {
  for (const p of entities) {
    const before = out[p.id];
    if (before) out[p.id] = { ...before, ...p };
    else if (p.shape && p.pos) out[p.id] = p as Entity;
  }
}

/**
 * Station history for a run (#284): the scene as it was when the run started, then each patch at
 * the time it arrived. `entitiesAt` rebuilds the scene at any point, so scrubbing moves the
 * Station back as well as the scopes.
 *
 * It has a budget (#289): past `maxFrames` frames or about `maxBytes`, it merges each pair of neighbouring frames into
 * the later one (the first frame and the last stay) and from then on keeps one frame in two of what comes, doubling each
 * time, so a long run keeps its whole span evenly, as a Scope's TraceBuffer does. Merging is exact at each kept time:
 * only the moves in between go. A keyframe every `keyEvery` frames keeps `entitiesAt` short wherever the playhead is.
 */
export class ReplayStore {
  base: Record<string, Entity> = {};
  frames: EntityFrame[] = [];
  /** About the bytes the frames take (`sizeOf`). */
  bytes = 0;
  /** It keeps 1 frame in this many: 1 until the history fills its budget. */
  thinned = 1;
  readonly maxFrames: number;
  readonly maxBytes: number;
  readonly keyEvery: number;
  /** Each frame's `sizeOf`. */
  private sizes: number[] = [];
  /** Frames merged into the last one since it was opened: a new one opens once it holds `thinned`. */
  private open = 0;
  /** keys[k] (k ≥ 1): the scene before frames[k * keyEvery]. */
  private keys: Record<string, Entity>[] = [];

  constructor(budget: ReplayBudget = {}) {
    this.maxFrames = Math.max(3, budget.maxFrames ?? MAX_FRAMES);
    this.maxBytes = budget.maxBytes ?? MAX_BYTES;
    this.keyEvery = Math.max(1, budget.keyEvery ?? KEY_EVERY);
  }

  /** A new run starts from the scene on screen now. */
  reset(base: Record<string, Entity> = {}): void {
    this.base = { ...base };
    this.frames = [];
    this.sizes = [];
    this.keys = [];
    this.bytes = 0;
    this.thinned = 1;
    this.open = 0;
  }

  clear(): void {
    this.reset();
  }

  /** A scene.patch during a run: its entities at the run clock (`t`). */
  add(t: number, entities: EntityPatch[]): void {
    if (!entities.length || !Number.isFinite(t)) return;
    // Patches are sent in clock order; a late batch still goes after what it follows.
    const n = this.frames.length;
    const last = this.frames[n - 1];
    if (last && (last.t === t || (n > 1 && this.open < this.thinned))) {
      // the same time, or thinned and the last frame still open: it takes this patch too, at the later time
      this.frames[n - 1] = { t: Math.max(last.t, t), entities: merged(last.entities, entities) };
      this.resize(n - 1);
      this.open++;
    } else {
      this.frames.push({ t, entities: [...entities] });
      this.sizes.push(0);
      this.resize(n);
      this.open = 1;
      if (n > 0 && n % this.keyEvery === 0) this.keys[n / this.keyEvery] = this.sceneAfter(n - 1);
    }
    while (this.frames.length > this.maxFrames || (this.bytes > this.maxBytes && this.frames.length > 2)) this.thin();
  }

  /** The scene at `t`: the run's base, with every patch up to t applied. */
  entitiesAt(t: number): Record<string, Entity> {
    return this.sceneAfter(this.lastAt(t));
  }

  /** Whether this run moved the station at all: without a patch, replaying the scene is pointless. */
  get moved(): boolean {
    return this.frames.length > 0;
  }

  /** The index of the last frame at or before `t` (the frames are in clock order); -1 before the first. */
  private lastAt(t: number): number {
    let lo = 0;
    let hi = this.frames.length - 1;
    if (hi < 0 || !(this.frames[0].t <= t)) return -1;
    while (lo < hi) {
      const mid = (lo + hi + 1) >> 1;
      if (this.frames[mid].t <= t) lo = mid;
      else hi = mid - 1;
    }
    return lo;
  }

  /** The scene with frames 0 to `j` applied, from the keyframe before them. */
  private sceneAfter(j: number): Record<string, Entity> {
    const k = Math.min(Math.floor((j + 1) / this.keyEvery), this.keys.length - 1);
    const from = k >= 1 && this.keys[k] ? k * this.keyEvery : 0;
    const out: Record<string, Entity> = { ...(from ? this.keys[k] : this.base) };
    for (let i = from; i <= j; i++) apply(out, this.frames[i].entities);
    return out;
  }

  private resize(i: number): void {
    const size = 24 + sizeOf(this.frames[i].entities);
    this.bytes += size - this.sizes[i];
    this.sizes[i] = size;
  }

  /** Merge each pair of neighbouring frames into the later one, past the first; the last stays as it is. */
  private thin(): void {
    const frames = this.frames;
    const out: EntityFrame[] = [frames[0]];
    for (let i = 1; i < frames.length; i += 2)
      out.push(
        i + 1 < frames.length
          ? { t: frames[i + 1].t, entities: merged(frames[i].entities, frames[i + 1].entities) }
          : frames[i],
      );
    this.frames = out;
    this.thinned *= 2;
    this.open = this.thinned;
    this.sizes = out.map(() => 0);
    this.bytes = 0;
    out.forEach((_, i) => this.resize(i));
    // the keyframes again, in one pass
    this.keys = [];
    const scene: Record<string, Entity> = { ...this.base };
    for (let i = 0; i < out.length; i++) {
      if (i > 0 && i % this.keyEvery === 0) this.keys[i / this.keyEvery] = { ...scene };
      apply(scene, out[i].entities);
    }
  }

  /** The span the Station's history covers (#289): from the run's start (its base, at 0) to its last change; null when it never moved. */
  span(): [number, number] | null {
    if (!this.frames.length) return null;
    return [Math.min(0, this.frames[0].t), this.frames[this.frames.length - 1].t];
  }

  /** The spacing of the Station's changes: the middle of the gaps between its last frames; undefined with fewer than two. */
  step(): number | undefined {
    const gaps: number[] = [];
    for (let i = Math.max(1, this.frames.length - 200); i < this.frames.length; i++) {
      const d = this.frames[i].t - this.frames[i - 1].t;
      if (d > 0 && Number.isFinite(d)) gaps.push(d);
    }
    if (!gaps.length) return undefined;
    gaps.sort((a, b) => a - b);
    return gaps[Math.floor(gaps.length / 2)];
  }
}

/** What the notch's ⋯ says once the Station's history thinned (#289): how much of the run it keeps; nothing before. */
export function thinNote(thinned: number, span: [number, number] | null, frames: number): string | undefined {
  if (thinned <= 1 || !span || frames < 2) return undefined;
  const length = span[1] - span[0];
  return `The Station's replay keeps 1 frame in ${thinned} of this run (${+length.toFixed(1)} s): a frame each ${(length / frames).toFixed(2)} s.`;
}

/**
 * A run's timeline (#289): the span its monitors sampled and its Station moved, together. A flow with no Scope whose
 * Station moved replays too; null when the run neither plotted nor moved anything.
 */
export function runSpan(traces: TraceStore, scene: ReplayStore): [number, number] | null {
  const a = traces.span();
  const b = scene.span();
  if (!a || !b) return a ?? b;
  return [Math.min(a[0], b[0]), Math.max(a[1], b[1])];
}

/** A scalar or vector value as a wire probe or readout writes it. */
export function formatProbe(v: number | number[] | unknown): string {
  const one = (x: number) =>
    Number.isFinite(x)
      ? Math.abs(x) >= 1e4 || (x !== 0 && Math.abs(x) < 1e-3)
        ? x.toExponential(2)
        : x.toFixed(3)
      : "–";
  if (typeof v === "number") return one(v);
  if (Array.isArray(v)) return `[${v.map((x) => (typeof x === "number" ? one(x) : String(x))).join(", ")}]`;
  return v === undefined ? "" : String(v);
}
