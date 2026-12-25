Send a path round a loop while a condition holds.

## Description

The While block reads `cond` each time a path arrives. While the condition holds, which is above 0, the path leaves by `loop`. Otherwise it leaves by `done`. Wire the last block of the loop back to `in`.

The condition is read at that moment only. What it does while the path is in the loop makes no difference.

## Examples

### Wait until a tank is full

The level rises by 1 m each second. The path looks at it every 0.5 s and goes on once the level is no longer below 2.2 m.

![[while-fill.psf]]

The path looks at 0 s, 0.5 s, 1 s, 1.5 s and 2 s, and goes round each time. At 2.5 s the level is 2.5 m, and the Console shows *full*.

## Inputs

- `in`: The path comes in here, at first and at the end of each lap.
- `cond`: The condition. It holds while it is above 0. Not connected, it doesn't hold.

## Outputs

- `loop`: The path leaves here while the condition holds.
- `done`: The path leaves here when it doesn't.

## Tips

- Put a [[wait]] into the loop. A loop without a block that takes time stops the run with *a path went round a loop at while without a block that takes time*.
- To act at the moment a condition changes, use a [[when]].

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[tutorials/filling-sequence|Run a filling sequence]]
- **Blocks:** [[repeat]], [[wait]], [[if]], [[when]]
