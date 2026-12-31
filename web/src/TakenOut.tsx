// What stands over the window of a guest who is out of the shared hub, taken out by the host (paperboat-ui#822) or with
// their sign-in over: the kit's window, as in every app, with what of theirs wasn't saved to take along. Closed, the
// canvas behind it is there to read, and the Flow's live key opens it again.
import { Key } from "@paperboatlab/ui";
import { AccessEnded } from "@paperboatlab/ui/workspace";
import { HELP } from "./docs.ts";

export function TakenOut({ by, download, onClose }: { by?: string; download?: () => void; onClose: () => void }) {
  return (
    <AccessEnded
      by={by}
      help={HELP["access-ended"]}
      onClose={onClose}
      keys={
        download && (
          // taken out, there is no key back in: taking the draft along is what goes on
          <Key kind={by === undefined ? undefined : "primary"} onClick={download}>
            Download draft
          </Key>
        )
      }
    />
  );
}
