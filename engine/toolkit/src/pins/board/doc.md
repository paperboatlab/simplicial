Show the flow's board on the Board, with the pins its blocks are on.

## Description

The Board picture block puts the board picked under **Runs on** in **Run settings** on the Board, as a drawing with each block's name at its pin: the wiring plan of the flow. Bars under it say how much of the board's room for a program and of its memory the program takes, and how much of a clock step, once it was built and has run. A click on a name or on a used pin shows that block on the Flow. It has no ports and needs no wire.

A board whose package draws no picture shows the bars alone.

## Examples

### See which wire goes where

1. Pick a board under **Runs on** in **Run settings**.
2. Add a [[pwm_out]] block and an [[analog_in]] block, and then a Board picture block.
3. Press {kbd}`Alt 3` for the Board.

The drawing shows each block's name at the pin it is on.

## See also

- **Topics:** [[guides/run/run-on-a-board#see-the-wiring|See the wiring]], [[guides/see-results/use-the-board|Arrange the Board]]
- **Blocks:** [[analog_in]], [[pwm_out]], [[digital_out]]
