Give the time of the run, in milliseconds.

## Description

The Now block gives the run's clock: 0 at the start of the run, 1000 after one second. It is the time of the simulation, so it runs ahead when a run goes faster than real time.

For the time in seconds, use [[clock]].

## Examples

### Start something after two seconds

![[now-start.psf]]

The output is 0 for the first 2 s and 1 from then on. Now gives these values on the way:

| Time (s) | 0 | 0.5 | 1 | 2.5 |
| --- | --- | --- | --- | --- |
| `y` | 0 | 500 | 1000 | 2500 |

## Outputs

- `y`: The run's time, in milliseconds.

## See also

- **Blocks:** [[clock]], [[timeout]], [[step]], [[compare]]
