# base

What every domain needs, in every flow type: values of each datatype, keys, type
conversions, time and logic. Import it in a descriptor with `import = ["base"]`.

## Values and keys

`constant` (Number: a float, param `value`), `text` (Text: a string) and `boolean`
(Boolean: a checkbox, 1 or 0 on the wire); all output `y`. `variable` reads a project
variable by its `name`, chosen from the flow's and Julix's variables (live while the run goes, if the
variable is tunable): a number, a boolean as 1 or 0, a matrix as a matrix, other types as text. `key` is 1 while
its `key` param's key is held in the UI, and `key_hold` also says for how long.

## Conversions

`to_number`, `to_text` and `to_boolean` turn any value into one type (a text that is not a
number gives `to_number`'s `fallback`); `type_of` names what arrived: `"number"`,
`"text"`, `"vector"`, `"table"`, `"handle"` or `"empty"`.

## Vectors

`mux` joins one signal input per name into a vector, and `demux` splits one. Their `names`
param (`"x v theta"`, space- or comma-separated) gives the ports, in order, and the vector's
dimension and component labels; `units` (`"m m/s rad"`, `-` for none) gives each a unit by
position, so units are checked on both sides. A name twice, one that isn't an identifier, `y` on
a Mux or `u` on a Demux, or more than 64 names fail the run on the block. Between a Mux and a
Demux any [elementwise](https://paperboatlab.org/apps/simplicial/stations.html#the-definition) block works on the whole vector.

## Time

`now` gives the run clock in milliseconds, `interval` a 1 every `interval` ms between
`start` and `stop`, `timeout` a 1 once `delay` ms have passed since `reset`, and
`delay` its input `delay` ms late (no feedthrough).

## Logic

The logic blocks are **magic blocks**: each has two forms, picked by its `form` param, and takes
the ports of the one picked. In the **signal** form it computes; in the **step** form it sits on a
Step flow's path (`in`) and branches, leaving by `yes` when its test holds, else `no`. A
value holds when it is positive (a key held, a threshold over its level).

| Block | signal form | step form |
| --- | --- | --- |
| `if` | `cond`, `a`, `b` → `y`: `a` while `cond` holds, else `b` (any value) | `in`, `cond` → `yes`, `no` |
| `and`, `or` | `a`, `b`… → `y`: 1 or 0 (more inputs with `inputs`) | `in`, `a`, `b`… → `yes`, `no` |
| `xor` | `a`, `b` → `y`: holds when exactly one input holds | `in`, `a`, `b` → `yes`, `no` |
| `not` | `u` → `y` | `in`, `u` → `yes`, `no` |
| `compare` | `a`, `b` → `y`; `op`: > >= < <= == != | `in`, `a`, `b` → `yes`, `no` |
| `in_range` | `u`, `min`, `max` → `y`: holds when `min <= u <= max` | `in`, `u`, `min`, `max` → `yes`, `no` |

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![And](and-light.svg) | [[reference/blocks/base/and\|And]] | Holds when all of its inputs hold. |
| ![Boolean](boolean-light.svg) | [[reference/blocks/base/boolean\|Boolean]] | On or off: 1 or 0. |
| ![Note](comment-light.svg) | [[reference/blocks/base/comment\|Note]] | A canvas note or annotation card. |
| ![Compare](compare-light.svg) | [[reference/blocks/base/compare\|Compare]] | Compares a with b: greater, less, equal… |
| ![Number](constant-light.svg) | [[reference/blocks/base/constant\|Number]] | A number you set. |
| ![Delay](delay-light.svg) | [[reference/blocks/base/delay\|Delay]] | Delays values by delay milliseconds. |
| ![Demux](demux-light.svg) | [[reference/blocks/base/demux\|Demux]] | Splits a vector into numbers, one output per name. |
| ![From series](from_series-light.svg) | [[reference/blocks/base/from_series\|From series]] | Plays a signal saved in a results file (.pbr). |
| ![If](if-light.svg) | [[reference/blocks/base/if\|If]] | Picks a or b by a condition; on a Step flow, branches the path. |
| ![In Range](in_range-light.svg) | [[reference/blocks/base/in_range\|In Range]] | Holds when u is between min and max. |
| ![Interval](interval-light.svg) | [[reference/blocks/base/interval\|Interval]] | Pulses 1.0 periodically every interval milliseconds. |
| ![Key](key-light.svg) | [[reference/blocks/base/key\|Key]] | 1 while a key is held down in the app. |
| ![Key Hold](key_hold-light.svg) | [[reference/blocks/base/key_hold\|Key Hold]] | Outputs 1 while a key is held, plus the duration in seconds. |
| ![Mux](mux-light.svg) | [[reference/blocks/base/mux\|Mux]] | Joins numbers into one vector, one input per name. |
| ![Not](not-light.svg) | [[reference/blocks/base/not\|Not]] | Holds when its input doesn't. |
| ![Now](now-light.svg) | [[reference/blocks/base/now\|Now]] | Current run clock in milliseconds. |
| ![Or](or-light.svg) | [[reference/blocks/base/or\|Or]] | Holds when any of its inputs holds. |
| ![Text](text-light.svg) | [[reference/blocks/base/text\|Text]] | A piece of text you set. |
| ![Timeout](timeout-light.svg) | [[reference/blocks/base/timeout\|Timeout]] | Outputs 1.0 after a delay in milliseconds has elapsed. |
| ![To Boolean](to_boolean-light.svg) | [[reference/blocks/base/to_boolean\|To Boolean]] | Truthiness coercion: non-zero numbers and non-empty values become 1, else 0. |
| ![To Number](to_number-light.svg) | [[reference/blocks/base/to_number\|To Number]] | Converts any value or text to a number, or uses a fallback. |
| ![To series](to_series-light.svg) | [[reference/blocks/base/to_series\|To series]] | Records its input as a series in the run's results. |
| ![To Text](to_text-light.svg) | [[reference/blocks/base/to_text\|To Text]] | Converts numbers, booleans, or lists to formatted text. |
| ![Type Of](type_of-light.svg) | [[reference/blocks/base/type_of\|Type Of]] | Returns the type name: number, text, vector, table, handle, or empty. |
| ![Variable](variable-light.svg) | [[reference/blocks/base/variable\|Variable]] | A variable's value: constant for the run, or live if the variable is tunable. |
| ![Xor](xor-light.svg) | [[reference/blocks/base/xor\|Xor]] | Holds when exactly one of a or b holds. |

## Contents

```toctree
[[reference/blocks/base/and]]
[[reference/blocks/base/boolean]]
[[reference/blocks/base/comment]]
[[reference/blocks/base/compare]]
[[reference/blocks/base/constant]]
[[reference/blocks/base/delay]]
[[reference/blocks/base/demux]]
[[reference/blocks/base/from_series]]
[[reference/blocks/base/if]]
[[reference/blocks/base/in_range]]
[[reference/blocks/base/interval]]
[[reference/blocks/base/key]]
[[reference/blocks/base/key_hold]]
[[reference/blocks/base/mux]]
[[reference/blocks/base/not]]
[[reference/blocks/base/now]]
[[reference/blocks/base/or]]
[[reference/blocks/base/text]]
[[reference/blocks/base/timeout]]
[[reference/blocks/base/to_boolean]]
[[reference/blocks/base/to_number]]
[[reference/blocks/base/to_series]]
[[reference/blocks/base/to_text]]
[[reference/blocks/base/type_of]]
[[reference/blocks/base/variable]]
[[reference/blocks/base/xor]]
```
