---
help: ["simplicial.block.saturation"]
---

# Saturation

Keep a signal between a minimum and a maximum.

![The Saturation block](saturation-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `saturation`

## Description

The Saturation block passes its input on while it lies between `min` and `max`. Below `min` it gives `min`, above `max` it gives `max`. An amplifier or a valve does the same: it has a largest value, whatever you ask for.

The solver ends a step where the input reaches a limit, so the corner is computed exactly.

## Examples

### Limit the voltage of an amplifier

A controller asks for a voltage that swings by 20 V. The amplifier gives 12 V at most, in both directions.

![[reference/blocks/math/saturation-voltage.psf]]

The voltage follows the wish up to 12 V and stays there until the wish is smaller again:

![[reference/blocks/math/saturation-voltage.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The signal. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | `u`, or the limit it has passed. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `min` | number | `-1` | Lowest output. |
| `max` | number | `1` | Highest output. Below `min`, the output is always `max`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- A [[reference/blocks/continuous/pid|PID]] has limits of its own, `u_min` and `u_max`. Use those for its output, so that its integral part knows about them.

## See also

- **Blocks:** [[reference/blocks/math/clamp|Clamp]], [[reference/blocks/math/deadband|Deadband]], [[reference/blocks/continuous/pid|PID]], [[reference/blocks/math/threshold|Threshold]]
