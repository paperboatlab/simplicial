Read the angle and the speed of a shaft.

## Description

The Encoder block counts the pulses of a quadrature encoder on two pins and gives the shaft's angle since the start and its speed. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

## Examples

### Watch a motor's speed

1. Add an Encoder block, set `a` and `b` to the encoder's two pins and `pulses` to its pulses for one turn.
2. Wire `speed` into a [[graph]].
3. Press {kbd}`Ctrl R` and turn the shaft.

## Inputs

- `sim`: In a simulation, the shaft's speed, in rad/s.

## Outputs

- `angle`: How far the shaft has turned, in rad.
- `speed`: How fast it turns, in rad/s.

## Parameters

- `a`: The encoder's first pin, one that can interrupt.
- `b`: Its second pin, any other digital pin.
- `pulses` (from `1` to `65535`): Pulses for one turn of the shaft.

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[pwm_out]], [[pid]]
