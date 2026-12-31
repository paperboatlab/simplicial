// This window, told to its page server for as long as it lives: the server's session ends when its last window has
// closed (paperboat's docs/control.md, "What runs") and not while a page still shows. A socket says it; while there is
// none (a proxy refuses it, a connection lost for a moment) the page says it with a plain request. The server says back
// how many windows are on it. A guest's page of a shared hub says nothing: closing one ends nothing there. It doesn't
// wait for the page's own code (window.js in index.html, holdWindow.ts), so a page that takes long to load is a window
// already: it imports nothing.
// A window that goes on to another app (the switcher's morph, Back through one) says so as it leaves: the server keeps
// counting it for Settings' "Keep the previous app running", or until its tab is back.

type Held = { paperboatWindows?: number };

/** Whether the server has said that closing this window would close the last one on it. Never for a shared hub's
 *  guest, or with a development server: neither says how many there are. */
export const lastWindow = () => ((globalThis as Held).paperboatWindows ?? Infinity) <= 1;

/** Whether the window is on its way to another app, where leaving this page ends nothing: the kit's Morph has its
 *  card over the page. */
export const toAnotherApp = () => !!globalThis.document?.querySelector(".morph:not(.arriving)");

/** This tab's own word for itself, the same after it went elsewhere and came back. */
function tabName() {
  try {
    const name = sessionStorage.getItem("paperboatTab") ?? Math.random().toString(36).slice(2);
    sessionStorage.setItem("paperboatTab", name);
    return name;
  } catch {
    return "";
  }
}

export function holdWindow(): void {
  const data = globalThis.document?.documentElement.dataset;
  if (data?.guest !== undefined) return; // the gateway's page: the host's computer hears nothing of it
  const base = (data?.base ?? "").replace(/\/+$/, "");
  const path = `${base}/__paperboat/window?page=${Math.random().toString(36).slice(2)}&tab=${tabName()}`;
  const heard = (said: unknown) => {
    const windows = (said as { windows?: unknown } | undefined)?.windows;
    if (typeof windows !== "number") return;
    const prev = (globalThis as Held).paperboatWindows;
    (globalThis as Held).paperboatWindows = windows;
    if (prev !== windows) globalThis.dispatchEvent?.(new Event("paperboatwindows"));
  };
  let up = false;
  let leaving = false;
  let served = true;
  let away = false; // looked at as the page is asked to go: a slow next page may take the card away before it comes
  const ask = (gone = false) => {
    if (served)
      void fetch(gone ? `${path}&gone=1${away ? "&away=1" : ""}` : path, {
        method: "POST",
        headers: { "X-Paperboat-Page": "1" },
        keepalive: gone, // still sent by a page that is closing
      })
        .then((r) => {
          if (r.status === 404) served = false; // a development server, which has no windows to count
          return r.ok ? r.json() : undefined;
        })
        .then(heard)
        .catch(() => {});
  };
  let wait = 500;
  let opened = false;
  const open = () => {
    const at = `${location.protocol === "https:" ? "wss:" : "ws:"}//${location.host}${path}`;
    const socket = new WebSocket(at);
    socket.onopen = () => {
      up = opened = true;
      wait = 500;
    };
    socket.onmessage = (e) => heard(JSON.parse(String(e.data)));
    socket.onclose = () => {
      up = false;
      if (!leaving) ask();
      // a socket that never opened is not asked for good: the requests above go on
      if (!opened && wait > 4000) return;
      setTimeout(open, wait);
      wait = Math.min(wait * 2, 5000);
    };
  };
  setInterval(() => {
    if (!up) ask();
  }, 10_000);
  addEventListener("beforeunload", () => {
    away = toAnotherApp();
  });
  addEventListener("pagehide", () => {
    leaving = true;
    if (!up || away) ask(true);
  });
  addEventListener("pageshow", (e) => {
    leaving = away = false;
    if ((e as PageTransitionEvent | undefined)?.persisted) ask(); // back as it was: its socket may still be up
  });
  open();
}
