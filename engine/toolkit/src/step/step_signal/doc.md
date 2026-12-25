Set a signal to a value when a path passes.

## Description

The Step → Signal block leads from a path to the ordinary blocks. When a path passes, `y` goes to `value` and stays there, also after the path has gone on. Before the first path `y` is 0.

The path goes on at once. The other blocks see the new value one clock step later.

Each block has its own `y`. To switch something on and off again, add the outputs of two blocks with opposite values, for example 12 and −12.

## Examples

### Run a motor for two seconds

The path passes `on`, waits 2 s and passes `off`. The [[sum]] of the two is the motor's voltage: 12 V, then 12 − 12 = 0 V.

![[step_signal-motor.psf]]

![[step_signal-motor.csv]]

## Inputs

- `in`: The path comes in here.

## Outputs

- `next`: The path leaves here.
- `y`: 0 before the first path, then `value`.

## Parameters

- `value`: What `y` gives from the first path on.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[tutorials/filling-sequence|Run a filling sequence]]
- **Blocks:** [[signal_step]], [[wait]], [[sum]]
