// Quick add: the kit's search at a point of the flow, over the blocks alone.
import { Search, type SearchItem } from "@paperboatlab/ui";
import { useState } from "react";
import type { BlockDef } from "./protocol.ts";
import { type Placing, withNumber } from "./searchItems.ts";

export function QuickAdd({
  at,
  items,
  blocks,
  placing,
  onClose,
}: {
  at: { x: number; y: number };
  /** The blocks' rows (searchItems.ts blockItems). */
  items: SearchItem[];
  blocks: BlockDef[];
  placing: Placing;
  onClose: () => void;
}) {
  const [typed, setTyped] = useState("");
  return (
    <div style={{ display: "contents" }} onInput={(e) => setTyped((e.target as HTMLInputElement).value)}>
      <Search
        items={withNumber(items, typed, blocks, placing)}
        app="simplicial"
        at={at}
        action="add here"
        placeholder="Add a block here"
        onClose={onClose}
      />
    </div>
  );
}
