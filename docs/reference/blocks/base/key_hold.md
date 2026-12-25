---
help: ["simplicial.block.key-hold"]
---

# Key Hold

Tell for how long a key has been held down.

![The Key Hold block](key_hold-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `key_hold`

## Description

The Key Hold block gives two things while its key is down: 1 at `held`, and the seconds since it was pressed at `duration`. Both are 0 while the key is up. A flow with this block runs in real time.

The page of the [[reference/blocks/base/key|Key]] block lists the names of the keys, and says when a key reaches the run.

## Examples

### Open a gate after holding a key for a second

`gate` is a [[reference/blocks/base/compare|Compare]] block that gives 1 once `duration` has reached 1 s. The run lasts 5 s. Press {kbd}`Space` for half a second, let go, and at about 2 s hold it for two seconds.

![[reference/blocks/base/key_hold-gate.psf]]

The short press does nothing. The second time the gate opens after 1 s, and closes when you let go:

![[reference/blocks/base/key_hold-gate.csv]]

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `held` | signal | 1 while the key is down, else 0. |
| `duration` | signal | The seconds since it was pressed, 0 while it is up. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `key` | a key | `Space` | The name of the key. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]], [[guides/see-results/use-the-board|Arrange the Board]]
- **Blocks:** [[reference/blocks/base/key|Key]], [[reference/blocks/board/switch|Switch]], [[reference/blocks/base/timeout|Timeout]]
