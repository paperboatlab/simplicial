Start a path once, when the run begins.

## Description

The Start block sends one path into the step flow at the beginning of the run. The path leaves by `next` and goes from block to block until no wire leads on.

A flow can have several Start blocks. Their paths run side by side, and each keeps its own time.

The run ends when all paths have ended, unless a [[when]] or a [[signal_step]] can still start one.

## Examples

### Do two things at the same time

The oven needs 3 s to heat up, the dough 2 s to knead. Each has a path of its own.

![[start-two.psf]]

| Time | Console |
|---|---|
| 2 s | *dough ready* |
| 3 s | *oven hot* |

The run ends at 3 s, when the second path has ended.

## Outputs

- `next`: The path leaves here.

## Tips

- An output leads a path to one block. With a second wire from `next` the run stops with *step output start.next has two wires; it can lead to one block*. Use a second Start for a second path.
- A step flow without a block that starts a path stops with *a Step flow needs a Start or When block*.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[when]], [[signal_step]], [[join]], [[stop]]
