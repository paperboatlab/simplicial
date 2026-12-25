Give a random number between two limits.

## Description

The Random Number block draws a new number at each clock step. Every number between `min` and `max` is equally likely. Each limit is a setting, or a signal when its port is connected. Limits in the wrong order are swapped.

With `integer` on it draws whole numbers, and `min` and `max` are among them: 1 to 6 is a die. Where there is no whole number between the limits, as from 0.2 to 0.8, the run stops with an error.

With `seed` at 0 every run draws other numbers, and the results record the seed it took. With any other `seed` each run draws the same ones.

## Examples

### Add noise to a measurement

A room has 20 °C, and a sensor is wrong by up to 0.5 °C, each time by another amount.

![[random_number-noise.psf]]

The measured temperature stays between 19.5 °C and 20.5 °C:

![[random_number-noise.csv]]

## Inputs

- `min`: The lower limit, in place of the setting.
- `max`: The upper limit, in place of the setting.

## Outputs

- `y`: The number.

## Parameters

- `min`: The lower limit.
- `max`: The upper limit. Equal to `min`, the block always gives that number.
- `integer`: Whether it draws whole numbers only.
- `seed`: Where the random numbers start. `0` draws another start for each run.

## Tips

- Two blocks with the same `seed` give the same numbers. Give each its own when they have to be independent.

## See also

- **Topics:** [[concepts/runs-and-results|Runs and results]]
- **Blocks:** [[random_boolean]], [[distribution]], [[zoh]], [[sum]]
