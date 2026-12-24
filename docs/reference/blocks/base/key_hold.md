# Key Hold

Tell for how long a key has been held down.

![The Key Hold block](key_hold-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `key_hold`

## Description

> [!warning] Known fault
> The block stays at 0 in Simplicial: the window doesn't pass the keys on to the run. Use a [[reference/blocks/board/switch|Switch]] with `mode` at `momentary` instead, and an [[reference/blocks/continuous/integrator|Integrator]] to measure how long it is held.

The Key Hold block is meant to give two things while its key is down: 1 at `held`, and the seconds since it was pressed at `duration`. Both are 0 while the key is up. A flow with this block runs in real time.

## Examples

The page of the [[reference/blocks/board/switch|Switch]] shows a flow that you work by hand while it runs.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `held` | signal | 1 while the key is down, else 0. |
| `duration` | signal | The seconds since it was pressed, 0 while it is up. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `key` | a key | `Space` | The name of the key, for example `Space`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[reference/blocks/board/switch|Switch]], [[reference/blocks/base/key|Key]], [[reference/blocks/continuous/integrator|Integrator]]
