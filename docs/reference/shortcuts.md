# Keyboard shortcuts

Every key of Simplicial, and what the mouse does on the Flow. The window has the same list: press {kbd}`Ctrl /` while no block is selected, or choose {menu}`Help > Keyboard shortcuts`.

On a Mac, press {kbd}`⌘` for {kbd}`Ctrl` and {kbd}`Option` for {kbd}`Alt`. {kbd}`` Ctrl ` `` stays {kbd}`Ctrl`.

## Commands with a key

```reference keys
```

In the view **Commander**, {kbd}`Ctrl J` shows and hides the Board.

## On the Flow

{kbd}`?` shows most of these in the window.

| To do this | Keys | Mouse |
| --- | --- | --- |
| Add a block | {kbd}`/` | Double-click an empty spot |
| Select one block | | Click it |
| Select several | {kbd}`Ctrl A` for all | Drag a box with {kbd}`Ctrl`, or click them one by one with {kbd}`Ctrl` |
| Move the selection | The arrow keys | Drag it |
| Turn it | {kbd}`R` clockwise, {kbd}`Shift R` back | |
| Mirror it | {kbd}`F` left to right, {kbd}`Alt F` top to bottom | |
| Duplicate it | {kbd}`Ctrl D` | |
| Comment it out, or bypass it | {kbd}`Ctrl /`, {kbd}`Ctrl Shift Y` | |
| Delete it | {kbd}`Delete`, {kbd}`Backspace` | |
| Open the card of a block | | Double-click the block |
| Write in a [[reference/blocks/base/comment\|Note]] | {kbd}`Enter`, when it is selected. {kbd}`Esc` leaves the text as it was | Double-click it |
| Open a subsystem | | Double-click it |
| Go back up from it | {kbd}`Alt ↑`, {kbd}`Esc` | Click *Flow* in the path at the top |
| Let everything go | {kbd}`Esc` | Click an empty spot |
| Move the canvas | | Drag an empty spot |
| Zoom | | Turn the wheel |

Wires have only the mouse, apart from {kbd}`Delete`:

| To do this | Mouse |
| --- | --- |
| Join two ports | Drag from an output to an input |
| Make a branch | Drag from the wire to another input, with {kbd}`Ctrl` or with the right button |
| Remove a wire | Drag its end off the port |
| Move a port to another side | Drag its name there. A double-click on the name puts it back |
| Give a subsystem another port | Drop a wire on the dashed **+** at its edge |

## In the Block library

| Keys | What they do |
| --- | --- |
| The arrow keys | Go from card to card |
| {kbd}`Enter` | Adds the block |
| {kbd}`Esc` | Closes the library |

## Scope

Click the Scope first.

| Keys | What they do |
| --- | --- |
| {kbd}`Z` | Zooms to the box that you drag next. {kbd}`Z` or {kbd}`Esc` goes back to moving the plot |
| {kbd}`A` | Shows everything again, as a double-click does |
| {kbd}`C` | Shows two cursors to measure between, or hides them |
| {kbd}`F` | Holds the picture still while the run goes on, or follows it again |
| {kbd}`T` | Opens the trigger |
| {kbd}`G` | Shows or hides the grid |
| {kbd}`Ctrl Shift C` | Copies the picture |
| {kbd}`Ctrl` and the wheel | Zooms in time |
| {kbd}`Ctrl Shift` and the wheel | Zooms in value |

## On the Board

These work after you press **Arrange** and click an instrument, a frame or a text.

| Keys | What they do |
| --- | --- |
| The arrow keys | Move it by one cell |
| {kbd}`Enter` | Changes the words of a frame or a text |
| {kbd}`Delete` | Removes a frame or a text |

## Replay

Click the line of the replay first.

| Keys | What they do |
| --- | --- |
| {kbd}`←`, {kbd}`→` | Go back or forward by one sample |
| {kbd}`Home`, {kbd}`End` | Go to the beginning, or to the end |
| {kbd}`Space` | Plays, or pauses |
| {kbd}`Esc` | Leaves the replay |

## On the Station

| To do this | Mouse |
| --- | --- |
| Turn the scene, when it has three dimensions | Drag it |
| Move it | Drag it with the right button |
| Come closer | Turn the wheel |

## While a run goes

A flow with a [[reference/blocks/base/key|Key]], a [[reference/blocks/base/key_hold|Key hold]] or a [[reference/blocks/board/switch|Switch]] that has a key takes what you press on every page of the window. {kbd}`Esc`, {kbd}`/`, {kbd}`F1` and everything with {kbd}`Ctrl` or {kbd}`Alt` stay with the window, so give your blocks other keys. While you type into a field, or a dialog is open, the flow gets no keys.

When another window comes to the front, the flow lets go of the keys that you still hold.

## One key in several places

| Key | Where | What it does |
| --- | --- | --- |
| {kbd}`Ctrl /` | On the Flow, with a block selected | Comments the block out, or back in |
| | Elsewhere | Shows the list of keys |
| {kbd}`Esc` | With a dialog, a menu or a card open | Closes it. A number that you were typing on the card stays as it was |
| | With the run controls open | Folds them. A run goes on |
| | On the Flow, with something selected | Lets it go |
| | In a subsystem | Goes up one level |
| | During a run | Stops the run |
| | During a replay | Leaves the replay |
| | With the window of this guide open | Closes it |
| {kbd}`F1` | On the Flow, with one block selected or its card open | Opens the page of this block in the [[reference/blocks/index\|block reference]] |
| | In the block library, and in the small search on the canvas | Opens the page of the chosen block |
| | In a dialog, or after a click on a key or a field of a panel | Opens its section in [[reference/interface\|Interface]] |
| | Elsewhere | Shows this guide where you left it, or closes it |
| {kbd}`Ctrl Z` | With the Flow in view | Takes back the last change on the Flow |
| | With the Flow hidden behind another page | Nothing: {menu}`Edit > Undo` is grey and says why |
| | In the list of files | Takes back what you did last [[guides/organise/manage-files\|in the list]] |

When several lines fit {kbd}`Esc`, the upper one counts. Press it again for the next: in a subsystem with a block selected, the third {kbd}`Esc` stops the run.

## Tips

- In a browser, {kbd}`Ctrl W`, {kbd}`Ctrl N` and a few others belong to the browser. A Paperboat window has them all.
- The list of files has [[guides/organise/manage-files|keys of its own]].

## See also

- **Topics:** [[guides/write/select-and-arrange|Select and arrange blocks]], [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Reference:** [[reference/commands|Commands]], [Keyboard shortcuts of every app](pb:paperboat/reference/shortcuts)
