// The station page (owner's choice, 21 December 2026, mockups b2-*): what the window shows while it has a station and no
// flow is in front. It names the station, offers Choose a station… and Open .pst…, New flow, what the station
// provides, and the flows of the open folder or hub that are on it, newest first; then the keys of the file
// workflow (Open folder…, Open file…, Connect to a hub…) and the recent lists. With a hub open it also imports a flow from
// outside. App.tsx supplies what it reads and does what it asks: this is the drawing, on the kit's Start classes.
import { Icon, Key, Spinner, Tag, useTicker } from "@paperboatlab/ui";
import { FileIcon } from "@paperboatlab/ui/files";
import { HubMark } from "@paperboatlab/ui/hub";
import {
  baseName,
  isOpening,
  recentFor,
  tilde,
  when,
  type Opening,
  type RecentEntry,
} from "@paperboatlab/ui/workspace";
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

/** How long ago `at` was, kept right while the page stands idle: this text alone is drawn again, once a minute. */
function Age({ at, now }: { at: number; now?: number }) {
  const clock = useTicker(true, 60_000);
  return when(at, now ?? clock / 1000);
}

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
  const shown = recentFor({ version: 1, recent: [...p.recent] }, "simplicial", { hubs: p.hubs });
  const row = (e: RecentEntry) => (
    <button
      type="button"
      className={`start-rec${isOpening(p.opening, e) ? " opening" : ""}`}
      title={e.path}
      disabled={busy}
      aria-busy={(isOpening(p.opening, e) && busy) || undefined}
      onClick={() => p.onRecent(e)}
    >
      {isOpening(p.opening, e) && busy ? (
        <Spinner size={16} />
      ) : e.kind === "hub" ? (
        <HubMark />
      ) : (
        <FileIcon name={e.path} kind={e.kind === "folder" ? "folder" : "file"} className="ws-glyph" />
      )}
      <span>
        <b>{baseName(e.path)}</b>
        <small
          className={isOpening(p.opening, e) && p.opening?.error ? "bad" : undefined}
          role={isOpening(p.opening, e) && p.opening?.error ? "alert" : undefined}
        >
          {(isOpening(p.opening, e) && p.opening?.error) || tilde(e.path, p.home)}
        </small>
      </span>
      <em>
        <Age at={e.at} now={p.now} />
      </em>
    </button>
  );
  const group = (title: string, rows: RecentEntry[]) =>
    rows.length > 0 && (
      <div className="start-group">
        <h3 className="start-glab">{title}</h3>
        <ul className="station-list" aria-label={title}>
          {rows.map((e) => (
            <li key={`${e.kind}:${e.path}`}>{row(e)}</li>
          ))}
        </ul>
      </div>
    );
  const none = !shown.folders.length && !shown.hubs.length && !shown.files.length;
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
              <ul className="station-list station-tags" aria-label={g.label}>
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
              <ul className="station-list" aria-label={`Flows on ${p.name}`}>
                {p.flows.map((f) => (
                  <li key={f.path}>
                    <button
                      type="button"
                      className="start-rec"
                      title={f.path}
                      disabled={busy}
                      onClick={() => p.onFlow(f)}
                    >
                      <FileIcon name={f.path} className="ws-glyph" />
                      <span>
                        <b>{f.name}</b>
                        <small>{f.path}</small>
                      </span>
                      <em className="station-end">
                        {f.open && <Tag>Open</Tag>}
                        {f.at !== undefined && <Age at={f.at} now={p.now} />}
                      </em>
                    </button>
                  </li>
                ))}
              </ul>
            ) : (
              <p className="start-none">No flow here uses {p.name} yet.</p>
            )}
          </div>
          {p.opening?.error && !shown.folders.concat(shown.hubs, shown.files).some((e) => isOpening(p.opening, e)) && (
            <div className="start-opening bad" role="alert">
              <Icon name="error" />
              <span>
                <b>Couldn't open {p.opening.name}</b>
                <small>{p.opening.error}</small>
              </span>
            </div>
          )}
          {busy && p.opening?.detail && (
            <div className="start-more" role="status">
              <span>{p.opening.detail}</span>
              {p.opening.onCancel && (
                <Key size="sm" kind="quiet" onClick={p.opening.onCancel}>
                  Cancel
                </Key>
              )}
            </div>
          )}
          {none ? (
            <p className="start-none">Nothing opened yet: what you open shows here.</p>
          ) : (
            <>
              {group("Folders", shown.folders)}
              {group("Hubs", shown.hubs)}
              {group("Files", shown.files)}
            </>
          )}
        </div>
      </div>
    </section>
  );
}
