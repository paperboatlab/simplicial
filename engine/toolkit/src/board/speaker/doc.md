Play a signal as sound.

## Description

The Speaker block plays vectors of samples, numbers from −1 to 1, one after the other. `rate` says how many samples make a second.

Press **Sound off: press for sound** on the instrument once, because a browser stays silent until you do. The run goes in real time. A replay is silent.

## Examples

### Play a tone of 440 Hz

The clock step is 0.01 s, so each vector has to last 0.01 s. That is 441 samples at 44 100 Hz. The [[range]] gives the times of the samples within a clock step, and the [[function]] the wave at these times:

$$
0.2\,\sin(2\pi \cdot 440\,(t + x))
$$

![[speaker-tone.psf]]

In each clock step the speaker gets the next 0.01 s of the tone, and each vector goes on where the last one ends.

## Inputs

- `in`: The samples, as a vector. What goes beyond −1 or 1 is cut off.

## Parameters

- `rate`: Samples in a second.
- `volume`: Loudness. Each sample is multiplied by it, so 0 is silent.

## Tips

- Make each vector as long as the clock step: `rate` times the clock step gives the number of samples. With fewer the sound has gaps, with more the pieces run into each other.

## See also

- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]], [[reference/station-files|Station files]]
- **Blocks:** [[range]], [[function]], [[sine]], [[fft]]
