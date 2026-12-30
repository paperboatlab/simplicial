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
  const key = (a: Notice["actions"][number], kind: "primary" | "quiet" | undefined) => (
    <Key key={a.label} kind={kind} onClick={() => choose(a.run)}>
      {a.label}
    </Key>
  );
  // where it looked makes a sheet, whose keys stand in its title bar: the one that goes on, any other before it, and
  // its × for the safe one. Without that list they are at its foot: the safe one at the left, the one that goes on at
  // the right
  const sheet = !!n.looked;
  const [goesOn, ...rest] = n.actions;
  return (
    <Dialog
      // a list wants a sheet's width, and four keys don't fit a question's on one row
      type={sheet ? "sheet" : n.actions.length > 3 ? "form" : "question"}
      help={HELP["flow-station"]}
      title={n.title}
      wait
      focus={sheet ? undefined : ".dialog-actions button:last-child"} // the one that goes on
      onClose={() => choose(n.actions.at(-1)?.run)}
      mainKey={sheet ? key(goesOn, "primary") : undefined}
      quietKey={sheet ? rest.slice(0, -1).map((a) => key(a, "quiet")) : undefined}
      actions={sheet ? undefined : n.actions.toReversed().map((a) => key(a, a.primary ? "primary" : undefined))}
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
