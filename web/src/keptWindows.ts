// Which unsaved work belongs to a window that is still there. A window holds a Web Lock of its own as long as it lives:
// the browser lets go of it when the window closes, and also when it crashes or is killed. Work whose window has gone is
// taken in hand by the same lock while it is offered, so that windows opened together ask about different work.
import { WINDOW_ID } from "./presence.ts";

const lockOf = (window: string) => `simplicial.window:${window}`;

/** Where a window that reloads, or goes on to another page of the app, leaves its id for the page that comes after it.
 *  Only on its way out: a tab made as a copy of another also gets a copy of its session storage. */
const LEFT = "simplicial.window";

let held = false;
let before = ""; // the window this one was before it was reloaded

/** This window is there from now on, for as long as it lives. */
export function holdWindow() {
  if (held) return;
  held = true;
  navigator.locks?.request(lockOf(WINDOW_ID), () => new Promise(() => {})).catch(() => {}); // refused: no storage either
  const take = () => {
    const left = sessionStorage.getItem(LEFT) ?? "";
    sessionStorage.removeItem(LEFT);
    return left;
  };
  try {
    before = take();
    window.addEventListener("pagehide", () => sessionStorage.setItem(LEFT, WINDOW_ID));
    window.addEventListener("pageshow", (e) => e.persisted && take()); // it has come back itself
  } catch {
    /* no session storage: after a reload its work is offered as any other window's */
  }
}

/** Whether `window`'s work is this window's own: from before it was reloaded, or from a place it has been in. */
export const isOwn = (window: string) => window === WINDOW_ID || (window !== "" && window === before);

/** Runs `ask` about the work of `window`, unless that window is still there or another one is asking. A browser without
 *  Web Locks (a page that is neither local nor https) can't tell, and asks. */
export async function unlessLiving(window: string, ask: () => Promise<void>) {
  if (!navigator.locks || window === WINDOW_ID) return ask();
  // the page before a reload may not have let go yet: this one waits for it
  const options = isOwn(window) ? {} : { ifAvailable: true };
  await navigator.locks.request(lockOf(window), options, (free) => (free ? ask() : undefined));
}
