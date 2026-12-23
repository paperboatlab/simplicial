Join numbers into one vector.

## Description

The Mux block puts several numbers on one wire, as a vector. It has one input for each name in `names`, and the vector's elements keep the names and their order.

Many blocks work on a vector element by element. One [[gain]] or one [[transfer_fn]] then serves all the signals in it, and a [[demux]] takes them apart again.

`units` gives each element a unit. A wire to a block that expects another unit is refused, so a position can't end up where a speed belongs.

## Examples

### Drive two motors with one block

Two motors are alike: 2 rad/s for each volt, with a time constant of 0.5 s. Their voltages go through one Transfer function as a vector.

![[mux-motors.psf]]

The left motor gets 12 V at 0.5 s, the right one 6 V at 1 s:

| Time (s) | 0.5 | 1 | 2 | 4 |
| --- | --- | --- | --- | --- |
| Left (rad/s) | 0 | 15.2 | 22.8 | 24.0 |
| Right (rad/s) | 0 | 0 | 10.4 | 12.0 |

## Inputs

- `a`, `b`: One number each. Not connected, it is 0.

## Outputs

- `y`: The vector, with one element for each name.

## Parameters

- `names`: Up to 64 names, with spaces or commas between them: letters, digits and `_`. `y` is taken.
- `units`: A unit for each name, in the same order, such as `m m/s`. `-` is none.

## See also

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[demux]], [[state_space]], [[scope]]
