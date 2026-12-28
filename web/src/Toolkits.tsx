// Run › Toolkits…: the optional toolkits in the kit's package manager (PackageWindow, PackagePanel: "Julix shows Julia,
// Simplicial its toolkits, Articula the Modelica libraries"), from legacy's Toolkits.tsx. The engine is the runtime, the
// installed toolkits the environment, the toolkits paperboat lists from its package index the registry; installing,
// updating and removing are the station's (`toolkit.install`, `toolkit.uninstall`; `toolkits.status` says how it goes,
// the Console what it printed). After an install the station starts again by itself and has the blocks.
import { HostOnly, newerRelease, PackagePanel, PackageWindow } from "@paperboatlab/ui/packages";
import { useEffect, useState } from "react";
import { GUEST } from "./hubs.ts";
import { RESTART_LABEL } from "./menus.ts";
import type { ClientMsg, ToolkitStatus } from "./protocol.ts";
import { registryFacts, toolkitsEngine } from "./toolkitFacts.ts";

export function Toolkits({
  toolkits,
  connected,
  version,
  station,
  asked: face,
  send,
  restart,
  restartWhy,
  onClose,
}: {
  toolkits: ToolkitStatus[];
  connected: boolean;
  /** The engine serving the station (hello.version): a module's is the build image's SDK, so this Simplicial's is shown. */
  version?: string;
  /** The toolkit whose face the Board's Install… was pressed for (QA B1). */
  asked?: string;
  /** The station's name (hello.engine). */
  station?: string;
  send: (m: ClientMsg) => void;
  restart: () => void;
  /** Why the station can't be restarted now; "" when it can. */
  restartWhy: string;
  onClose: () => void;
}) {
  // what was asked and not yet answered by a toolkits.status, so the row says so at once
  const [asked, setAsked] = useState<Record<string, string>>({});
  useEffect(() => setAsked({}), [toolkits]);
  const items = toolkits.filter((t) => !t.builtin);
  const busyOf = (t: ToolkitStatus) => t.busy ?? asked[t.name];
  const working = items.find((t) => !!busyOf(t));
  const versionOf = (t: ToolkitStatus) => (t.version && t.version !== "unknown" ? t.version : undefined);
  // the releases, once a window (GitHub's API allows 60 calls an hour: one ask, every toolkit's)
  useEffect(() => {
    if (connected && items.some((t) => !t.versions?.length)) send({ type: "toolkit.versions", name: items[0].name });
  }, [connected]); // eslint-disable-line react-hooks/exhaustive-deps -- once
  // as they are now, as it opens and each time the person comes back to it: one installed in a terminal reaches the
  // station by itself only while paperboatd runs
  useEffect(() => {
    if (!connected) return;
    const ask = () => send({ type: "toolkits.list" });
    ask();
    window.addEventListener("focus", ask);
    return () => window.removeEventListener("focus", ask);
  }, [connected]); // eslint-disable-line react-hooks/exhaustive-deps -- `send` is the connection's
  const engine = toolkitsEngine(__VERSION__, version);
  const install = (name: string, v?: string) => {
    setAsked((a) => ({ ...a, [name]: "installing" }));
    send({ type: "toolkit.install", name, ...(v ? { version: v } : {}) });
  };
  return (
    <PackageWindow title="Toolkits" tags={[engine && `engine ${engine}`, station]} onClose={onClose}>
      {/* in a shared hub these are the host's (session.cpp refuses them) */}
      <HostOnly why="Only the host can install or remove toolkits, or restart the station." off={GUEST}>
        <PackagePanel
          noun="toolkit"
          busy={working ? `${busyOf(working)} ${working.name}` : ""}
          error={
            connected ? undefined : "Not connected to a station: toolkits install into the engine that serves one."
          }
          runtime={{
            title: "Simplicial engine",
            tag: engine,
            hint: "Toolkits build against this engine and install beside it; Simplicial updates with paperboat app update simplicial.",
          }}
          environment={{
            packages: items
              .filter((t) => t.installed || busyOf(t))
              .map((t) => ({
                name: t.name,
                version: versionOf(t),
                status: busyOf(t) ? `${busyOf(t)}…` : undefined,
                keep: t.required ? "This station needs it: it can't be removed" : undefined,
                update: newerRelease(versionOf(t), t.versions),
              })),
            // a guest is told of Paperboat's, the hub's and the station's own (session.cpp), not of every one there is
            empty: GUEST
              ? "None of this hub's or Paperboat's toolkits is installed."
              : "No optional toolkits installed.",
            remove: connected
              ? (name) => {
                  setAsked((a) => ({ ...a, [name]: "uninstalling" }));
                  send({ type: "toolkit.uninstall", name });
                }
              : undefined,
            update: connected ? install : undefined,
            actions: [
              {
                label: RESTART_LABEL,
                title:
                  restartWhy || "A removed toolkit's blocks go with it; after an install the station does this itself",
                disabled: !!restartWhy,
                run: () => {
                  onClose();
                  restart();
                },
              },
            ],
          }}
          registry={{
            pickVersion: true,
            // the list is paperboat's (#132), from its index, which has toolkits: none listed is none found
            error:
              connected && !GUEST && items.length === 0
                ? "No toolkit list: Simplicial lists the toolkits Paperboat knows from its package index, and Paperboat gave none here. Check that Paperboat is installed and has fetched the index (paperboat toolkit list says why not)."
                : undefined,
            items: items.map((t) => ({
              name: t.name,
              latest: versionOf(t) ?? t.default ?? t.versions?.[0],
              description: t.description,
              repo: t.repo,
              versions: [...(t.versions ?? []), "dev"],
              facts: registryFacts(t, face),
            })),
            add: (name, v) => connected && install(name, v),
          }}
        />
      </HostOnly>
    </PackageWindow>
  );
}
