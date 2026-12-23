Give a number you set.

## Description

The Number block puts one number on a wire. Use it for a setpoint, a limit, or any other value that a port needs.

`value` takes a number, the name of a variable or a formula such as `kp / 5`. With a tunable variable the number follows while the flow runs.

## Examples

### Turn a motor at a fixed voltage

A motor turns at 2 rad/s for each volt, and the Number gives it 6 V.

![[constant-motor.psf]]

The Display shows 12 rad/s.

## Outputs

- `y`: The number.

## Parameters

- `value`: A number, a variable's name or a formula.

## Block characteristics

- Sample time: Constant

## See also

- **Topics:** [[guides/write/use-variables|Use variables]]
- **Blocks:** [[variable]], [[boolean]], [[text]], [[matrix_constant]]
