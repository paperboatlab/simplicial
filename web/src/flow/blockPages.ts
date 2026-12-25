// F1 on a block opens that block's page. A block has one when its group is a built-in toolkit and the docs of this
// version have the page: docs/export/help-ids.json, the list the app is built from. So a station's own block has none,
// and F1 never leads to an address that isn't there.
import helpIds from "../../../docs/export/help-ids.json" with { type: "json" };
import { blockHelp } from "../docs.ts";
import type { BlockDef, ToolkitStatus } from "../protocol.ts";
import { type BlockNode, type FlowNode, isBlock } from "./flowModel.ts";
import { builtInGroups, groupOf } from "./librarySearch.ts";

const LISTED: ReadonlySet<string> = new Set(helpIds.ids.map((e) => e.id));

export type BlockPage = (def: BlockDef) => string | undefined;

/** A block's help id on a station with these toolkits; undefined for one with no page. */
export function blockPages(toolkits: ToolkitStatus[], listed = LISTED): BlockPage {
  const builtIn = builtInGroups(toolkits);
  return (def) => {
    const id = blockHelp(def.type);
    return builtIn.has(groupOf(def)) && listed.has(id) ? id : undefined;
  };
}

/** Puts each block's help id on React Flow's element around it, which has the focus after a click or Tab and holds its
 *  card's fields. A node is made once for its source: React Flow takes a new object for a changed node. */
export function pageNodes(page: BlockPage) {
  const made = new WeakMap<FlowNode, FlowNode>();
  const mark = (n: FlowNode) => {
    const id = isBlock(n) ? page(n.data.def) : undefined;
    if (!id) return n;
    const before = made.get(n);
    if (before) return before;
    const marked = { ...n, domAttributes: { "data-help": id } as BlockNode["domAttributes"] };
    made.set(n, marked);
    return marked;
  };
  return <N extends FlowNode>(nodes: N[]): N[] => nodes.map(mark) as N[];
}
