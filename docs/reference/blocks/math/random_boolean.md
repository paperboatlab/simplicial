---
help: ["simplicial.block.random-boolean"]
---

# Random Boolean

Give 1 or 0 by chance.

![The Random Boolean block](random_boolean-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `random_boolean`

## Description

The Random Boolean block draws a new value at each clock step: 1 with the probability `p`, else 0. The probability is a setting, or a signal when its port is connected.

With `seed` at 0 every run draws other values, and the results record the seed it took. With any other `seed` each run draws the same ones.

## Examples

### Lose one message in ten

A connection sends 100 messages a second and loses one in ten. A [[reference/blocks/math/sum|Sum]] and a [[reference/blocks/discrete/unit_delay|Unit delay]] count the lost ones.

![[reference/blocks/math/random_boolean-lost.psf]]

After 10 s, 114 of 1001 messages are lost. With another `seed` the number is different, and close to 100 too.

![[reference/blocks/math/random_boolean-lost.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `p` | signal | The probability of a 1, in place of the setting. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | 1 or 0. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `p` | number | `0.5` | The probability of a 1, from 0 to 1. Beyond these it counts as the nearer one. |
| `seed` | number | `0` | Where the random values start. `0` draws another start for each run. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[concepts/runs-and-results|Runs and results]]
- **Blocks:** [[reference/blocks/math/random_number|Random Number]], [[reference/blocks/base/if|If]], [[reference/blocks/base/not|Not]]
