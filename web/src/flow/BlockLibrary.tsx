// The block library (the Flow's Add block key): every block the station offers as a card, under its toolkit, as the
// Launcher's Toolkits page lists them (the kit's ToolkitList, BlockCard): at the left the toolkits on their shelves (built
// in, this station's own, installed; a User toolkit later, simplicial#82; optional toolkits not installed, with how to
// install one), a search over names, descriptions, ports, params and packages' words. A card says the block's name, kind, what it does
// and its ports. Click or Enter adds it to the Flow (as quick add does), or drag it onto the canvas (cardDrop.ts plans
// the drop). Arrows move between cards; Esc closes. Quick add (/) stays the fast way at the cursor. The Subsystems
// shelf has the .pss files of the open hub or folder (#243), a card each by its path (lib/tank), placed as a link to
// the file, and those packages installed (paperboat#259, #282), a card each under the package's name (mytools/tank),
// placed as a copy. Click or Enter places one, or drag it onto the canvas.
import { composing, Dialog, DialogList, DialogWork, Icon, Key, Panel, Tag } from "@paperboatlab/ui";
import {
  BlockCard,
  BlockSearch,
  BlockSection,
  ToolkitBlocks,
  ToolkitCard,
  ToolkitHead,
  ToolkitList,
  ToolkitRow,
  cardTowards,
  toolkitGroups,
} from "@paperboatlab/ui/toolkits";
import { shown } from "@paperboatlab/ui/canvas";
import { useEffect, useMemo, useRef, useState, type DragEvent, type KeyboardEvent } from "react";
import type { BlockDef, ToolkitStatus } from "../protocol.ts";
import { Plate } from "./BlockDrawing.tsx";
import { blockPages } from "./blockPages.ts";
import { BLOCK_DRAG, dragging } from "./cardDrop.ts";
import {
  findBlocks,
  findSubsystems,
  kindWord,
  libraryToolkits,
  shelfOf,
  type LibraryToolkit,
  type PackageNames,
  type SubsystemCard,
} from "./librarySearch.ts";
import { HELP } from "../docs.ts";
import { GUEST } from "../hubs.ts";

const ports = (b: BlockDef) => {
  const placed = shown(b, {});
  return `${placed.inputs.map((p) => p.id).join(", ") || "–"} → ${placed.outputs.map((p) => p.id).join(", ") || "–"}`;
};

/** A card: a block, or a package's subsystem. */
type Item = BlockDef | SubsystemCard;
/** Cards under their toolkit's name; null: a search's, one list. */
type Section = [LibraryToolkit | null, Item[]];
const isPss = (x: Item): x is SubsystemCard => "package" in x;

export function BlockLibrary({
  blocks,
  toolkits,
  subsystems = [],
  names,
  used,
  onAdd,
  onPlace,
  onClose,
  onToolkits,
}: {
  /** The palette: the catalog's blocks, linked ones left out. */
  blocks: BlockDef[];
  toolkits: ToolkitStatus[];
  /** The Subsystems shelf: the .pss files of the open hub or folder, and those packages installed. */
  subsystems?: SubsystemCard[];
  /** What packages are called and found by. */
  names: PackageNames;
  /** How many of each type the Flow has. */
  used: Record<string, number>;
  onAdd: (def: BlockDef) => void;
  /** A subsystem picked. */
  onPlace?: (card: SubsystemCard) => void;
  onClose: () => void;
  /** Run › Toolkits…, from a toolkit not installed. */
  onToolkits?: () => void;
}) {
  const [query, setQuery] = useState("");
  const [group, setGroup] = useState(""); // "" every toolkit; else one's key
  const [sel, setSel] = useState(0);
  const grid = useRef<HTMLDivElement>(null);
  const shelves = useMemo(
    () => libraryToolkits(blocks, toolkits, subsystems, names.label),
    [blocks, toolkits, subsystems, names],
  );
  const found = useMemo(
    (): Item[] => [...findBlocks(blocks, query, names.words), ...findSubsystems(subsystems, query)],
    [blocks, subsystems, query, names],
  );
  const picked = shelves.find((t) => t.key === group);
  const missing = picked && !picked.installed ? picked : undefined;
  // Every toolkit with no search: a section each; one toolkit, its section; a search, one list, best matches first.
  const cardsOf = (t: LibraryToolkit): Section => [t, found.filter((x) => shelfOf(x) === t.key)];
  const sections: Section[] = missing
    ? []
    : picked
      ? [cardsOf(picked)]
      : query.trim()
        ? [[null, found]]
        : shelves.filter((t) => t.installed).map(cardsOf);
  const flat = sections.flatMap(([, list]) => list);
  const at = Math.min(sel, flat.length - 1);
  const page = useMemo(() => blockPages(toolkits), [toolkits]);
  const chosen = flat[at];
  useEffect(() => setSel(0), [query, group]);
  useEffect(() => {
    void grid.current?.querySelector(`[data-i="${at}"]`)?.scrollIntoView({ block: "nearest" });
  }, [at]); // a browser may return a promise: no cleanup

  /** Up or down: the card in the nearest row that way, nearest across. */
  const vertical = (dir: "up" | "down") => {
    const boxes = [...(grid.current?.querySelectorAll<HTMLElement>("[data-i]") ?? [])].map((el) =>
      el.getBoundingClientRect(),
    );
    setSel(cardTowards(boxes, at, dir));
  };
  const onKey = (e: KeyboardEvent) => {
    if (composing(e)) return;
    if (e.target instanceof HTMLButtonElement && e.key === "Enter") return; // a key takes its own Enter
    if (e.target instanceof Element && e.target.closest(".tk-list")) return; // the toolkit list takes its own keys
    const field = e.target instanceof HTMLInputElement ? e.target : null;
    const caret = field?.selectionStart ?? 0;
    if (e.key === "ArrowDown" || e.key === "ArrowUp") vertical(e.key === "ArrowDown" ? "down" : "up");
    else if (e.key === "ArrowRight" && !(field && caret < field.value.length))
      setSel(Math.min(at + 1, flat.length - 1));
    else if (e.key === "ArrowLeft" && !(field && caret > 0)) setSel(Math.max(at - 1, 0));
    else if (e.key === "Enter" && flat[at]) pick(flat[at]);
    else return;
    e.preventDefault();
  };

  const pick = (x: Item) => (isPss(x) ? onPlace?.(x) : onAdd(x));
  /** What makes a card one to drag onto the canvas (cardDrop.ts), its data `id`. */
  const drag = (x: Item, id: string) => ({
    draggable: true,
    onDragStart: (e: DragEvent) => {
      dragging.current = x;
      e.dataTransfer.setData(BLOCK_DRAG, id);
      e.dataTransfer.effectAllowed = "copy";
      setTimeout(() => document.body.classList.add("lib-dragging")); // the library lets the pointer through to the canvas (after this event, or the drag is cancelled)
    },
    onDragEnd: () => {
      const dropped = !dragging.current; // the canvas's drop takes it (cardDrop.ts)
      dragging.current = null;
      document.body.classList.remove("lib-dragging");
      if (dropped) onClose();
    },
  });
  const pssCard = (c: SubsystemCard, i: number) => (
    <BlockCard
      key={c.path ?? `package ${c.id}`} // a folder mytools and a package mytools may both have a tank
      name={c.id}
      kind={c.pss.kind}
      description={c.note}
      ports={c.ports}
      portsTitle={`Inputs → outputs: ${c.ports}`}
      note={c.needs ? `needs ${c.needs}` : undefined}
      plate={<Icon name="a-flow" />}
      selected={i === at}
      data-i={i}
      title={`${c.path ?? c.id}: click to place ${c.path === undefined ? "a copy of it" : "it"}, or drag onto the canvas`}
      onMouseMove={() => i !== at && setSel(i)}
      onClick={() => pick(c)}
      {...drag(c, c.id)}
    />
  );
  const card = (b: Item, i: number) =>
    isPss(b) ? (
      pssCard(b, i)
    ) : (
      <BlockCard
        key={b.type}
        name={b.label}
        kind={kindWord(b)}
        description={b.description}
        ports={ports(b)}
        portsTitle={`Inputs → outputs: ${ports(b)}`}
        note={used[b.type] ? `${used[b.type]} on the Flow` : undefined}
        plate={<Plate def={b} />}
        selected={i === at}
        data-i={i}
        title={`${b.label} (${b.type}): click to add, or drag onto the canvas`}
        onMouseMove={() => i !== at && setSel(i)}
        onClick={() => onAdd(b)}
        {...drag(b, b.type)}
      />
    );

  let i = 0;
  // the focus stays in the search field, over the cards: both say the chosen card's page, so F1 opens that, not the library's
  const help = chosen && !isPss(chosen) ? page(chosen) : undefined;
  return (
    <Dialog
      type="finder"
      help={HELP["block-library"]}
      title="Block library"
      tags={[`${blocks.length} blocks`]}
      className="block-library"
      onClose={onClose}
      foot="A click or ↵ adds a block to the Flow; so does dragging it onto the canvas."
    >
      <DialogList name="Toolkits" width={220}>
        <nav className="lib-nav" aria-label="Toolkits" onKeyDown={onKey}>
          {/* a list for each shelf: a package may bring a toolkit and subsystems under one name, and a list tells its
              rows apart by their names */}
          {(shelves.length > 0 ? toolkitGroups(shelves) : [{ group: undefined, toolkits: [] }]).map((shelf, k) => (
            <ToolkitList
              key={shelf.group ?? ""}
              dense
              label={shelf.group}
              toolkits={shelf.toolkits}
              selected={shelf.toolkits.find((t) => t.key === group)?.name}
              onSelect={(t) => setGroup(t.key)}
              icon={(t) => (t.group === "Built in" ? "package" : undefined)}
              sub={(t) => (t.installed ? cardsOf(t)[1].length : (t.blocks?.length ?? ""))}
              end={() => null}
              before={
                k === 0 && (
                  <ToolkitRow
                    dense
                    toolkit={{ name: "All", installed: true }}
                    icon="a-toolkits"
                    sub={found.length}
                    end={null}
                    selected={group === ""}
                    onSelect={() => setGroup("")}
                  />
                )
              }
            />
          ))}
        </nav>
      </DialogList>
      <DialogWork>
        <Panel
          name="Blocks"
          showName={false}
          fill
          help={help}
          head={
            <BlockSearch
              autoFocus
              value={query}
              onChange={setQuery}
              count={flat.length}
              placeholder="Search names, descriptions, ports and params"
              onKeyDown={onKey}
            />
          }
        >
          <div ref={grid} className="lib-cards" role="listbox" aria-label="Blocks" onKeyDown={onKey}>
            {missing ? (
              <div className="lib-absent">
                <ToolkitHead
                  flush
                  toolkit={missing}
                  tags={<Tag>not installed</Tag>}
                  actions={
                    onToolkits && (
                      <Key size="sm" icon="extensions" onClick={onToolkits}>
                        Toolkits…
                      </Key>
                    )
                  }
                />
                <ToolkitCard
                  title="About"
                  text={missing.description}
                  foot={
                    <span>
                      {GUEST
                        ? "Only the host can install toolkits."
                        : `Install it in Toolkits…, or with paperboat toolkit install ${missing.key}, then restart the station.`}
                    </span>
                  }
                />
                {missing.blocks && (
                  <ToolkitCard title="Blocks" count={missing.blocks.length}>
                    <ToolkitBlocks blocks={missing.blocks} />
                  </ToolkitCard>
                )}
              </div>
            ) : flat.length === 0 ? (
              <p className="lib-empty">{query ? `Nothing matches “${query}”` : "This station offers no blocks here"}</p>
            ) : (
              sections.map(
                ([t, cards]) =>
                  cards.length > 0 && (
                    <BlockSection key={t?.key ?? "found"} title={t?.name} count={t ? cards.length : undefined}>
                      {cards.map((x) => card(x, i++))}
                    </BlockSection>
                  ),
              )
            )}
          </div>
        </Panel>
      </DialogWork>
    </Dialog>
  );
}
