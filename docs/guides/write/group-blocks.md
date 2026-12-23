# Group blocks

When a flow gets large, put the blocks that belong together in a group. A *subsystem* folds them into one block with a name, so that the flow shows the idea first and the details on demand. A *frame* only draws a box round them.

![[motor-subsystem.psf]]

*The motor loop with its Sum and PID in a subsystem.*

## Make a subsystem

Take the motor flow of [[getting-started|the start page]]. The Sum and the PID together are its controller.

1. Hold {kbd}`Ctrl` and click the Sum and the PID.
2. In the bar above them, open **Group** and choose **Subsystem**.

One block takes their place. Every wire that crossed into the group or out of it has become a port: the wanted speed, the measured speed and the voltage. The flow runs as before, with the same result. A subsystem is a way to draw, and doesn't change the computation.

## Name it and its ports

Double-click the subsystem to go inside.

> [!note] Picture: simplicial-group-blocks-open
> **Shows:** the inside of a subsystem: its blocks, its In and Out, and the way back above the canvas.
> **State:** `motor-subsystem.psf` (beside this page) in Navigator; the subsystem Speed controller opened with a double click.
> **Labels:** 1 the way back, 2 an In, 3 an Out
> **Crop:** the Flow panel.
> **Alt:** The canvas inside a subsystem with a Sum and a PID between the ports Wanted, Measured and Voltage.
> **Caption:** Inside the subsystem. The path at the top left leads back (1). Each In (2) and Out (3) is a port of the block outside.

The path at the top left says where you are, *Flow › Subsystem*. Click the last word of it to give the subsystem a name, for example *Speed controller*.

The pills **In 1**, **In 2** and **Out 1** are its ports. Double-click a pill to name it: *Wanted*, *Measured*, *Voltage*. The names appear on the block outside. The ports stand there in the same order as the pills stand inside, from top to bottom. If one pill lies on top of another, drag it down.

{kbd}`Alt ↑`, {kbd}`Esc` or a click on *Flow* takes you back up. You can put a subsystem inside another one and go as deep as you like.

## Add a port

Drag a wire over a subsystem, and a dashed **+** port appears at its edge. Drop the wire on it: a new In or Out is made and wired.

You can also add an [[reference/blocks/group/inport|In]] or [[reference/blocks/group/outport|Out]] inside, like any other block.

## Draw a frame

A frame keeps the blocks where they are and draws a dashed box with a title round them. It is the right choice to mark a part of a flow, such as *Plant* or *Sensors*, that you want to go on seeing.

Select the blocks and choose **Group**, then **Frame**. Type its title into the head of the box, and drag its edges to resize it. The arrow in the head folds the frame into one block, and **open** unfolds it.

## Take a group apart

Press **ungroup** on the block or on the head of the frame. The blocks return to where the group stood, and the wires join up again.

## Which group to use

| Group | Looks like | Use it to |
| --- | --- | --- |
| **Subsystem** | One block with ports | Hide details, use the same part several times |
| **Frame** | A dashed box with a title | Mark a part of the flow |
| **Story** | One block in a step flow | Run signal blocks for a while as one step: [[guides/write/write-a-step-flow\|Write a step flow]] |

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| **Subsystem** is grey | *Pick blocks or groups in the same place*: some of the selected blocks are in another group or frame. |
| **Frame** is grey | *A frame goes round blocks on one level, not round groups*: a group is selected too. |
| **Story** is grey | *A story is one step of a Step flow, round signal blocks only*: the flow has no steps, or a step block is selected. |

## See also

- **Topics:** [[guides/write/save-a-subsystem|Reuse a subsystem]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/group/inport|In]], [[reference/blocks/group/outport|Out]]
- **Reference:** [[reference/interface|Interface]]
