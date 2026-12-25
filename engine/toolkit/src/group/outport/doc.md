Give a subsystem an output.

## Description

The Out block stands inside a subsystem or a story and makes one of its outputs, a port on the block outside. What is wired to `u` inside leaves by that port, whatever kind of value it is.

`name` is the name of the port outside. Without one, the ports are called Out 1, Out 2 and so on. They stand outside in the same order as their blocks inside, from top to bottom.

An Out of a story keeps its last value when the path has gone on.

## Examples

### Split a time into minutes and seconds

*Minutes and seconds* is a subsystem with one In and two Outs. Inside, a [[function]] with `floor(x / 60)` gives the minutes, and one with `x - 60 * floor(x / 60)` the seconds that are left.

![[outport-minutes.psf]]

For 135 s the displays show 2 and 15.

## Inputs

- `u`: The value to give out. Not connected, it is 0.

## Outputs

- `outer`: The port outside. The app doesn't draw it on the block inside.

## Parameters

- `name`: The name of the port outside.

## See also

- **Topics:** [[guides/write/group-blocks|Group blocks]], [[guides/write/save-a-subsystem|Reuse a subsystem]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[inport]]
