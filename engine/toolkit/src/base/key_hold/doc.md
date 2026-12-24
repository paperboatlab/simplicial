Tell for how long a key has been held down.

## Description

The Key Hold block gives two things while its key is down: 1 at `held`, and the seconds since it was pressed at `duration`. Both are 0 while the key is up. A flow with this block runs in real time.

The page of the [[key]] block lists the names of the keys, and says when a key reaches the run.

## Examples

### Open a gate after holding a key for a second

`gate` is a [[compare]] block that gives 1 once `duration` has reached 1 s. The run lasts 5 s. Press {kbd}`Space` for half a second, let go, and at about 2 s hold it for two seconds.

![[key_hold-gate.psf]]

The short press does nothing. The second time the gate opens after 1 s, and closes when you let go:

![[key_hold-gate.csv]]

## Outputs

- `held`: 1 while the key is down, else 0.
- `duration`: The seconds since it was pressed, 0 while it is up.

## Parameters

- `key`: The name of the key.

## See also

- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]], [[guides/see-results/use-the-board|Arrange the Board]]
- **Blocks:** [[key]], [[switch]], [[timeout]]
