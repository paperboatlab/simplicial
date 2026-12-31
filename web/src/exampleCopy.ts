// An example's window can't be edited or saved, only run (paperboat#75): its banner's Copy puts it in a folder of
// yours, and a save is refused with Copy offered.
import { copyExampleTo as copyOrAsk, exampleCopied, exampleNotCopied, type useToasts } from "@paperboatlab/ui";
import { tilde } from "@paperboatlab/ui/workspace";
import { toast } from "./docs.ts";
import { copyExample } from "./hubs.ts";
import { READ_ONLY } from "./locks.ts";
import { useWorkflow } from "./state/page.tsx";

/** The example open in the window: its id and name, and the folder it was opened from (`to`), if the address says. */
type Opened = { id: string; name: string; to?: string };

/** `opened`: the window's example, if any; `wsName`: the workspace's name; `home`: the user's home (paths shown with
 *  ~); `notes`: the window's toasts. `copyTo(to)`: copy it into `to`; `copyExampleTo()`: into the folder it was opened
 *  from, else one picked as Open folder… picks it; `refuse()`: say a save is refused. */
export function useExampleCopy({
  opened,
  wsName,
  home,
  notes,
}: {
  opened: Opened | null;
  wsName: string | undefined;
  home: string | undefined;
  notes: ReturnType<typeof useToasts>;
}) {
  const { setAsk } = useWorkflow();
  /** Into `to`, or without it wherever the kit finds or asks for; how it went is said in the kit's words. */
  const copyInto = (to: string | undefined) =>
    copyOrAsk({
      name: opened!.name,
      from: to,
      copy: (to) => copyExample(opened!.id, to).then((path) => tilde(path, home)),
      ask: () => setAsk("copy-to"),
      show: notes.show,
    });
  const copyTo = (to: string) => copyInto(to);
  /** A guest's Copy example, in a shared hub: into a new folder of that hub. */
  const copyToHub = (id: string, name: string) =>
    void copyExample(id).then(
      (path) => notes.show(exampleCopied(name, path, "hub")),
      (e) => notes.show(exampleNotCopied(name, e)),
    );
  const copyExampleTo = () => copyInto(opened!.to);
  /** A save in an example's window: refused, its Copy offered (the server refuses one too). */
  const refuse = () =>
    notes.show({
      ...toast("simplicial.msg.is-example", { name: opened?.name ?? wsName ?? "This", why: READ_ONLY }),
      ...(opened ? { actions: [{ label: "Copy it", primary: true, run: copyExampleTo }] } : {}),
    });
  return { copyTo, copyToHub, copyExampleTo, refuse };
}
