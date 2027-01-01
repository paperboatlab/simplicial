// The station page (owner's choice, 21 December 2026, mockups b2-*): what the window shows while it has a station and no
// flow is in front. It names the station, offers Choose a station… and Open .pst…, New flow, what the station
// provides, and the flows of the open folder or hub that are on it, newest first; then the keys of the file
// workflow (Open folder…, Open file…, Connect to a hub…) and the recent lists. With a hub open it also imports a flow from
// outside. App.tsx supplies what it reads and does what it asks: this is the drawing, on the kit's Start classes.
import { Icon, Key, Tag, useTicker } from "@paperboatlab/ui";
import { FileIcon } from "@paperboatlab/ui/files";
import { HubMark } from "@paperboatlab/ui/hub";
import { StartOpening, StartRecent, StartRow, when, type Opening, type RecentEntry } from "@paperboatlab/ui/workspace";
import { useEffect, useRef } from "react";
import { HELP } from "./docs.ts";
import type { FlowItem, Provided } from "./stationPage.ts";

export type StationPageProps = {
  /** The station's name, and its version when it has one. */
  name: string;
  version?: string;
  /** Under the name: the package's path (`package`), or what the station is. */
  line: string;
  package: boolean;
  provides: Provided[];
  /** The flows of the open folder or hub on this station; null while none is open, undefined while they are read. */
  flows: FlowItem[] | null | undefined;
  /** A hub is open: a flow can be imported into it. */
  hub: boolean;
  /** Only a Paperboat-hubs-aware desktop lists hubs: Connect to a hub… shows when some are known and the Launcher can
   *  draw its Hubs window. */
  hubs: boolean;
  recent: readonly RecentEntry[];
  home?: string;
  opening?: Opening | null;
  /** The clock the ages are told by, seconds since 1970. */
  now?: number;
  onChooseStation: () => void;
  onOpenPst: () => void;
  onNew: () => void;
  onFlow: (flow: FlowItem) => void;
  /** A .psf was picked for Import a flow…. */
  onImport: (file: File) => void;
  onOpenFolder: () => void;
  onOpenFile: () => void;
  onConnect?: () => void;
  onRecent: (entry: RecentEntry) => void;
};

export function StationPage(p: StationPageProps) {
  const picker = useRef<HTMLInputElement>(null);
  const card = useRef<HTMLElement>(null);
  // Coming up, over a flow or in its place, it takes the focus and so is read out (what had it is hidden behind the
  // page); a dialog that is open keeps it, and so does Files, where the open flow was moved to the trash.
  useEffect(() => {
    if (!document.activeElement?.closest("[role=dialog], dialog, .hub-fly"))
      card.current?.focus({ preventScroll: true });
  }, []);
  const busy = !!p.opening && !p.opening.error;
  // The clock the ages are told by, kept right while the page stands idle: it is read again once a minute.
  const clock = useTicker(true, 60_000);
  const now = p.now ?? clock / 1000;
  return (
    <section
      ref={card}
      tabIndex={-1}
      className="panel start-card"
      data-help={HELP.start}
      aria-label={`${p.name}, the station`}
    >
      <div className="start-page station-page">
        <div>
          <h2 dir="auto" title={p.name}>
            {p.name} {p.version && <Tag>{p.version}</Tag>}
          </h2>
          <p className={`station-where${p.package ? " mono" : ""}`} title={p.line}>
            <Icon name={p.package ? "file-zip" : "a-station"} />
            <span>{p.line}</span>
          </p>
          <div className="station-keys">
            <Key size="sm" icon="a-station" onClick={p.onChooseStation} disabled={busy}>
              Choose a station…
            </Key>
            <Key size="sm" icon="file-zip" onClick={p.onOpenPst} disabled={busy}>
              Open .pst…
            </Key>
          </div>
          <div className="start-acts">
            <Key kind="primary" icon="new-file" shortcut="Ctrl N" onClick={p.onNew} disabled={busy}>
              New flow
            </Key>
          </div>
          {p.provides.map((g, i) => (
            <div key={g.label} className={`start-group${i === 0 ? " station-provides" : ""}`}>
              <h3 className="start-glab">
                {g.label} <span>{g.items.length + g.more}</span>
              </h3>
              <ul className="start-list station-tags" aria-label={g.label}>
                {g.items.map((item) => (
                  <li key={item}>
                    <Tag>{item}</Tag>
                  </li>
                ))}
                {g.more > 0 && (
                  <li>
                    <Tag>+{g.more}</Tag>
                  </li>
                )}
              </ul>
            </div>
          ))}
          <div className="start-group station-open">
            <h3 className="start-glab">Open</h3>
            <div className="station-keys">
              <Key size="sm" kind="quiet" icon="folder-opened" onClick={p.onOpenFolder} disabled={busy}>
                Open folder…
              </Key>
              <Key size="sm" kind="quiet" icon="file" onClick={p.onOpenFile} disabled={busy}>
                Open file…
              </Key>
              {p.hubs && p.onConnect && (
                <Key size="sm" kind="quiet" onClick={p.onConnect} disabled={busy}>
                  <HubMark />
                  Connect to a hub…
                </Key>
              )}
            </div>
          </div>
        </div>
        <div className="start-recent">
          <div className="start-group">
            <div className="station-flowhead">
              <h3 className="start-glab">
                Flows on {p.name} <span>{p.flows?.length ? `${p.flows.length}, newest first` : ""}</span>
              </h3>
              {p.hub && (
                <>
                  <Key size="sm" onClick={() => picker.current?.click()} disabled={busy}>
                    Import a flow…
                  </Key>
                  <input
                    ref={picker}
                    type="file"
                    accept=".psf"
                    hidden
                    tabIndex={-1}
                    aria-label="Flow file to import"
                    onChange={(e) => {
                      const file = e.currentTarget.files?.[0];
                      e.currentTarget.value = ""; // the same file can be picked again
                      if (file) p.onImport(file);
                    }}
                  />
                </>
              )}
            </div>
            {p.flows === undefined ? null : p.flows === null ? (
              <p className="start-none">Open a folder or a hub to see the flows saved on {p.name}.</p>
            ) : p.flows.length ? (
              <ul className="start-list" aria-label={`Flows on ${p.name}`}>
                {p.flows.map((f) => (
                  <li key={f.path}>
                    <StartRow
                      icon={<FileIcon name={f.path} className="ws-glyph" />}
                      name={f.name}
                      detail={f.path}
                      title={f.path}
                      end={
                        <>
                          {f.open && <Tag>Open</Tag>}
                          {f.at !== undefined && when(f.at, now)}
                        </>
                      }
                      disabled={busy}
                      onClick={() => p.onFlow(f)}
                    />
                  </li>
                ))}
              </ul>
            ) : (
              <p className="start-none">No flow here uses {p.name} yet.</p>
            )}
          </div>
          <StartOpening app="simplicial" hubs={p.hubs} recent={p.recent} opening={p.opening} />
          <StartRecent
            app="simplicial"
            hubs={p.hubs}
            recent={p.recent}
            home={p.home}
            now={now}
            opening={p.opening}
            onRecent={p.onRecent}
          />
        </div>
      </div>
    </section>
  );
}
