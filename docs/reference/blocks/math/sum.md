---
help: ["simplicial.block.sum"]
---

# Sum

Add signals, or take them away.

![The Sum block](sum-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `sum`

## Description

The Sum block has one input for each sign in `signs`. It adds an input with a `+` and takes one with a `-` away. `+-` gives the first input minus the second: the error in a control loop.

Vectors of the same size are added element by element, and a number is added to each element.

## Examples

### Find the error of a control loop

A tank should have 10 m of water and has 8.5 m. `signs` is `+-`.

![[reference/blocks/math/sum-error.psf]]

The display shows 1.5: the level is 1.5 m too low.

## Ports

### Inputs

One input for each sign in `signs`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a`, `b` | signal | One signal for each sign. Not connected, it is 0. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The sum. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `signs` | text | `++` | A `+` or a `-` for each input, up to 26. Other characters don't count. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- For a formula with other operations, take one [[reference/blocks/signal/function|f(t)]] block.

## See also

- **Topics:** [[tutorials/closed-loop-control|Tune a motor controller]]
- **Blocks:** [[reference/blocks/math/gain|Gain]], [[reference/blocks/math/arithmetic|Arithmetic]], [[reference/blocks/continuous/pid|PID]], [[reference/blocks/list/aggregate|Aggregate]]
