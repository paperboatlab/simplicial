---
help: ["simplicial.block.while"]
---

# While

Send a path round a loop while a condition holds.

![The While block](while-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `while`

## Description

The While block reads `cond` each time a path arrives. While the condition holds, which is above 0, the path leaves by `loop`. Otherwise it leaves by `done`. Wire the last block of the loop back to `in`.

The condition is read at that moment only. What it does while the path is in the loop makes no difference.

## Examples

### Wait until a tank is full

The level rises by 1 m each second. The path looks at it every 0.5 s and goes on once the level is no longer below 2.2 m.

![[reference/blocks/step/while-fill.psf]]

The path looks at 0 s, 0.5 s, 1 s, 1.5 s and 2 s, and goes round each time. At 2.5 s the level is 2.5 m, and the Console shows *full*.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | step | The path comes in here, at first and at the end of each lap. |
| `cond` | signal | The condition. It holds while it is above 0. Not connected, it doesn't hold. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `loop` | step | The path leaves here while the condition holds. |
| `done` | step | The path leaves here when it doesn't. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |
| Direct feedthrough | Yes |

## Tips

- Put a [[reference/blocks/step/wait|Wait]] into the loop. A loop without a block that takes time stops the run with *a path went round a loop at while without a block that takes time*.
- To act at the moment a condition changes, use a [[reference/blocks/step/when|When]].

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[tutorials/filling-sequence|Run a filling sequence]]
- **Blocks:** [[reference/blocks/step/repeat|Repeat]], [[reference/blocks/step/wait|Wait]], [[reference/blocks/base/if|If]], [[reference/blocks/step/when|When]]
