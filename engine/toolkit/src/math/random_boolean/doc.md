Give 1 or 0 by chance.

## Description

The Random Boolean block draws a new value at each clock step: 1 with the probability `p`, else 0. The probability is a setting, or a signal when its port is connected.

With `seed` at 0 every run draws other values, and the results record the seed it took. With any other `seed` each run draws the same ones.

## Examples

### Lose one message in ten

A connection sends 100 messages a second and loses one in ten. A [[sum]] and a [[unit_delay]] count the lost ones.

![[random_boolean-lost.psf]]

After 10 s, 114 of 1001 messages are lost. With another `seed` the number is different, and close to 100 too.

![[random_boolean-lost.csv]]

## Inputs

- `p`: The probability of a 1, in place of the setting.

## Outputs

- `y`: 1 or 0.

## Parameters

- `p`: The probability of a 1, from 0 to 1. Beyond these it counts as the nearer one.
- `seed`: Where the random values start. `0` draws another start for each run.

## See also

- **Topics:** [[concepts/runs-and-results|Runs and results]]
- **Blocks:** [[random_number]], [[if]], [[not]]
