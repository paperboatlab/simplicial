---
help: ["simplicial.block.now"]
---

# Now

Give the time of the run, in milliseconds.

![The Now block](now-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `now`

## Description

The Now block gives the run's clock: 0 at the start of the run, 1000 after one second. It is the time of the simulation, so it runs ahead when a run goes faster than real time.

For the time in seconds, use [[reference/blocks/signal/clock|Clock]].

## Examples

### Start something after two seconds

![[reference/blocks/base/now-start.psf]]

The output is 0 for the first 2 s and 1 from then on. Now gives these values on the way:

| Time (s) | 0 | 0.5 | 1 | 2.5 |
| --- | --- | --- | --- | --- |
| `y` | 0 | 500 | 1000 | 2500 |

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The run's time, in milliseconds. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Blocks:** [[reference/blocks/signal/clock|Clock]], [[reference/blocks/base/timeout|Timeout]], [[reference/blocks/signal/step|Step]], [[reference/blocks/base/compare|Compare]]
