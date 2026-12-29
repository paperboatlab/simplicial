---
help: ["simplicial.block.clock"]
---

# Clock

Give the time of the run.

![The Clock block](clock-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `clock`

## Description

The Clock block gives the time since the run started, in seconds.

On a board that runs for days, this time gets coarse: after a day it moves in steps of 8 ms, after a month in steps of 0.25 s.

An [[reference/blocks/signal/function|f(t)]] has this time as `t`, so a formula needs no Clock. Use one where a block without a time of its own has to know it.

## Examples

### Tell that 3 s are over

A [[reference/blocks/base/compare|Compare]] with `op` at `>=` tests the time against a limit.

![[reference/blocks/signal/clock-timer.psf]]

The output is 0 for the first 3 s and 1 from then on:

![[reference/blocks/signal/clock-timer.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal | A time that replaces the run's. The block then passes it on. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal | The time, in seconds. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/signal/ramp|Ramp]], [[reference/blocks/base/interval|Interval]], [[reference/blocks/base/timeout|Timeout]], [[reference/blocks/base/now|Now]]
