Split a vector into numbers.

## Description

The Demux block takes a vector apart. It has one output for each name in `names`: the first name gets the first element, the second name the second one, and so on.

The names are your own. They don't have to be those of the [[mux]] or the model that made the vector, but there must be as many names as elements.

## Examples

### Take the speed and the angle out of a model

The State space block gives the states of a motor as one vector: its speed and its angle. The Demux gives each its own wire.

![[demux-states.psf]]

The motor gets 12 V at 0.5 s:

| Time (s) | 0.5 | 1 | 2 | 4 |
| --- | --- | --- | --- | --- |
| Speed (rad/s) | 0 | 15.2 | 22.8 | 24.0 |
| Angle (rad) | 0 | 4.4 | 24.6 | 72.0 |

## Inputs

- `u`: The vector. Its length must be the number of names.

## Outputs

- `a`, `b`: One element each.

## Parameters

- `names`: Up to 64 names, with spaces or commas between them: letters, digits and `_`. `u` is taken.
- `units`: A unit for each name, in the same order, such as `rad/s rad`. `-` is none.

## See also

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[mux]], [[state_space]], [[item]]
