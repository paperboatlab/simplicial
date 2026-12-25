# Add and wire blocks

A flow grows a block at a time: add a block, give it its values, and draw a wire from its output to the next input. This page does it with a small motor on a constant voltage. A Step switches the voltage on, a Transfer function stands for the motor, and a Scope plots the voltage and the speed.

![[motor-open-loop.psf]]

*The finished flow. The Saturation stands for a battery that can't give more than 6 V.*

## Add a block

Double-click an empty spot of the Flow, or press {kbd}`/`, and type the name of a block. {kbd}`Enter` puts the block on that spot. Add a Step, a Transfer function and a Scope this way, from left to right.

The search knows other words too: `limit` finds the Saturation, which keeps a signal between a minimum and a maximum. Under the list you read what the chosen block does, and you see its ports.

For a value of your own, type `number`, `text`, `matrix` or `boolean`. Each of these rows adds a [[reference/blocks/base/constant|Constant]] of that type. A number that you type has a row too: **Number 6** adds a Constant with the value 6.

To look through all the blocks, press **Add block** at the top of the Flow. The **Block library** has a card for each one, sorted by *toolkit*, a set of blocks on one subject. Press {kbd}`Enter` to add the chosen block, or drag its card onto the canvas.

> [!note] Picture: simplicial-add-and-wire-blocks-library
> **Shows:** the Block library with a search for a word that stands in the descriptions.
> **State:** `motor-open-loop.psf` (beside this page) open; **Add block** pressed; `minimum` typed in the search field; **All** chosen at the left; the Saturation chosen.
> **Labels:** 1 the toolkits, 2 the search, 3 a block with its ports
> **Place:** here. Also in reference/interface.md, section *Block library*, with the same caption.
> **Crop:** the dialog.
> **Alt:** The Block library with a list of toolkits, a search field and the cards of the blocks found.
> **Caption:** The Block library: the toolkits (1), the search (2) and a card with what the block does and its ports (3).

The toolkits under *Not installed* are shown with the number of blocks they would add. [[guides/run/install-toolkits|Install a toolkit]] tells how to get one.

## Set its values

Double-click a block to open its card. It lists the ports and, below them, the block's settings, called *params*. Click a value, type the new one and press {kbd}`Enter`. A click beside the card closes it.

| Block | Param | Value | Why |
| --- | --- | --- | --- |
| Step | **value** | `10` | The motor gets 10 V, after the 1 s in **at** |
| Transfer function | **num** | `400` | The motor turns at 20 rad/s for each volt |
| | **den** | `1 12 20` | It gets there in about two seconds |

A param also takes the name of a [[guides/write/use-variables|variable]], or a formula such as `kp / 5`. To see the params of a block all the time, press **unfold** on its card: the block stays open on the canvas until you press **fold**.

## Draw a wire

Drag from an output, the circle at the right edge of a block, to an input at the left edge of another. The input you are about to join grows and shows its name, and the inputs that can't take the wire turn pale. Let go near it, and the wire snaps to it. Wire the Step to the Transfer function, and the Transfer function to the lower input of the Scope.

> [!note] Picture: simplicial-add-and-wire-blocks-wire
> **Shows:** a wire being drawn from the output of the Transfer function to the lower input of the Scope.
> **State:** `motor-open-loop.psf` without the wire between the Transfer function and the Scope; the mouse button held down after a drag from the output, the pointer on the input `b` of the Scope.
> **Labels:** 1 the output you drag from, 2 the input that takes the wire
> **Crop:** the two blocks.
> **Alt:** Two blocks with a dashed wire from the one to the other, and the second input of the Scope enlarged.
> **Caption:** Drag from an output (1) to an input (2). The input grows when the wire will join it.

One output can feed many inputs. To plot the voltage too, pull a branch out of the wire that carries it: hold {kbd}`Ctrl` and drag from the wire to the upper input of the Scope. The right mouse button does the same without a key. The two wires share one line up to a dot, where they part.

An input takes one wire. When you draw a second one to it, it replaces the first.

Press {kbd}`Ctrl R`. The speed rises to 200 rad/s: 10 V at 20 rad/s for each volt.

## Put a block into a wire

The battery of this motor gives 6 V at most, so a Saturation belongs between the voltage and the motor. Open the Block library, search for it, and drag its card onto the wire. The wire turns bold and a line of text says what the drop does: *Insert Saturation: step-1.y → u, y → transfer_fn-1.u*. Let go, and the block is wired on both sides.

Set its **min** to `-6` and its **max** to `6`, and run again. Now the speed stops at 120 rad/s:

![[motor-open-loop.csv]]

*The speed of the motor in rad/s with 10 V, and with the battery that gives 6 V at most.*

A card that you drop near a free port is wired to that port in the same way.

## Move or remove a wire

| To | Do this |
| --- | --- |
| Move one end to another port | Drag the wire by that end, a little before the port, and drop it on the other port |
| Change its course | Click the wire and drag one of its segments |
| Remove it | Click it and press {kbd}`Delete`, or the **✕** on it |
| Take any change back | Press {kbd}`Ctrl Z` |

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| The wire doesn't join the port | The two ports carry different things. Hold the wire over the port and read why, for example *joins a step port to a signal port*. [[concepts/blocks-ports-and-values\|Blocks, ports and values]] says which kinds go together. |
| *joins a text port to a signal port* | The wire carries a text, and the input takes a number. Put a [[reference/blocks/base/to_number\|To Number]] between them. A flow with such a wire doesn't run until you do. |
| *Nothing matches* in the search | Try a shorter word, or look through the Block library. The block may belong to a toolkit that isn't installed: [[guides/run/install-toolkits\|Install a toolkit]]. |

## See also

- **Topics:** [[guides/write/select-and-arrange|Select and arrange blocks]], [[guides/write/use-variables|Use variables]]
- **Concepts:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[reference/blocks/signal/step|Step]], [[reference/blocks/continuous/transfer_fn|Transfer function]], [[reference/blocks/math/saturation|Saturation]], [[reference/blocks/board/scope|Scope]]
- **Reference:** [[reference/blocks/index|Blocks]], [[reference/shortcuts|Keyboard shortcuts]]
