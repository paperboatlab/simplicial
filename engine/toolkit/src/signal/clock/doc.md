Give the time of the run.

## Description

The Clock block gives the time since the run started, in seconds.

On a board that runs for days, this time gets coarse: after a day it moves in steps of 8 ms, after a month in steps of 0.25 s.

An [[function]] has this time as `t`, so a formula needs no Clock. Use one where a block without a time of its own has to know it.

## Examples

### Tell that 3 s are over

A [[compare]] with `op` at `>=` tests the time against a limit.

![[clock-timer.psf]]

The output is 0 for the first 3 s and 1 from then on:

![[clock-timer.csv]]

## Inputs

- `t`: A time that replaces the run's. The block then passes it on.

## Outputs

- `t`: The time, in seconds.

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[ramp]], [[interval]], [[timeout]], [[now]]
