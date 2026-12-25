Tell when a signal is above a level.

## Description

The Threshold block gives 1 while its input is above `level`, and 0 at the level and below it.

A noisy signal near the level makes the output jump back and forth. A [[relay]] avoids that, with one level to switch on and a lower one to switch off.

## Examples

### Switch a fan on

The temperature in a cabinet swings between 23 °C and 33 °C, once in 10 s. A fan runs above 30 °C.

![[threshold-fan.psf]]

The fan runs from 0.7 s to 4.3 s:

![[threshold-fan.csv]]

## Inputs

- `u`: The signal.

## Outputs

- `y`: 1 above the level, else 0.

## Parameters

- `level`: The level, in the unit of `u`.

## See also

- **Blocks:** [[relay]], [[compare]], [[signal_switch]], [[in_range]]
