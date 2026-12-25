Find the frequencies in a signal.

## Description

The FFT block keeps the last `size` samples of its input and splits them into waves. `magnitude` holds the amplitude of each wave, and `peak_hz` the frequency of the strongest one. Until it has `size` samples, both are 0.

The value around which the signal swings, its mean, is no wave. It stands in `magnitude` at 0 Hz, and `peak_hz` leaves it out. For a signal that doesn't change, `peak_hz` is 0.

The block takes one sample at each clock step. With $r$ samples a second, it tells frequencies from 0 to $r/2$ apart in steps of $r / N$, where $N$ is `size`. More samples tell them apart more finely, and take longer to collect.

A signal that swings faster than $r/2$ shows up at a frequency that is too low. Use a shorter clock step for it, or take the fast part out first with a [[transfer_fn]].

## Examples

### Find how fast a machine shakes

A machine shakes 12 times a second, and noise covers it. The run takes 100 samples a second.

![[fft-vibration.psf]]

After 2.56 s the block has its 256 samples, and the display shows 12.1, in Hz. That is the step closest to 12 Hz: they are 0.39 Hz apart.

With another `size`, a wave of 12 Hz without noise gives:

| `size` | Time to collect (s) | Steps (Hz) | `peak_hz` |
| --- | --- | --- | --- |
| `64` | 0.64 | 1.56 | 12.5 |
| `256` | 2.56 | 0.39 | 12.1 |
| `1024` | 10.24 | 0.10 | 12.01 |

## Inputs

- `u`: The signal.

## Outputs

- `magnitude`: The amplitudes, from 0 Hz up: half as many numbers as `size`.
- `peak_hz`: The frequency of the strongest wave, in Hz.

## Parameters

- `size`: How many samples it works with.
- `window`: How it fades the ends of the samples, so that a wave between two steps spreads less.
- `rate` (`0` or more): Samples in a second. `0` takes the clock's, 1 divided by the clock step.

## Tips

- The amplitude of a wave between two steps reads too low: by up to 36 %, or by up to 15 % with `window` at `hann`.

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[sine]], [[scope]], [[transfer_fn]], [[aggregate]]
