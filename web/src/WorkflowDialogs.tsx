// The workflow's dialogs (state/workflow.ts holds which is open): our pickers over a hub (Find the station…, Open
// file…, Save as…), Open's asks (Open from where, a typed folder or file, Copy to), Make a package and
// the folder it asks for, and the offer of an example of a package you don't have. Each does what the page's workflow
// says (App.tsx), handed in.
import { ExampleOffer, HelpScope, hubsWindow, type ExampleOfferAdapter, type useToasts } from "@paperboatlab/ui";
import type { FileEntry } from "@paperboatlab/ui/files";
import { OpenFile, SaveFile, type Hub } from "@paperboatlab/ui/hub";
import { AskOpen, shell, TypedPath, type Workspace } from "@paperboatlab/ui/workspace";
import { useRef, type RefObject } from "react";
import { HELP } from "./docs.ts";
import type { Offer } from "./exampleOffer.ts";
import { listHub, rootOf, type HubEntry, type OpenedFile, type Root } from "./hubs.ts";
import { MakePackage } from "./MakePackage.tsx";
import { useWorkflow } from "./state/page.tsx";
import type { Picked } from "./importFlow.ts";
import { named } from "./stationLink.ts";

/** The picker's preview of a flow or a station: its station, and where the flow points to it. */
const describe = (e: FileEntry) => {
  const st = (e as HubEntry).station;
  return (
    st && (
      <dl className="facts">
        <dt>station</dt>
        <dd>{named(st)}</dd>
        {st.path && (
          <>
            <dt>at</dt>
            <dd>{st.path}</dd>
          </>
        )}
      </dl>
    )
  );
};

/** `ws`, `wsHub`: the workspace, and its hub if it is one; `home`: the home folder, said as ~; `hubs`, `hubOf`: the
 *  hubs known, and one by id; `finding`: the flow Find the station… is for (its hub is where it looks); `saveName`,
 *  `saveFolder`: Save as…'s name, and the folder of the hub it opens in; `apps`: the apps' labels; `notes`: the toasts;
 *  the rest, what each dialog's answer does. */
export function WorkflowDialogs(p: {
  ws: Workspace | null;
  wsHub: Hub | undefined;
  home: string | undefined;
  hubs: Hub[];
  hubOf: (id: string) => Hub;
  finding: RefObject<{ at: OpenedFile } | null>;
  foundIt: (root: Root, path: string) => void;
  openIn: (root: Root, path: string) => Promise<unknown>;
  saveName: string;
  saveFolder?: string;
  /** Save as, from the hub's picker (`replace`: its key said Replace). */
  saveIn: (root: Root, path: string, replace: boolean) => Promise<unknown>;
  /** The flow Import a flow… picked, waiting for the hub's Save as picker: where it goes, and what saving it does
   *  (`replace`: the picker's key said Replace). */
  importing: Picked | null;
  /** The folder it opens in: the one of the station's newest flow. */
  importFolder?: string;
  importIn: (root: Root, path: string, replace: boolean) => Promise<unknown>;
  closeImport: () => void;
  openLocal: () => Promise<unknown>;
  workInFolder: (path: string) => void;
  apps: Record<string, string>;
  notes: ReturnType<typeof useToasts>;
  offer: Offer | null;
  exampleOfferAdapter: (o: Offer) => ExampleOfferAdapter;
  offerKey: (o: Offer) => string;
  closeOffer: () => void;
  copyTo: (to: string) => void;
  openPath: (path: string) => void;
}) {
  const { filePick, ask, openTypes, askFolder, making } = useWorkflow();
  const { setFilePick, setAsk, setAskFolder, setMaking } = useWorkflow();
  const { ws, wsHub, hubs, finding, offer } = p;
  // what the Save as picker lists, for Save as… and Import…: its key says Replace for a name in it, and Save while it
  // has no list yet. A file that came in since is in neither, so the save is refused rather than replacing it.
  const shown = useRef<readonly HubEntry[]>([]);
  const listToSave = async () => {
    const none: readonly HubEntry[] = [];
    shown.current = none;
    const rows = await listHub({ hub: wsHub!.id });
    if (shown.current === none) shown.current = rows; // an earlier picker's answer, late, isn't this one's
    return rows;
  };
  const replaces = (path: string) => shown.current.some((e) => e.path === path);
  const pickFolder = (title: string): Promise<string | null> => {
    const sh = shell();
    return sh ? sh.pickFolder(title) : new Promise((done) => setAskFolder({ title, done }));
  };
  return (
    <>
      {filePick === "find" && finding.current?.at.hub && (
        <HelpScope id={HELP["find-station"]}>
          <OpenFile
            what="its station"
            types={["pst"]}
            hub={p.hubOf(finding.current.at.hub)}
            list={() => listHub({ hub: finding.current!.at.hub! })}
            onOpen={(path) => p.foundIt({ hub: finding.current!.at.hub! }, path)}
            onClose={() => setFilePick(null)}
          />
        </HelpScope>
      )}
      {filePick === "open" && wsHub && (
        <HelpScope id={HELP["open-from-hub"]}>
          <OpenFile
            what={openTypes.includes("psf") ? "a flow or a station" : "a station"}
            types={openTypes}
            hub={wsHub}
            list={() => listHub({ hub: wsHub.id })}
            describe={describe}
            byParent={{ label: "By station", orphans: "No station" }}
            onOpen={(path) => void p.openIn({ hub: wsHub.id }, path)}
            onClose={() => setFilePick(null)}
          />
        </HelpScope>
      )}
      {filePick === "save" && wsHub && (
        <HelpScope id={HELP["save-to-hub"]}>
          <SaveFile
            what="the flow"
            types={["psf"]}
            hub={wsHub}
            list={listToSave}
            name={p.saveName}
            folder={p.saveFolder}
            onSave={(path) => void p.saveIn({ hub: wsHub.id }, path, replaces(path))}
            onClose={() => setFilePick(null)}
          />
        </HelpScope>
      )}
      {filePick === "import" && wsHub && p.importing && (
        <HelpScope id={HELP["save-to-hub"]}>
          <SaveFile
            what="the flow"
            types={["psf"]}
            hub={wsHub}
            list={listToSave}
            name={p.importing.name}
            folder={p.importFolder}
            onSave={(path) => void p.importIn({ hub: wsHub.id }, path, replaces(path))}
            onClose={p.closeImport}
          />
        </HelpScope>
      )}
      {ask === "open" && (
        <HelpScope id={HELP.open}>
          <AskOpen
            what={openTypes.includes("psf") ? "a flow or a station" : "a station"}
            types={openTypes}
            hubs={hubs.length}
            onLocal={() => {
              setAsk(null);
              void p.openLocal();
            }}
            onConnect={() => (setAsk(null), hubsWindow(ws?.root)?.())}
            onClose={() => setAsk(null)}
          />
        </HelpScope>
      )}
      {ask === "folder" && (
        <HelpScope id={HELP["open-folder"]}>
          <TypedPath
            title="Open folder"
            initial={ws?.kind === "folder" ? ws.root : ""}
            onClose={() => setAsk(null)}
            onOpen={(path) => {
              setAsk(null);
              p.workInFolder(path);
            }}
          />
        </HelpScope>
      )}
      {making && ws && rootOf(ws) && (
        <HelpScope id={HELP["make-package"]}>
          <MakePackage
            paths={making}
            root={rootOf(ws)!}
            rootPath={ws.root}
            hub={ws.kind === "hub" ? ws.name : undefined}
            home={p.home}
            apps={p.apps}
            show={p.notes.show}
            pickFolder={pickFolder}
            onClose={() => setMaking(null)}
          />
        </HelpScope>
      )}
      {askFolder && (
        <HelpScope id={HELP["choose-folder"]}>
          <TypedPath
            title={askFolder.title}
            onClose={() => {
              askFolder.done(null);
              setAskFolder(null);
            }}
            onOpen={(path) => {
              askFolder.done(path);
              setAskFolder(null);
            }}
          />
        </HelpScope>
      )}
      {offer && (
        <HelpScope id={HELP["example-offer"]}>
          <ExampleOffer
            key={p.offerKey(offer)}
            name={offer.name}
            pkg={offer.pkg}
            version={offer.version}
            index={offer.index}
            adds={offer.adds}
            adapter={p.exampleOfferAdapter(offer)}
            onClose={p.closeOffer}
          />
        </HelpScope>
      )}
      {ask === "copy-to" && (
        <HelpScope id={HELP["copy-example"]}>
          <TypedPath
            title="Copy the example to"
            onClose={() => setAsk(null)}
            onOpen={(path) => {
              setAsk(null);
              p.copyTo(path);
            }}
          />
        </HelpScope>
      )}
      {ask === "file" && (
        <HelpScope id={HELP["open-file"]}>
          <TypedPath
            title="Open a local file"
            what="file"
            initial={ws?.kind === "folder" ? `${ws.root}/` : ""}
            onClose={() => setAsk(null)}
            onOpen={(path) => {
              setAsk(null);
              p.openPath(path);
            }}
          />
        </HelpScope>
      )}
    </>
  );
}
