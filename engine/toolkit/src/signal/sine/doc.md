Make a smooth wave.

## Description

The Sine block gives

$$
y = y_0 + A \sin(2\pi f\,t + \varphi)
$$

where $A$ is `amplitude`, $f$ is `frequency`, $\varphi$ is `phase` and $y_0$ is `offset`. The wave swings by `amplitude` to both sides of `offset`, `frequency` times a second.

## Examples

### Lift a buoy

A buoy floats 2 m above the ground. A swell lifts it by 0.5 m and lowers it by as much, once in 4 s: `amplitude` is 0.5, `frequency` 0.25 and `offset` 2.

![[sine-swell.psf]]

The buoy is highest after 1 s, at 2.5 m, and lowest after 3 s, at 1.5 m:

![[sine-swell.csv]]

## Inputs

- `t`: A time that replaces the run's.

## Outputs

- `y`: The wave.

## Parameters

- `amplitude`: How far the wave swings to each side.
- `frequency`: How many times a second it swings, in Hz.
- `phase`: How far into the wave it starts, in radians. `1.5708` starts at the top.
- `offset`: The middle of the wave.

## Tips

- Send waves of several frequencies through a filter or a controller, and see how much of each comes out.

## See also

- **Blocks:** [[square]], [[pulse]], [[function]], [[fft]]
