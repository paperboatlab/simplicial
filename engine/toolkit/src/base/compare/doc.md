Test how two numbers compare.

## Description

The Compare block tests `a` against `b` with the comparison in `op`: greater, less, equal, and so on.

With `form` at `signal` it gives 1 while the test holds and 0 while it doesn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` or by `no`.

`==` and `!=` compare every digit. Two computed signals are rarely equal to the last one, so test them with [[in_range]].

## Examples

### See when a tank is full

The level rises by 0.5 m each second, and the tank is full at 1.5 m.

![[compare-full.psf]]

The output is 0 for the first 3 s and 1 from then on.

This is what each comparison gives for `b` at 2:

| `op` | `a` = 1 | `a` = 2 | `a` = 3 |
| :---: | --- | --- | --- |
| `>` | 0 | 0 | 1 |
| `>=` | 0 | 1 | 1 |
| `<` | 1 | 0 | 0 |
| `<=` | 1 | 1 | 0 |
| `==` | 0 | 1 | 0 |
| `!=` | 1 | 0 | 1 |

## Inputs

- `a`: The first number.
- `b`: The number it is compared with.
- `in`: The path comes in here.

## Outputs

- `y`: 1 while the test holds, else 0.
- `yes`: The path leaves here when the test holds.
- `no`: The path leaves here when it doesn't.

## Parameters

- `form`: `signal` gives 1 or 0, `step` branches the path of a step flow.
- `op`: The comparison, read as `a` `op` `b`.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[in_range]], [[threshold]], [[if]], [[relay]]
