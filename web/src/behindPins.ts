// What is behind the pins (protocol/README.md "Boards"): a flow's pin blocks on a station with ports of the same names
// run against the station, or on a board against its real pins. Whether there is that choice, by the engine's own rule
// (engine/core/src/join.cpp), and what the run controls say of it. Pure; web/test/behindPins.test.ts.
import type { BlockDef, ObjectDef, RunSettings, Station, TargetDef } from "./protocol.ts";
import { type BlockNode, type FlowNode, inForm, isBlock } from "./flow/flowModel.ts";
import { isFrame } from "./flow/groups.ts";
import { heldPins } from "./flow/pins.ts";

const PIN_NAME = /^[DA]\d+$/;
const commentedOut = (n: BlockNode) => !!n.data.commented && n.data.commentMode !== "through";

/** Whether the flow's station has a port that one of the flow's pin blocks, or a pin by its name, joins: only then is
 *  there anything to choose. A flow without a pin block has nothing to do with pins. */
export function onPins(nodes: FlowNode[], station: Station | null, objects: ObjectDef[], blocks: BlockDef[]): boolean {
  const frames = nodes.filter(isFrame);
  const used = new Set(
    nodes
      .filter(isBlock)
      .filter((n) => [...n.data.def.inputs, ...n.data.def.outputs].some((p) => p.stand_in))
      // a block of two pins joins by its first one
      .flatMap((n) => heldPins([...frames, n]).slice(0, 1))
      .map((h) => h.pin),
  );
  if (!used.size) return false;
  return !!station?.objects.some((object) => {
    const type = objects.find((o) => o.type === object.type)?.block;
    const def = blocks.find((b) => b.type === type);
    const node = nodes.filter(isBlock).find((n) => n.id === object.id);
    if (!def || (node && commentedOut(node))) return false;
    const { inputs, outputs } = inForm(def, node?.data.params ?? {});
    return [...inputs, ...outputs].some((p) => p.type !== "step" && (PIN_NAME.test(p.id) || used.has(p.id)));
  });
}

/** What another target of a flow starts from: the model behind its pins and no port of the last one's, and this computer
 *  keeps nothing of a board's. */
export const runsOn = (on: string): RunSettings =>
  on
    ? { on, behind: undefined, port: undefined }
    : { on: undefined, behind: undefined, port: undefined, late: undefined, keep: undefined };

/** What the run controls call where the flow runs and what is behind its pins. */
export const targetSays = ({ on, behind }: RunSettings, board: TargetDef | undefined) =>
  on ? `${board?.short ?? on} · ${behind === "real" ? "Real pins" : "Model"}` : "Simulation";

/** What the real pins need, while the flow runs on this computer. */
export const realPinsNeed = (targets: TargetDef[]) => (targets.length === 1 ? `the ${targets[0].short}` : "a board");
