# Add and wire blocks

Use this to build a flow on the Flow page.

> [!note] Picture: simplicial-add-and-wire-blocks-wire
> **Shows:** a wire being drawn from the output of the PID to the input of the Transfer function.
> **State:** `motor-speed.psf` without the wire between the PID and the Transfer function; the mouse button held down after a drag from the PID's `u`, the pointer just before the `u` of the Transfer function.
> **Labels:** 1 the output you drag from, 2 the input that takes the wire
> **Crop:** the two blocks.
> **Alt:** Two blocks with a wire that follows the pointer from the one to the other.
> **Caption:** Drag from an output to an input. The inputs that can take the signal light up.

1. Press {kbd}`Alt 2` to show the Flow.
2. Press `/`, or double click an empty spot.
3. Type part of the block's name and press {kbd}`Enter`.
4. Drag from an output port to an input port to draw a wire.
5. Change a setting on the block: type a number, a variable's name or a formula such as `kp / 5`.
6. Press {kbd}`Enter` to set it.

The wire joins the two ports. A setting bound to a variable shows its name in an outline.

> [!note] Picture: simplicial-add-and-wire-blocks-library
> **Shows:** the Block library with a search for a controller.
> **State:** a new flow (Ctrl N) with the toolkit control installed; **Add block** pressed; `controller` typed in the search field; **All** chosen at the left.
> **Labels:** 1 the toolkits, 2 the search field, 3 a block, 4 its ports
> **Crop:** the dialog.
> **Alt:** The Block library with a list of toolkits, a search field and the cards of the blocks found.
> **Caption:** The Block library finds a block by its name, its description or one of its settings.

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
- [[reference/blocks/index|Blocks]]
- [[reference/shortcuts]]
