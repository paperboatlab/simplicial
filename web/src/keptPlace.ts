// Where the person is while the window changes servers (a share of the hub starts or ends): the canvas is locked and the
// flow loaded anew, which takes the cursor from the field they type in and unselects its block, closing it.
import { holdKeys } from "@paperboatlab/ui";
import type { Dispatch, SetStateAction } from "react";
import type { FlowNode, Wire } from "./flow/flowModel.ts";
import { selected } from "./flow/liveFlow.ts";

/** A field whose cursor the canvas takes as it locks: a setting of a block or a subsystem, a frame's or a subsystem's
 *  name, a variable's. Not a note (it turns read-only) nor the name of an In or Out (not locked): both close when
 *  left, so they stay as they are. */
export const lockTakes = (at: Element | null) =>
  !!at?.matches("input.param-well, textarea.param-well, .frame-label, .crumb-here, .vedit input");

/** Call where what is being typed is to be taken (its field is left): the keys pressed from now on are kept for it. */
export function keepPlace(nodes: FlowNode[], edges: Wire[]) {
  const on = document.activeElement as HTMLInputElement | null;
  // (a note and the name of an In or Out close when left, so they are not: they keep the cursor, nothing held for them)
  const at = on?.matches(".flow-note textarea, .port-pill-name") ? null : on;
  // (a text field: a button or a checkbox has no cursor)
  const field = typeof at?.selectionStart === "number" ? at : undefined;
  const cursor = field && ([field.selectionStart!, field.selectionEnd!] as const);
  // (a variable's row goes by its name: a name or a group taken as its field is left makes the row anew, still open)
  const variableFields = () => document.querySelectorAll<HTMLInputElement>(".vedit input");
  const nth = field ? [...variableFields()].indexOf(field) : -1;
  at?.blur();
  // (the switch reads files: on a slow machine it outlasts the kit's 3 s, and what was typed is not to be dropped)
  const release = field && holdKeys({ ms: 15_000 });
  return {
    /** The flow was loaded anew: what was picked is picked, so a block that was open stays open. */
    pick(setNodes: Dispatch<SetStateAction<FlowNode[]>>, setEdges: Dispatch<SetStateAction<Wire[]>>) {
      setNodes((now) => selected(now, nodes));
      setEdges((now) => selected(now, edges));
    },
    /** The canvas takes their hand again: the field, its cursor, and in it what was typed meanwhile. */
    back() {
      if (!field) return;
      // (two frames on, the loaded flow is on the canvas and in the field)
      requestAnimationFrame(() =>
        requestAnimationFrame(() => {
          const now = field.isConnected ? field : variableFields()[nth];
          if (now) {
            now.focus({ preventScroll: true });
            now.setSelectionRange(...cursor!);
          }
          // (a field that can't take the focus, as after a refused join: its keys don't go to the page's shortcuts)
          release!(!!now && document.activeElement === now);
        }),
      );
    },
  };
}
