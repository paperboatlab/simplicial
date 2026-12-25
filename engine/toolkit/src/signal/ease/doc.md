Make a movement start and end gently.

## Description

The Ease block takes a progress from 0 to 1 and gives another one, also from 0 to 1, that starts or ends more slowly. Below 0 the progress counts as 0, above 1 as 1.

| `shape` | Start and end | Output |
| --- | --- | --- |
| `in-out` | Gentle start, gentle end | $3t^2 - 2t^3$ |
| `in` | Gentle start | $t^2$ |
| `out` | Gentle end | $1 - (1 - t)^2$ |
| `linear` | Steady | $t$ |

A station's own steps, such as the movement of a robot, can have an output `progress` and an input `curve`. Wire one through this block into the other, and the movement starts and ends gently.

## Examples

### Open a gripper smoothly

A gripper opens by 80 mm in 2 s. A [[ramp]] gives the progress, and a [[gain]] turns it into millimetres.

![[ease-gripper.psf]]

With `in-out` the gripper starts and stops gently, and is halfway after 1 s. With `in` it has opened by 20 mm then, with `out` by 60 mm:

![[ease-gripper.csv]]

## Inputs

- `t`: The progress, from 0 to 1. Not connected, it is the run's time.

## Outputs

- `y`: The progress with the new shape.

## Parameters

- `shape`: Where the movement is gentle.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[ramp]], [[lerp]], [[map_range]]
