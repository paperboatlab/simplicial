Hold any value back for a fixed time.

## Description

> [!warning] Known fault
> The block gives 0 all the time, whatever goes in. Use [[transport_delay]] to hold a number back.

The Delay block is meant to give its input as it was `delay` milliseconds ago. Where [[transport_delay]] takes numbers in signal flows, Delay takes a value of any kind, such as a text or an image, in every flow.

## Examples

The page of [[transport_delay]] shows [[transport_delay#control-a-motor-over-a-slow-network|a controller that sees its measurement late]].

## Inputs

- `in`: The value, of any kind.

## Outputs

- `y`: The value, `delay` milliseconds later. Until then 0.

## Parameters

- `delay` (`0` or more): How long the value is held back, in milliseconds.

## See also

- **Blocks:** [[transport_delay]], [[unit_delay]], [[timeout]]
