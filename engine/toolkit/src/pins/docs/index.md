# Pins blocks

Read the sensors on a board's pins and drive what is wired to them.

Each block under Inputs and Outputs is a pin of a board, or a part on its pins. The boards come from the packages that you install. Pick the flow's board under **Runs on** in **Run settings**: the blocks then offer that board's pins.

Each of them has a **stand-in**, a port named `sim`, so that a flow runs in a simulation without the board. A model wired to the stand-in takes the place of the part, and stays on the computer when the flow runs on the board. A station with a board in it has its pins on its own block, and the flow is wired straight to them: these blocks are for a flow without it, and for the pins that it doesn't have.

## Blocks

### Inputs

- `analog_in`, `digital_in`, `encoder`, `distance_sensor`

### Outputs

- `digital_out`, `pwm_out`, `servo`

### The board

- `board`

## Related information

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[toolkit:signal|Signal blocks]], [[toolkit:board|Board blocks]]
