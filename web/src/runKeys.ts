// The run's own keys: while a run of this window's goes, a key pressed in the page goes to it as a Switch's click does
// (`input`, a KeyboardEvent.code), for Key and Key Hold and a Switch's `key`. Not one the page has a use for: typing, a
// dialog or the search, a shortcut, a page key (pageKeys.ts).
import { dialogOpen, ownKeys, typing } from "@paperboatlab/ui";
import { useEffect, useRef } from "react";
import type { RunState } from "./engine.ts";
import type { ClientMsg } from "./protocol.ts";

type Pressed = Pick<
  KeyboardEvent,
  "key" | "code" | "repeat" | "isComposing" | "defaultPrevented" | "target" | "ctrlKey" | "metaKey" | "altKey"
>;

const WINDOWS = ["Control", "Meta"]; // Ctrl and Cmd: its shortcuts, and picking several blocks
const MODIFIERS = ["Alt", "Shift"];
/** They press the button that has the focus. */
const presses = (e: Pick<KeyboardEvent, "key">) => e.key === " " || e.key === "Enter";

/** Whether the key going down is the run's. `clicked`: what a click of the mouse left the focus on. */
export function runKey(e: Pressed, clicked: EventTarget | null): boolean {
  if (!e.code || e.repeat || e.isComposing || e.defaultPrevented || typing(e.target)) return false;
  if (WINDOWS.includes(e.key)) return false;
  if ((e.ctrlKey || e.metaKey || e.altKey) && !MODIFIERS.includes(e.key)) return false;
  const at = e.target as Element | null;
  if (ownKeys(at) && !at?.closest(".run-player")) return false;
  // Space and Enter are for what the keyboard brought the focus to, not for what the mouse left it on: Run is Stop by now
  return !presses(e) || !at || at === clicked || at.tagName === "BODY";
}

/** Send the run its keys, and let go of those still held once the window loses the focus. */
export function useRunKeys(run: RunState | null, send: (m: ClientMsg) => void) {
  const now = useRef({ going: false, send });
  now.current = { going: run?.status === "running" && !run.waiting && !run.by, send };
  useEffect(() => {
    const held = new Set<string>();
    let clicked: Element | null = null;
    const say = (key: string, down: boolean) => now.current.send({ type: "input", key, down });
    const letGo = () => {
      for (const key of held) say(key, false);
      held.clear();
    };
    const down = (e: KeyboardEvent) => {
      if (!now.current.going || dialogOpen() || !runKey(e, clicked)) return;
      if (presses(e)) e.preventDefault();
      held.add(e.code);
      say(e.code, true);
    };
    // the page's other listeners first, whenever they were added: a key they take is not the run's
    const last = () => {
      removeEventListener("keydown", down);
      addEventListener("keydown", down);
    };
    const up = (e: KeyboardEvent) => {
      if (e.key === "Meta") return letGo(); // a Mac doesn't say which keys went up while ⌘ was down
      if (!held.delete(e.code)) return;
      if (presses(e)) e.preventDefault();
      say(e.code, false);
    };
    const focused = () => (clicked = null);
    const click = (e: MouseEvent) => (clicked = e.detail > 0 ? document.activeElement : null);
    addEventListener("keydown", last, true);
    addEventListener("keyup", up, true);
    addEventListener("blur", letGo);
    addEventListener("focusin", focused);
    addEventListener("click", click, true);
    return () => {
      letGo();
      removeEventListener("keydown", last, true);
      removeEventListener("keydown", down);
      removeEventListener("keyup", up, true);
      removeEventListener("blur", letGo);
      removeEventListener("focusin", focused);
      removeEventListener("click", click, true);
    };
  }, []);
}
