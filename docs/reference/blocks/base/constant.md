---
help: ["simplicial.block.constant"]
---

# Number

Give a number you set.

![The Number block](constant-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `constant`

## Description

The Number block puts one number on a wire. Use it for a setpoint, a limit, or any other value that a port needs.

`value` takes a number, the name of a variable or a formula such as `kp / 5`. With a tunable variable the number follows while the flow runs.

## Examples

### Turn a motor at a fixed voltage

A motor turns at 2 rad/s for each volt, and the Number gives it 6 V.

![[reference/blocks/base/constant-motor.psf]]

The Display shows 12 rad/s.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The number. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `value` | number | `1` | A number, a variable's name or a formula. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Sample time | Constant |

## See also

- **Topics:** [[guides/write/use-variables|Use variables]]
- **Blocks:** [[reference/blocks/base/variable|Variable]], [[reference/blocks/base/boolean|Boolean]], [[reference/blocks/base/text|Text]], [[reference/blocks/math/matrix_constant|Matrix]]
