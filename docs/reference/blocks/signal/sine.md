---
help: ["simplicial.block.sine"]
---

# Sine

Make a smooth wave.

![The Sine block](sine-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `sine`

## Description

The Sine block gives

$$
y = y_0 + A \sin(2\pi f\,t + \varphi)
$$

where $A$ is `amplitude`, $f$ is `frequency`, $\varphi$ is `phase` and $y_0$ is `offset`. The wave swings by `amplitude` to both sides of `offset`, `frequency` times a second.

## Examples

### Lift a buoy

A buoy floats 2 m above the ground. A swell lifts it by 0.5 m and lowers it by as much, once in 4 s: `amplitude` is 0.5, `frequency` 0.25 and `offset` 2.

![[reference/blocks/signal/sine-swell.psf]]

The buoy is highest after 1 s, at 2.5 m, and lowest after 3 s, at 1.5 m:

![[reference/blocks/signal/sine-swell.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal | A time that replaces the run's. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The wave. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `amplitude` | number | `1` |  | How far the wave swings to each side. |
| `frequency` | number | `1` | Hz | How many times a second it swings. |
| `phase` | number | `0` | rad | How far into the wave it starts, in radians. `1.5708` starts at the top. |
| `offset` | number | `0` |  | The middle of the wave. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- Send waves of several frequencies through a filter or a controller, and see how much of each comes out.

## See also

- **Blocks:** [[reference/blocks/signal/square|Square]], [[reference/blocks/signal/pulse|Pulse]], [[reference/blocks/signal/function|f(t)]], [[reference/blocks/signal/fft|FFT]]
