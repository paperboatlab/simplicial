Give a subsystem an input.

## Description

The In block stands inside a subsystem or a story and makes one of its inputs, a port on the block outside. What is wired to that port comes out of `y` inside, whatever kind of value it is.

`name` is the name of the port outside. Without one, the ports are called In 1, In 2 and so on. They stand outside in the same order as their blocks inside, from top to bottom.

## Examples

### Make a block for the mean of two numbers

*Mean of two* is a subsystem. Inside, the Ins `a` and `b` go to a [[sum]], its result to a [[gain]] of 0.5, and that to the [[outport]] `mean`.

![[inport-mean.psf]]

With 20 and 24 at its ports, the display shows 22.

## Inputs

- `outer`: The port outside. The app doesn't draw it on the block inside.

## Outputs

- `y`: The value from outside. When nothing is wired there, it is 0.

## Parameters

- `name`: The name of the port outside.

## Tips

- A subsystem doesn't change the computation: the run is the same as without it.

## See also

- **Topics:** [[guides/write/group-blocks|Group blocks]], [[guides/write/save-a-subsystem|Reuse a subsystem]]
- **Blocks:** [[outport]]
