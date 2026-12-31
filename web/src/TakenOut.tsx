// What stands over the window of a guest who is out of the shared hub, taken out by the host (paperboat-ui#822) or with
// their sign-in over: the sentences the Paperboat apps say, and what of theirs wasn't saved, to take along. Closed, the
// canvas behind it is there to read, and the Flow's live key opens it again.
import { Dialog, Key } from "@paperboatlab/ui";
import { HubGone } from "@paperboatlab/ui/hub";
import { HELP } from "./docs.ts";

export function TakenOut({ by, download, onClose }: { by?: string; download?: () => void; onClose: () => void }) {
  return (
    <Dialog
      type="question"
      title={by === undefined ? "Access ended" : "Taken out of this hub"}
      help={HELP["server-gone"]}
      onClose={onClose}
      actions={
        <>
          <Key kind={download ? undefined : "primary"} onClick={onClose}>
            Close
          </Key>
          {download && (
            <Key kind="primary" onClick={download}>
              Download draft
            </Key>
          )}
        </>
      }
    >
      {by === undefined ? <p>Copy what you need, then sign in again.</p> : <HubGone by={by} />}
    </Dialog>
  );
}
