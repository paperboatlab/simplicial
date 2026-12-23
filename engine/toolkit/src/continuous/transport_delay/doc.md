Hold a signal back for a fixed time.

## Description

The Transport delay block gives its input as it was `delay` seconds ago:

$$
y(t) = u(t - \text{delay})
$$

Until that much time has passed, it gives `initial`. It stands for anything that takes time to arrive: water in a long pipe, parts on a belt, a measurement sent over a network.

The block keeps the input of each clock step and draws straight lines between them. A delay shorter than the clock step, other than `0`, acts as one clock step.

## Examples

### Control a motor over a slow network

A controller turns a motor to 10 rad, and the measured angle reaches it 0.2 s late.

![[transport_delay-loop.psf]]

The target goes to 10 rad at 0.5 s. The controller pushes for too long, because it sees the angle as it was, and the motor swings to 13.9 rad.

![[transport_delay-loop.csv]]

The longer the delay, the further it swings:

| `delay` | Highest angle |
| --- | --- |
| 0 s | 11.7 rad |
| 0.1 s | 12.6 rad |
| 0.2 s | 13.9 rad |
| 0.4 s | 17.1 rad |

## Inputs

- `u`: The signal.

## Outputs

- `y`: The signal, `delay` seconds later.

## Parameters

- `delay` (`0` or more): How long the signal takes. `0` passes it on at once.
- `initial`: Output until the first input arrives.

## Block characteristics

- Direct feedthrough: only with a `delay` of `0`
- States: The inputs of the last `delay` seconds

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[unit_delay]], [[zoh]], [[pid]], [[transfer_fn]]
