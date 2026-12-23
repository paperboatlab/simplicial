# Select and arrange blocks

Use this to move, copy, switch off and tidy blocks.

> [!note] Picture: simplicial-select-and-arrange-bar
> **Shows:** three selected blocks and the bar above them.
> **State:** `motor-speed.psf`; the Sum, the PID and the Transfer function selected with Ctrl and a drag.
> **Labels:** 1 what is selected, 2 Comment, 3 Group, 4 Delete
> **Crop:** the selected blocks and the bar.
> **Alt:** Three blocks with an outline and a bar above them with the keys Comment, Group and Delete.
> **Caption:** The bar above a selection says what is selected and what you can do with it.

1. Click a block to select it, or {kbd}`Ctrl` drag a box ({kbd}`Cmd` on a Mac).
2. {kbd}`Ctrl` click to add or remove one block.
3. Use the bar above the selection: **Comment**, **Group** or **Delete**.
4. Press **Arrange** in the Flow's head to lay the blocks out along their wires.

The bar names the selection, for example *2 blocks · 4 wires*. Selected blocks have a thin accent outline.

## Variations

- {kbd}`R` rotates, {kbd}`Shift R` rotates back. {kbd}`F` and {kbd}`Alt F` flip.
- {kbd}`Ctrl D` duplicates. {kbd}`Delete` or {kbd}`Backspace` deletes.
- {kbd}`Ctrl /` comments a block out: it takes no part in a run. {kbd}`Ctrl Shift Y` bypasses it.
- {kbd}`Ctrl C`, {kbd}`Ctrl X` and {kbd}`Ctrl V` copy, cut and paste.
- The minimap shows the whole flow. Switch it in {menu}`Settings > Simplicial`.
- The selection box shows only while you drag. Wires selected with blocks are drawn thicker, in the accent colour.

## If it doesn't work

- *Pick a block: groups and wires can't be commented out*: select blocks only.
- A linked object's block stays when you delete: it comes from the station.

## See also

- [[guides/write/group-blocks]]
- [[reference/shortcuts]]
