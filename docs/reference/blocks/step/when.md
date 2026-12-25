---
help: ["simplicial.block.when"]
---

# When

Start a path each time a condition begins to hold, or ends.

![The When block](when-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `when`

## Description

The When block watches `cond`, which holds while it is above 0. Each time the condition begins to hold, a path starts and leaves by `next`. With `on` at `fall` the path starts when the condition stops holding.

A condition that holds at the beginning of the run counts as a rise, so a path starts at once.

The path runs beside the other paths of the flow. When the condition comes again while this path is still on its way, `running` decides: with `keep` the path goes on and no second one starts, with `restart` it is given up and a new one starts.

## Examples

### Warn each time it gets too hot

The temperature swings between 23 °C and 33 °C, once every 4 s. The condition is that it is over 30 °C.

![[reference/blocks/step/when-hot.psf]]

The Console shows *too hot* at 0.27 s, 4.27 s and 8.27 s: once for each time the temperature passes 30 °C, however long it stays above.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `cond` | signal | The condition. It holds while it is above 0. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `next` | step | The path leaves here. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `on` | `rise`, `fall` | `rise` | `rise` starts a path when the condition begins to hold, `fall` when it stops. |
| `running` | `keep`, `restart` | `keep` | What happens to a path that is still on its way: `keep` or `restart`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |
| Direct feedthrough | Yes |

## Tips

- A flow with a When keeps running until its duration is over or a [[reference/blocks/step/stop|Stop]] ends it.
- For one signal that goes from 0 to 1, a [[reference/blocks/step/signal_step|Signal → Step]] does the same.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/step/start|Start]], [[reference/blocks/step/signal_step|Signal → Step]], [[reference/blocks/math/threshold|Threshold]], [[reference/blocks/base/compare|Compare]], [[reference/blocks/step/stop|Stop]]
