Play a signal as sound.

## Description

> [!warning] Known fault
> The app gets the sound of every fourth clock step only, so vectors that last one clock step are played with gaps. Let each vector last four clock steps, as in the example.

The Speaker block plays vectors of samples, numbers from −1 to 1, one after the other. `rate` says how many samples make a second.

Press **Sound off: press for sound** on the instrument once, because a browser stays silent until you do. The run goes in real time. A replay is silent.

## Examples

### Play a tone of 440 Hz

The clock step is 0.01 s, so each vector lasts 0.04 s. That is 1764 samples at 44 100 Hz. The [[range]] gives the times of the samples, from 0 to 0.04 s, and the [[function]] the wave at these times:

$$
0.2\,\sin(2\pi \cdot 440\,(t + x))
$$

![[speaker-tone.psf]]

In a run of 2 s the speaker gets a vector every 0.04 s, and each goes on where the last one ends.

## Inputs

- `in`: The samples, as a vector. What goes beyond −1 or 1 is cut off.

## Parameters

- `rate`: Samples in a second.
- `volume`: Loudness. Each sample is multiplied by it, so 0 is silent.

## Tips

- A station can hand over every clock step, with `emit_every = 1` in the `[run]` table of its file. Then a vector of 441 samples is right for a clock step of 0.01 s.

## See also

- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]], [[reference/station-files|Station files]]
- **Blocks:** [[range]], [[function]], [[sine]], [[fft]]
