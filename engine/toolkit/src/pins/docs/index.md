# Pins blocks

Read the sensors on a board's pins and drive what is wired to them.

Each of these blocks is a pin of a board, or a part on its pins. Which boards there are comes from the packages you install. Pick the flow's board under **Runs on** in **Run settings**: the blocks then offer that board's pins.

Every block has a **stand-in**, a port named `sim`, so that a flow runs in a simulation without the board. A model wired to the stand-in takes the place of the part, and stays on the computer when the flow runs on the board.

## Blocks

### Inputs

- `analog_in`, `digital_in`, `encoder`, `distance`

### Outputs

- `digital_out`, `pwm_out`, `servo`

## Related information

- **Blocks:** [[toolkit:signal|Signal blocks]], [[toolkit:board|Board blocks]]
