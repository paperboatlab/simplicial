---
help: ["simplicial.block.deadband"]
---

# Deadband

Ignore a signal while it is close to 0.

![The Deadband block](deadband-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `deadband`

## Description

The Deadband block gives 0 while its input is no larger than `width`, in either direction. Beyond that, it gives how far the input is outside the band:

$$
y = \begin{cases} u - w & u > w \\ 0 & -w \le u \le w \\ u + w & u < -w \end{cases}
$$

where $w$ is `width`. The output starts from 0 at the edge of the band, so it doesn't jump. It stays smaller than the input by `width`.

## Examples

### Hold a robot still when the joystick is let go

A joystick rarely comes back to exactly 0, and the robot would creep. Here the stick moves from one end to the other and back, and a `width` of 0.2 keeps the robot still around the middle.

![[reference/blocks/math/deadband-joystick.psf]]

At its ends the stick gives 1 and −1, the command 0.8 and −0.8:

![[reference/blocks/math/deadband-joystick.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The signal. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | How far the signal is outside the band, with its sign. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `width` | number, `0` or more | `0.1` | Half the width of the band, in the unit of `u`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- To get the full range back, multiply by 1 / (1 − `width`) with a [[reference/blocks/math/gain|Gain]], here 1.25.

## See also

- **Blocks:** [[reference/blocks/math/threshold|Threshold]], [[reference/blocks/math/saturation|Saturation]], [[reference/blocks/discrete/relay|Relay]], [[reference/blocks/math/absolute|Absolute]]
