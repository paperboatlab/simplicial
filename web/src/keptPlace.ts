// Where the person is while the window changes servers (a share of the hub starts or ends): the canvas is locked and the
// flow loaded anew, which takes the cursor from the field they type in and unselects its block, closing it.
import { holdKeys } from "@paperboatlab/ui";
import type { Dispatch, SetStateAction } from "react";
import type { FlowNode, Wire } from "./flow/flowModel.ts";
import { selected } from "./flow/liveFlow.ts";

/** Call where what is being typed is to be taken (its field is left): the keys pressed from now on are kept for it. */
export function keepPlace(nodes: FlowNode[], edges: Wire[]) {
  const at = document.activeElement as HTMLInputElement | null;
  // (a text field: a button or a checkbox has no cursor)
  const field = typeof at?.selectionStart === "number" ? at : undefined;
  const cursor = field && ([field.selectionStart!, field.selectionEnd!] as const);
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
          if (field.isConnected) {
            field.focus({ preventScroll: true });
            field.setSelectionRange(...cursor!);
          }
          release!(field.isConnected);
        }),
      );
    },
  };
}
