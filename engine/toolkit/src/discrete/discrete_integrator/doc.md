Add up samples over time.

## Description

The Discrete integrator block does in samples what an [[integrator]] does all the time: it turns a speed into a distance, or a flow into an amount. At each sample it adds its input times the time between two samples, $T$.

`method` says which input counts for the time between two samples:

| `method` | Input | Added at sample $k$ |
| --- | --- | --- |
| `forward` | At the start | $T\,u_{k-1}$ |
| `backward` | At the end | $T\,u_k$ |
| `trapezoid` | The mean of both | $T\,(u_{k-1} + u_k)/2$ |

With `lower` below `upper` the sum stays between these two. While `reset` is above 0.5, the output is `initial`, and the sum starts from there again.

## Examples

### Get a distance from a speed

A car gets faster by 2 m/s each second. The block takes its speed every 0.5 s and gives the distance.

![[discrete_integrator-distance.psf]]

![[discrete_integrator-distance.csv]]

After 3 s the car has gone 9 m. The three methods give:

| `method` | Distance after 3 s |
| --- | --- |
| `forward` | 7.5 m |
| `backward` | 10.5 m |
| `trapezoid` | 9 m |

With a shorter `sample_time` they come closer to each other.

## Inputs

- `u`: The number to add up, for each second.
- `reset`: Above 0.5, the sum goes back to `initial`.

## Outputs

- `y`: The sum.

## Parameters

- `method`: Which input counts between two samples.
- `sample_time` (`0` or more): Time between two samples. `0` is every clock step.
- `lower`: Lowest sum, used when it is below `upper`.
- `upper`: Highest sum. Equal to `lower`, the sum isn't limited.
- `initial`: The sum at the start and after a reset.
- `sample_offset` (`0` or more): Time of the first sample. Until then the output is 0.

## Tips

- In a feedback loop put a [[unit_delay]] behind this block, with `forward` too. Without it the run stops with an error about an *algebraic loop*. A loop through a motor or another [[transfer_fn]] doesn't need one.

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[integrator]], [[unit_delay]], [[zoh]], [[pid]]
