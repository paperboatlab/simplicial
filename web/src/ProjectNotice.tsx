// A question before the open flow is replaced (projectSession.ts's Notice: E1's Can't find, E5's Open it on its
// station, and the like), a dialog of its own.
import { CommandLine, Dialog, Icon, Key } from "@paperboatlab/ui";
import { HELP } from "./docs.ts";
import type { Notice } from "./projectSession.ts";

/** The notice and its answers: each closes it, then does what it says; Esc is the last answer (the safe one). */
export function ProjectNotice({ notice: n, onClose }: { notice: Notice; onClose: () => void }) {
  const choose = (run?: () => void) => {
    onClose();
    run?.();
  };
  return (
    <Dialog
      // a list wants a sheet's width, and four keys don't fit a question's on one row
      type={n.looked ? "sheet" : n.actions.length > 3 ? "form" : "question"}
      help={HELP["flow-station"]}
      title={n.title}
      wait
      focus=".dialog-actions button:last-child" // the one that goes on
      onClose={() => choose(n.actions.at(-1)?.run)}
      // the safe one at the left, the one that goes on at the right
      actions={n.actions.toReversed().map((a) => (
        <Key key={a.label} kind={a.primary ? "primary" : undefined} onClick={() => choose(a.run)}>
          {a.label}
        </Key>
      ))}
    >
      {n.text.map((t) => (
        <p key={t}>{t}</p>
      ))}
      {n.command && <CommandLine command={n.command} />}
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
