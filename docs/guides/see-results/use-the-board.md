# Arrange the Board

The Board shows the instruments of a flow: its plots, numbers, gauges and lamps, and the switches and sliders you work during a run. Simplicial lines them up by itself. You can arrange them so that they read like the panel of a machine, with frames, headings and notes, and the flow keeps this layout in its file.

![A Board with a frame called Heater round a switch, a lamp and a number, a note below them, and a large curve beside them.](../../shots/simplicial-use-the-board-run-light.webp)

*The Board of this page's flow. You work the heater with the switch and watch the temperature.*

## Put instruments on the Board

These blocks have an instrument on the Board. It appears when you put the block on the flow, and it goes when you delete the block.

| Block | Its instrument |
| --- | --- |
| [[reference/blocks/board/scope\|Scope]] | A plot of many signals, to study |
| [[reference/blocks/board/graph\|Graph]] | A simple plot of one signal |
| [[reference/blocks/board/display\|Display]] | A number, a text or a small table |
| [[reference/blocks/board/lamp\|Lamp]] | A light that is on above a limit |
| [[reference/blocks/board/gauge\|Gauge]] | A needle on a dial |
| [[reference/blocks/board/level\|Level]] | A bar that fills |
| [[reference/blocks/board/switch\|Switch]], [[reference/blocks/board/choice\|Choice]] | A choice you make during a run |
| [[reference/blocks/board/slider\|Slider]], [[reference/blocks/board/knob\|Knob]] | A number you set during a run |
| [[reference/blocks/board/speaker\|Speaker]] | A signal as sound |
| [[reference/blocks/board/view3d\|3D view]] | The scene of the Station page |

The flow of this page heats a room by hand. A Switch turns the heater on, a Transfer function says how much warmer that makes the room, and a Constant adds the 10 °C it has without a heater:

![[guides/see-results/heater.psf]]

Press {kbd}`Ctrl R`, go to the Board ({kbd}`Alt 3`) and click the switch. The temperature rises from 10 °C towards 30 °C. After about nine seconds it passes 22 °C, and the lamp *too warm* lights. Switch the heater off, and the room cools down.

The keyboard can work the switch too. Write the name of a key, for example `h`, into the setting **key** of the Switch and run again: now {kbd}`H` turns the heater on and off, on every page of the window. The blocks [[reference/blocks/base/key|Key]] and [[reference/blocks/base/key_hold|Key Hold]] bring other keys into a flow.

## Set a number during a run

A Slider or a Knob puts a number into the flow that you set by hand, between its `from` and its `to`. Move it during a run: the run goes in real time and takes the new number at its next step. Every run starts at `initial`. After a run the control keeps the last number, until you give it another range or start.

A Gauge and a Level show a number that arrives: the Gauge with a needle on a dial, the Level as a bar. Both can stand beside the control that moves them.

> [!note] Picture: simplicial-use-the-board-controls
> **Shows:** a Slider, a Knob, a Gauge and a Level on the Board during a run
> **State:** the scratchpad with a Slider named `valve` (`from` 0, `to` 0.5, `initial` 0.2) wired to a Level (`from` 0, `to` 0.5) and a Gauge (`from` 0, `to` 0.5), and a Knob named `heading` (`from` -180, `to` 180) beside them; a run of 30 s going on
> **Labels:** 1 the Slider, 2 the Knob, 3 the Gauge, 4 the Level
> **Crop:** the Board panel
> **Alt:** A Board with a slider and a knob that set numbers, and a dial and a bar that show one.
> **Caption:** Set a number with a Slider (1) or a Knob (2), read one on a Gauge (3) or a Level (4).

When the flow runs on a board of electronics, the Board also has a [[guides/run/run-on-a-board#see-the-wiring|picture of its wiring]].

## Arrange the instruments

Press **Arrange** at the top right of the Board, or choose {menu}`View > Arrange the Board`. The cells of the Board appear, six in a row.

![The Board with a grid behind its instruments, a bar of things to add, and the key Done.](../../shots/simplicial-use-the-board-arrange-light.webp)

*While you arrange, each instrument shows its sizes.*

- To move an instrument, drag it to another cell, or click it and press the arrow keys.
- To change its size (1), choose **S** for one cell, **M** for two side by side, **L** for a square of four or **XL** for a square of nine.
- To give a plot any other size, drag its lower right corner (2).

Press **Done** (4) when you are finished. This flow comes with its Board arranged. To start from the automatic order instead, press **Reset layout**.

## Add frames, headings and notes

The bar over the cells (3) adds things that don't come from a block:

| Key | What it adds |
| --- | --- |
| **Section** | A frame with a title, to put round a group of instruments |
| **Label** | A text, as a heading or as a small note |
| **Rule —**, **Rule \|** | A line between two rows or two columns |
| **Console** | The messages of the run |

Double-click a text to change it. A name in braces stands for a value: the note *Keep the room below 22 °C. It has 21.0 °C now.* is written as

```text
Keep the room below 22 °C. It has {thermometer:.1f} °C now.
```

`{thermometer}` stands for what the instrument with this name shows, and `:.1f` rounds it to one decimal. While you type, the names you can use stand above the cells, and a click puts one into the text. A [[guides/write/use-variables|variable]] of the flow works in the same way.

To remove a frame or a text, click it and press {kbd}`Delete`.

## Spread the instruments over tabs

**+ Tab** gives the Board another page, for example one for the person who drives the machine and one for you. The names of the tabs stand at the top of the Board. Type a new name into the field in the bar.

To put an instrument on another tab, drag it. The bar then shows a target for each of the other tabs, such as *to Main*, where you drop it.

## Tips

- The layout belongs to the flow, so save it with {kbd}`Ctrl S`. A flow without a layout of its own takes the one of its station, if the station has one.
- In the view **Commander** the Board lies under the flow, and in **Lookout** it fills the window. {kbd}`Alt M` goes from one view to the next.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *The Board is narrower than its layout: widen it to arrange.* | The panel has no room for all the cells of a row. Fold the card **Variables** away, or choose the view **Lookout**. |
| A switch, a slider or a knob doesn't move | It works during a run only. |
| *… face isn't installed* | The instrument comes from a [[guides/run/install-toolkits\|toolkit]] that this computer doesn't have. Press **Install…**. |

## See also

- **Topics:** [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]], [[guides/see-results/watch-the-station|Watch the station]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[reference/blocks/board/index|All blocks of the Board]]
- **Reference:** [[reference/interface|Interface]]
