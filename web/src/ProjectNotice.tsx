// A question before the open flow is replaced (projectSession.ts's Notice: E1's Can't find, E5's Open it on its
// station, and the like), a dialog of its own.
import { Dialog, Icon, Key } from "@paperboatlab/ui";
import { HELP } from "./docs.ts";
import type { Notice } from "./projectSession.ts";

/** The notice and its answers: each closes it, then does what it says; Esc is the last answer (the safe one). */
export function ProjectNotice({
  notice: n,
  onClose,
  onCopy,
}: {
  notice: Notice;
  onClose: () => void;
  onCopy: (text: string, what: string) => void;
}) {
  const choose = (run?: () => void) => {
    onClose();
    run?.();
  };
  return (
    <Dialog
      help={HELP["flow-station"]}
      title={n.title}
      wait
      wide={!!n.looked}
      focus={n.command ? ".dialog-actions button" : undefined}
      onClose={() => choose(n.actions.at(-1)?.run)}
      actions={n.actions.map((a) => (
        <Key key={a.label} kind={a.primary ? "primary" : undefined} onClick={() => choose(a.run)}>
          {a.label}
        </Key>
      ))}
    >
      {n.text.map((t) => (
        <p key={t}>{t}</p>
      ))}
      {n.command && (
        // the kit's command line (its Export dialog's)
        <div className="transfer-cli">
          <code title={n.command}>{n.command}</code>
          <Key kind="quiet" size="sm" icon="copy" onClick={() => onCopy(n.command!, "Command")}>
            Copy
          </Key>
        </div>
      )}
      {n.looked && (
        <ul className="looked">
          {n.looked.map(([w, what]) => (
            <li key={w}>
              <Icon name="error" />
              <code>{w}</code>
              <span>{what}</span>
            </li>
          ))}
        </ul>
      )}
    </Dialog>
  );
}
