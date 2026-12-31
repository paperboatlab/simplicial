// The hub's files and its other apps (paperboat-ui#129): the well's Files key opens the kit's flyout over the bay
// (Simplicial has no Files panel), and Switch app… (Alt A) this workspace's apps and recent files. A flow or a station
// opens here; another app's file in that app. Make a package from these… (#282) takes the files chosen in the flyout, and
// Move to trash the same (fileTrash.tsx, with its undo and the Trash).
import { HelpScope, type useToasts } from "@paperboatlab/ui";
import type { FileEntry, FilePerson } from "@paperboatlab/ui/files";
import {
  AppSwitcher,
  baseName,
  HubFiles,
  openInApp as openPage,
  switchItems,
  type AppEntry,
  type SharedSettings,
  type RecentEntry,
} from "@paperboatlab/ui/workspace";
import { useFilePreview } from "@paperboatlab/ui/preview";
import { resultsFacts } from "@paperboatlab/ui/results";
import { useEffect, useState } from "react";
import { HELP, toast } from "./docs.ts";
import {
  listApps,
  listHub,
  listSessions,
  openApp,
  openInApp,
  readPreview,
  resultsService,
  type Root,
  rootOf,
  type Served,
  TYPES,
} from "./hubs.ts";
import { useFileTrash, type FlowInFiles } from "./fileTrash.tsx";
import { READ_ONLY } from "./locks.ts";
import { makeItem } from "./make.ts";
import type { MessageId, Values } from "./messages.ts";
import { useWorkflow } from "./state/page.tsx";

/** `names`: another value once a file or folder came or went in the hub (presence's `files`); `ws`, `recent`: the
 *  workspace and the recent list; `mode`: how another app opens (a morph or a window, the setting);
 *  `guard`, `leaving`, `settled`: unsaved work first (unsaved.tsx; `leaving` for a way out of this page); `openIn`: open
 *  a flow or a station here, told what was asked about; `example`: the window is an
 *  example's; `active`: the file open here; `flow`: what Delete and Restore need of it; `home`: this computer's home
 *  folder; `changed`: the folder's files aren't as they were; `notes`, `failed`: say it, or an error, as a toast. */
export function useHubFiles({
  sharedView,
  people,
  names,
  ws,
  recent,
  shared,
  guard,
  leaving,
  settled,
  openIn,
  example,
  active,
  flow,
  home,
  changed,
  notes,
  failed,
}: {
  sharedView?: import("@paperboatlab/ui/workspace").SharedHub;
  people: Readonly<Record<string, readonly FilePerson[]>>;
  names: number;
  ws: Served["workspace"];
  recent: RecentEntry[];
  shared: SharedSettings;
  guard: (then: (asked: string | undefined) => void) => void;
  leaving: (go: () => void) => void;
  settled: () => Promise<boolean>;
  openIn: (root: Root, path: string, asked?: string) => Promise<unknown>;
  example: boolean;
  active: string | undefined;
  flow: FlowInFiles;
  home: string | undefined;
  changed: () => void;
  notes: ReturnType<typeof useToasts>;
  failed: (id: MessageId, err: unknown, params?: Values) => void;
}) {
  const { switcher, setSwitcher, setMaking } = useWorkflow();
  const [fly, setFly] = useState(false);
  // Make a package from these… (#282): the files chosen in Show files (Shift or Ctrl click), and the dialog's files
  const [chosenFiles, setChosenFiles] = useState<string[]>([]);
  useEffect(() => {
    if (fly) setChosenFiles([]);
  }, [fly]); // the tree opens with nothing chosen
  const [apps, setApps] = useState<AppEntry[]>([]);
  useEffect(() => {
    void listApps().then(setApps);
  }, []);
  const root = rootOf(ws);
  const preview = useFilePreview({
    apps,
    self: "simplicial",
    settings: shared,
    openIn: (app, path) => openInApp(root!, app, path),
    read: (path, signal) => readPreview(root!, path, signal),
    // a results file shows in that window, drawn, unless the app that wrote it takes it
    originOf: async (path) => resultsFacts((await resultsService.open(path).manifest()).manifest).app,
    results: resultsService,
    here: (path) => {
      if (root && TYPES.some((t) => path.toLowerCase().endsWith(`.${t}`)))
        guard((asked) => void openIn(root, path, asked));
      else notes.show(toast("simplicial.msg.no-app-opens", { name: baseName(path) }));
    },
    before: settled,
    failed: (e, p) => failed("simplicial.msg.not-opened", e, { name: baseName(p) }),
  });
  const trash = useFileTrash({
    ws,
    home,
    readOnly: example ? READ_ONLY : "",
    shown: fly,
    flow,
    gone: (within) => {
      if (preview.path && within(preview.path)) preview.close();
    },
    changed,
    notes,
    failed,
  });
  const openHubFile = (p: string, how?: { explicit?: boolean }) => {
    const url = sharedView?.destination(p);
    if (url) {
      leaving(() => location.assign(url));
      return false;
    }
    return !!root && preview.open(p, how);
  };
  const makeFrom = (paths: string[]) => {
    setFly(false);
    setMaking(paths);
  };
  /** Show files' menu: Open on a file, Make a package from these… with the chosen files (else the one pressed), and Move
   *  to trash. */
  const filesMenu = (entry?: FileEntry, chosen: FileEntry[] = []) => {
    const paths = chosen.filter((e) => e.kind === "file").map((e) => e.path);
    return [
      ...(entry?.kind === "file"
        ? [
            {
              id: "open",
              label: "Open",
              run: () => {
                if (!openHubFile(entry.path)) setFly(false);
              },
            },
            "-" as const,
          ]
        : []),
      makeItem(paths, () => makeFrom(paths)),
      ...(entry ? ["-" as const, trash.item(entry.path)] : []),
    ];
  };
  /** Another app's page, at `url` or where Paperboat opens it: this window morphs, or a new one opens. */
  const toApp = (app: string, url?: string, file?: string) => {
    if (sharedView) return url && leaving(() => location.assign(url));
    const label = appLabels[app] ?? app;
    void openPage({ app, label, file }, async () => (url ? { url } : openApp(app)), {
      mode: shared.open,
      before: settled,
      path: "",
    }).catch((e) => failed("simplicial.msg.switch-failed", e, { app: label }));
  };
  const appLabels = sharedView?.labels ?? Object.fromEntries(apps.map((a) => [a.name, a.label]));
  return {
    /** The flyout is open. */
    fly,
    openHubFile,
    /** The results file of an ?open= (openOnStart.ts), in the preview window. */
    showResults: (path: string) => void preview.open(path),
    previewWindow: preview.window,
    /** The well's name: the flyout, shown and hidden. */
    showFiles: () => setFly((o) => !o),
    /** Switch app… (Alt A). */
    openSwitcher: () => {
      if (sharedView) return setSwitcher(sharedView.targets);
      if (ws) void listSessions().then((s) => setSwitcher(switchItems(s, recent, ws.root, "simplicial")));
    },
    /** Ctrl K's row for another app: on the folder or hub open here; in a shared hub, the app shared in it. */
    openAnotherApp: (app: string) => toApp(app, sharedView?.targets.find((t) => t.app === app)?.url),
    chosenFiles,
    makeFrom,
    appLabels,
    /** Edit › Undo and Redo while they are Files' (fileTrash.tsx). */
    filesUndo: trash.undo,
    /** Out of the trash: the entry, and the file it is about. */
    restore: trash.restore,
    trashDialog: trash.dialog,
    /** The flyout over the bay, while a folder or hub is open. */
    flyout: ws && (
      <HubFiles
        people={people}
        open={fly}
        onClose={() => setFly(false)}
        name={ws.name}
        keep={ws.hub ?? ws.root}
        load={() => listHub(rootOf(ws)!)}
        active={active}
        onOpen={openHubFile}
        menu={filesMenu}
        actions={trash.actions}
        drops={trash.drops}
        more={trash.more}
        version={trash.version + names}
        onSelect={(c) => setChosenFiles(c.filter((e) => e.kind === "file").map((e) => e.path))}
      />
    ),
    /** Switch app…'s dialog, while it is open. */
    switcherDialog: switcher && (
      <HelpScope id={HELP["app-switcher"]}>
        <AppSwitcher
          items={switcher}
          example={example}
          labels={appLabels}
          onClose={() => setSwitcher(null)}
          onFile={(p, how) => {
            setSwitcher(null);
            openHubFile(p, how);
          }}
          onApp={(it) => {
            setSwitcher(null);
            toApp(it.app, it.url, it.file);
          }}
        />
      </HelpScope>
    ),
  };
}
