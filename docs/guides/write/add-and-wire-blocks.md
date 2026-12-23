# Add and wire blocks

Use this to build a flow on the Flow page.

1. Press {kbd}`Alt 2` to show the Flow.
2. Press `/`, or double click an empty spot.
3. Type part of the block's name and press {kbd}`Enter`.
4. Drag from an output port to an input port to draw a wire.
5. Change a setting on the block: type a number, a variable's name or a formula such as `kp / 5`.
6. Press {kbd}`Enter` to set it.

The wire joins the two ports. A setting bound to a variable shows its name in an outline.

> [!note] Screenshot placeholder: simplicial-add-and-wire-blocks-library
> **Shows:** the Block library dialog, with **All** chosen at the left.
>
> **State:** a new flow; the search field empty.
>
> **Label:** 1 the toolkit list, 2 the search field, 3 a block card, 4 Not installed.
>
> **Crop:** the dialog. Light and dark.

## Variations

- **Add block** opens the Block library. Drag a card onto a wire to put the block into it, or near a free port to wire it.
- One output can feed many inputs: drag from it again. Or pull a branch out of a wire: {kbd}`Ctrl` drag, or right drag, from the wire onto the input.
- While you type a name in a setting, a list shows the variables. {kbd}`↓` with nothing typed lists them all, {kbd}`Tab` or {kbd}`Enter` takes one, {kbd}`Esc` hides the list.
- Remove a wire: drag its end off the port, or press the key on a selected wire.
- Move a port: drag its name to another side of the block. A double click puts it back.
- Wires run square. Wires from one output run as one line, with a dot at each branch. A feedback wire runs back below the blocks.

## If it doesn't work

- A block is not found: its toolkit is not installed. See [[guides/run/install-toolkits]].
- A wire will not connect: the two ports carry different kinds of value. See [[concepts/blocks-ports-and-values]].
- Press {kbd}`Ctrl Z` to undo.

## See also

- [[guides/write/select-and-arrange]]
- [[reference/blocks]]
- [[reference/shortcuts]]
