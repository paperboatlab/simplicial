// What the flow on the canvas needs and you haven't: the kit's NeedsNotice at the top of the bay, a row per toolkit from
// `paperboat package check`, each with the one install known to fit. Its subsystem files' toolkits (paperboat#259, #282;
// needs.ts makes the rows; it replaces #237's toast), and the package of the board it runs on (paperboat-ui#1035;
// target.ts), which Run settings says in the same words with the same Install. The kit's useNeeds holds the rows, runs
// the installs and keeps their work; a file checked again (opened again) shows it again, and hiding lasts until then. A
// shared hub's guest gets the rows with no key: the host installs.
import { Banner, Key } from "@paperboatlab/ui";
import { needKey, needMet, NeedsNotice, useNeeds, type NeedRow } from "@paperboatlab/ui/packages";
import { baseName } from "@paperboatlab/ui/workspace";
import { useEffect, type ReactNode } from "react";
import { APP, HELP } from "./docs.ts";
import { checkNeeds, GUEST, installPackage, openApps, openPackages, packagePlan } from "./hubs.ts";
import { say, type MessageId, type Values } from "./messages.ts";
import { guestRows, needRows, needsText, needsTitle, pssNeeds, refusedRows, refusedText } from "./needs.ts";
import type { BlockDef, SubsystemFile, ToolkitStatus } from "./protocol.ts";
import { boardNeeds, missingBoard } from "./target.ts";

/** A row of a .pss's NeedsNotice; `refused`: the CLI refused the whole check (#330), so the notice says it couldn't. */
type FileNeed = NeedRow & { refused?: boolean };

/** What the notices need of the page. `restart`: restart the station (a toolkit loads when it starts), once a run that
 *  goes has ended (`waits`: one goes); `working`: something is still running here (said before closing to update);
 *  `log`, `showConsole`: a refusal's Details; `failed`: say an error as a toast. */
type Page = {
  toolkits: ToolkitStatus[];
  restart: () => void;
  waits: () => boolean;
  working?: () => boolean;
  log: (level: "error", text: string) => void;
  showConsole: () => void;
  failed: (id: MessageId, err: unknown, params?: Values) => void;
};

/** A row's install: the station restarts once, after the installs, since a toolkit loads when it starts. Where the dry
 *  run says a newer Simplicial is needed and Paperboat can reopen it, one key updates and opens again. */
function installs({ restart, waits, failed, working }: Page) {
  return {
    ...(GUEST
      ? {}
      : {
          plan: (r: NeedRow) => packagePlan(r.install!.package, r.install!.version, { reopen: true }),
          app: {
            id: APP,
            label: "Simplicial",
            open: () => void openApps().catch((e) => failed("simplicial.msg.launcher-not-opened", e)),
            ...(working && { working }),
          },
        }),
    install: async (r: NeedRow, { line, apps }: { line: (line: string) => void; apps: string[] }) => {
      if (!GUEST && apps.includes(APP)) {
        await installPackage(r.install!.package, r.install!.version, line, { reopen: true });
        return false;
      }
      await installPackage(r.install!.package, r.install!.version, line);
      return `installed ${r.install!.version} · ${waits() ? "the station restarts when the run ends" : "restarting the station…"}`;
    },
    after: () => restart(),
  };
}

/** The notice's keys that aren't its own to run: the Launcher's Packages, and all the CLI said in the Console. */
function keysOf({ log, showConsole, failed }: Page) {
  return {
    onFind: () => void openPackages().catch((e) => failed("simplicial.msg.launcher-not-opened", e)),
    onDetails: (r: NeedRow) => {
      for (const line of (r.work?.why ?? "").split("\n").filter(Boolean)) log("error", line);
      showConsole();
    },
  };
}

/** The notices, and `check(what, f)`: ask what the file `f` (named `what`) needs. `toolkits`, `blocks`: the station's. */
export function useFileNeeds(page: Page & { blocks: BlockDef[] }) {
  const { toolkits, blocks } = page;
  const fileNeeds = useNeeds<FileNeed, SubsystemFile>({
    check: async (_what, f) => {
      const asked = pssNeeds(f);
      if (!asked.length) return null;
      if (GUEST) return guestRows(f, toolkits, blocks);
      const checks = await checkNeeds(asked);
      if (!checks) return null;
      // the CLI refused the list: every row says so, in its words (#330)
      if (!Array.isArray(checks)) return refusedRows(asked, checks.refused).map((r) => ({ ...r, refused: true }));
      return needRows(checks, f, toolkits, blocks);
    },
    ...installs(page),
  });
  // the toolkits changed (an install here or anywhere, the station back after its restart): each notice checked again,
  // so a met row ticks and the line goes once all are; not while one of its installs is at work
  useEffect(() => fileNeeds.recheck(), [toolkits]); // eslint-disable-line react-hooks/exhaustive-deps
  return {
    check: (what: string, f: SubsystemFile) => fileNeeds.ask(what, f),
    offer: fileNeeds.offer,
    notices: fileNeeds.notices.map((n) => (
      <div key={n.key} style={{ display: "contents" }} data-help={HELP.needs}>
        <NeedsNotice
          guest={GUEST}
          title={needsTitle(n.key, n.rows)}
          text={n.rows.some((r) => r.refused) ? refusedText(n.rows) : needsText(n.rows)}
          needs={n.rows}
          onInstall={(r) => void fileNeeds.install(n.key, [r])}
          onInstallAll={(rs) => void fileNeeds.install(n.key, rs)}
          {...keysOf(page)}
          onHide={() => fileNeeds.hide(n.key)}
        />
      </div>
    )),
  };
}

/** A board that the flow names and the station hasn't, as the page says it. */
export type BoardNeed = {
  /** The sentence of it: in Run settings, and on the run controls' board. */
  text: string;
  /** Over the flow: the notice of its package, or where there is nothing to install the sentence. */
  over: ReactNode;
  /** Run settings' keys, the notice's own. */
  keys: ReactNode;
  /** The dialog asking about updates or closing to reopen, while one is asked. */
  offer?: ReactNode;
};

/** The board `id` ("<package>/<board>") that the flow in `file` (absent: not saved) names and the station hasn't; null
 *  while it has it. A guest of a shared hub asks nothing, as the computer is the host's: they read that only the host
 *  installs. `restarting`: the station is on its way back, so what it has isn't known. `settings`: Run settings is open;
 *  it is asked again as that opens, since a package may have come meanwhile. */
export function useBoardNeed(
  id: string | undefined,
  { file, restarting, settings }: { file: string | undefined; restarting: boolean; settings: boolean },
  page: Page,
): BoardNeed | null {
  const needs = useNeeds<NeedRow, string>({
    check: async (key) => {
      const asked = [{ kind: "toolkit", name: key.split("/")[0], range: "" }];
      const checks = await checkNeeds(asked);
      if (!checks) return null;
      return boardNeeds(Array.isArray(checks) ? checks : refusedRows(asked, checks.refused), key);
    },
    ...installs(page),
  });
  useEffect(() => {
    needs.keep(id ? [id] : []);
    if (id && !GUEST) needs.ask(id, id);
  }, [id, file]); // eslint-disable-line react-hooks/exhaustive-deps -- as the board goes missing, and with each file
  useEffect(() => {
    if (!id || GUEST) return;
    // nothing held while nobody could be asked: asked afresh then
    if (needs.entries.some((e) => e.key === id)) needs.recheck(id);
    else needs.ask(id, id);
  }, [page.toolkits, settings]); // eslint-disable-line react-hooks/exhaustive-deps
  if (!id) return null;
  const entry = needs.entries.find((e) => e.key === id);
  const row = entry?.rows[0];
  const text = missingBoard(id, row ?? null);
  const said = GUEST ? `${text}. ${say("simplicial.msg.host-only", { what: "install it" }).title}` : text;
  const toDo = !!row && (!needMet(row) || !!row.work);
  const install = () => row && void needs.install(id, [row]);
  const { onFind, onDetails } = keysOf(page);
  return {
    text: said,
    offer: needs.offer,
    over: toDo ? (
      !entry!.hidden && (
        <div style={{ display: "contents" }} data-help={HELP.needs}>
          <NeedsNotice
            title={needsTitle(file ? baseName(file) : "This flow", [row])}
            text={
              row.work?.state === "failed" && !row.install
                ? "Paperboat couldn't check it, so nothing is offered."
                : "It can't run on that board until it is installed; installing restarts the station to load it."
            }
            needs={[row]}
            onInstall={install}
            onFind={onFind}
            onDetails={onDetails}
            onHide={() => needs.hide(id)}
          />
        </div>
      )
    ) : restarting ? null : (
      <Banner icon="error">{said}</Banner>
    ),
    keys: toDo && (
      <>
        {!row.work && needKey(row) && (
          <Key size="sm" kind="primary" icon="cloud-download" onClick={install}>
            {needKey(row)}
          </Key>
        )}
        {!row.work && row.state === "unknown" && (
          <Key size="sm" kind="quiet" onClick={() => onFind()}>
            Find in Packages…
          </Key>
        )}
        {row.work?.state === "failed" && row.work.why && (
          <Key size="sm" onClick={() => onDetails(row)}>
            Details
          </Key>
        )}
      </>
    ),
  };
}
