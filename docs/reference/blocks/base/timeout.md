---
help: ["simplicial.block.timeout"]
---

# Timeout

Tell when a time has passed.

![The Timeout block](timeout-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `timeout`

## Description

The Timeout block gives 0 at first, and 1 once `delay` milliseconds have passed. It then stays at 1.

While `reset` is above 0 the time starts again. A signal that keeps resetting the block keeps it at 0, so it also tells when something has gone quiet, or has lasted too long.

## Examples

### Warn when a pump runs for too long

`reset` is held while the pump rests, so the time counts only while it runs. The alarm comes after 2 s.

![[reference/blocks/base/timeout-pump.psf]]

The pump runs from 1 s to 2 s, which is short enough, and again from 3 s on. The alarm comes at 5 s:

![[reference/blocks/base/timeout-pump.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `reset` | signal | Starts the time again while it is above 0. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | 1 once the time has passed, else 0. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `delay` | number, `0` or more | `1000` | ms | The time that has to pass. With `0` the output is 1 from the start. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/base/interval|Interval]], [[reference/blocks/base/now|Now]], [[reference/blocks/step/wait|Wait]], [[reference/blocks/board/lamp|Lamp]]
