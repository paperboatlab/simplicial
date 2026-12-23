# Select and arrange blocks

Select blocks to move, copy, turn or delete them, or to switch them off for a run. The examples use the motor flow from [[getting-started|Getting started with Simplicial]]: a PID in a loop with a motor.

## Select blocks

| To select | Do this |
| --- | --- |
| One block or wire | Click it |
| Several blocks | Hold {kbd}`Ctrl` ({kbd}`Cmd` on a Mac) and drag a box round them |
| One more, or one less | {kbd}`Ctrl` click it |
| Everything on this level | {kbd}`Ctrl A` |
| Nothing | {kbd}`Esc`, or click an empty spot |

A box picks every block it touches, and the wires of those blocks. A bar appears above the selection. It counts what you picked, for example *3 blocks · 5 wires*, and holds the actions for it.

> [!note] Picture: simplicial-select-and-arrange-bar
> **Shows:** three selected blocks and the bar above them.
> **State:** `motor-speed.psf` (beside [[getting-started]]); the Sum, the PID and the Transfer function selected with a Ctrl drag.
> **Labels:** 1 what is selected, 2 Comment, 3 Group, 4 Delete
> **Crop:** the selected blocks and the bar.
> **Alt:** Three blocks with an outline and a bar above them with the keys Comment, Group and Delete.
> **Caption:** The bar counts the selection (1). It comments blocks out (2), groups them (3) and deletes them (4).

## Move and turn them

Drag a selected block, and the others come along. The arrow keys move the selection in small steps. Wires find their own way round the blocks.

Turn or mirror a block when its ports face the wrong way. A sensor in the feedback path, for example, reads its input from the right: press {kbd}`F` to flip it.

| Key | Action |
| --- | --- |
| {kbd}`R`, {kbd}`Shift R` | Turn clockwise, or back |
| {kbd}`F` | Mirror left to right |
| {kbd}`Alt F` | Mirror top to bottom |
| {kbd}`Ctrl D` | Duplicate |
| {kbd}`Ctrl C`, {kbd}`Ctrl X`, {kbd}`Ctrl V` | Copy, cut and paste |
| {kbd}`Delete` | Delete |

Copied blocks keep their values and the wires between them. The copy belongs to this window: to use blocks in another flow, [[guides/write/save-a-subsystem|save them as a subsystem]].

To straighten a whole flow, press **Arrange** at the top of the Flow. It lays the blocks out from left to right, along their wires. That suits a chain of blocks. A flow with a feedback loop often reads better when you place its blocks yourself. {kbd}`Ctrl Z` brings the old places back.

## Switch a block off

Suppose you want to know what the PID does for the motor. You needn't delete it. Select it and open **Comment** in the bar:

| Choice | What the block does in a run | Speed of the motor, for 100 rad/s |
| --- | --- | --- |
| Neither | It controls | Settles at 100 rad/s |
| **Comment out**, {kbd}`Ctrl /` | It isn't there. Blocks behind it read 0 | Stays at 0 |
| **Bypass**, {kbd}`Ctrl Shift Y` | It passes its input on unchanged | Jumps to 139 and settles at 95 rad/s |

The bypassed run is the motor with the bare error as its voltage. It overshoots, and it never reaches 100 rad/s. The PID's integral is what closes that last gap.

The block is drawn pale while it is off. Give the same command again to switch it back on.

## Find your way in a large flow

Drag an empty spot to move the canvas, and turn the wheel to zoom. The keys at the bottom left zoom too, and the last of them fits the whole flow into view. The small map at the bottom right shows where you are. Switch **Minimap** off in {menu}`File > Settings…`, page **Simplicial**, when you don't want it.

Press {kbd}`?` for a list of everything the mouse and the keys do on the canvas.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| Nothing can be moved or deleted | Your run is still going: *A run is in progress: cancel it to edit the flow*. An example is read-only as well: [[guides/write/open-an-example\|copy it]] first. |
| A block stays when you delete it | It is linked to an object of the station. Remove the object instead, as in [[guides/write/edit-station-objects\|Change the station's objects]]. |

## See also

- **Topics:** [[guides/write/add-and-wire-blocks|Add and wire blocks]], [[guides/write/group-blocks|Group blocks]]
- **Reference:** [[reference/shortcuts|Keyboard shortcuts]]
