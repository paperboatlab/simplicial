// What stands over the window of somebody the host took out of the shared hub (paperboat-ui#822): the sentences every
// Paperboat app says, and what of theirs wasn't saved, to take along. Closed, the canvas behind it is there to read, and
// the Flow's live key opens it again.
import { Dialog, Key } from "@paperboatlab/ui";
import { HubGone } from "@paperboatlab/ui/hub";
import { HELP } from "./docs.ts";

export function TakenOut({ by, download, onClose }: { by: string; download?: () => void; onClose: () => void }) {
  return (
    <Dialog
      type="question"
      title="Taken out of this hub"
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
      <HubGone by={by} />
    </Dialog>
  );
}
