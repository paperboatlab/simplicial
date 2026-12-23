# Basic blocks

Values, logic, time and conversions: what nearly every flow needs.

These blocks go into signal flows and step flows alike. Values such as [[reference/blocks/base/constant|Number]] and [[reference/blocks/base/boolean|Boolean]] feed the other blocks. [[reference/blocks/base/mux|Mux]] and [[reference/blocks/base/demux|Demux]] put several numbers on one wire and take them off again.

The logic blocks work with conditions. A condition is a number, and it holds while it is above 0. In a signal flow a logic block gives 1 or 0. In a step flow the same block, with `form` at `step`, sends the path out by `yes` or by `no`.

Text and numbers don't mix by themselves: the conversions turn one into the other. [[reference/blocks/base/to_series|To series]] records a signal and [[reference/blocks/base/from_series|From series]] plays it back, in the same flow or in another one.

## Blocks

### Values

|  | Block | What it does |
| :---: | --- | --- |
| ![Number](constant-light.svg) | [[reference/blocks/base/constant\|Number]] | Give a number you set. |
| ![Boolean](boolean-light.svg) | [[reference/blocks/base/boolean\|Boolean]] | Give on or off, as 1 or 0. |
| ![Text](text-light.svg) | [[reference/blocks/base/text\|Text]] | Give a piece of text you set. |
| ![Variable](variable-light.svg) | [[reference/blocks/base/variable\|Variable]] | Give the value of a variable. |
| ![Note](comment-light.svg) | [[reference/blocks/base/comment\|Note]] | Write a note on the canvas. |

### Vectors

|  | Block | What it does |
| :---: | --- | --- |
| ![Mux](mux-light.svg) | [[reference/blocks/base/mux\|Mux]] | Join numbers into one vector. |
| ![Demux](demux-light.svg) | [[reference/blocks/base/demux\|Demux]] | Split a vector into numbers. |

### Logic

|  | Block | What it does |
| :---: | --- | --- |
| ![If](if-light.svg) | [[reference/blocks/base/if\|If]] | Choose between two values, or between two ways in a step flow. |
| ![Compare](compare-light.svg) | [[reference/blocks/base/compare\|Compare]] | Test how two numbers compare. |
| ![In Range](in_range-light.svg) | [[reference/blocks/base/in_range\|In Range]] | Test whether a number lies between two limits. |
| ![And](and-light.svg) | [[reference/blocks/base/and\|And]] | Test whether all of several conditions hold. |
| ![Or](or-light.svg) | [[reference/blocks/base/or\|Or]] | Test whether at least one of several conditions holds. |
| ![Not](not-light.svg) | [[reference/blocks/base/not\|Not]] | Turn a condition round. |
| ![Xor](xor-light.svg) | [[reference/blocks/base/xor\|Xor]] | Test whether exactly one of two conditions holds. |

### Time

|  | Block | What it does |
| :---: | --- | --- |
| ![Now](now-light.svg) | [[reference/blocks/base/now\|Now]] | Give the time of the run, in milliseconds. |
| ![Interval](interval-light.svg) | [[reference/blocks/base/interval\|Interval]] | Give a short pulse again and again. |
| ![Timeout](timeout-light.svg) | [[reference/blocks/base/timeout\|Timeout]] | Tell when a time has passed. |
| ![Delay](delay-light.svg) | [[reference/blocks/base/delay\|Delay]] | Hold any value back for a fixed time. |

### Conversions

|  | Block | What it does |
| :---: | --- | --- |
| ![To Number](to_number-light.svg) | [[reference/blocks/base/to_number\|To Number]] | Read a number out of a text. |
| ![To Text](to_text-light.svg) | [[reference/blocks/base/to_text\|To Text]] | Write a value as text. |
| ![To Boolean](to_boolean-light.svg) | [[reference/blocks/base/to_boolean\|To Boolean]] | Read any value as yes or no. |
| ![Type Of](type_of-light.svg) | [[reference/blocks/base/type_of\|Type Of]] | Tell what kind of value arrives. |

### Recorded signals

|  | Block | What it does |
| :---: | --- | --- |
| ![To series](to_series-light.svg) | [[reference/blocks/base/to_series\|To series]] | Record a signal in the results of the run. |
| ![From series](from_series-light.svg) | [[reference/blocks/base/from_series\|From series]] | Play a recorded signal back. |

### Keys

|  | Block | What it does |
| :---: | --- | --- |
| ![Key](key-light.svg) | [[reference/blocks/base/key\|Key]] | Give 1 while a key is held down. |
| ![Key Hold](key_hold-light.svg) | [[reference/blocks/base/key_hold\|Key Hold]] | Tell for how long a key has been held down. |

## Related information

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[guides/write/use-variables|Use variables]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/math/index|Math]], [[reference/blocks/string/index|Text]], [[reference/blocks/step/index|Step flows]]

## Contents

### Values

```toctree
[[reference/blocks/base/constant]]
[[reference/blocks/base/boolean]]
[[reference/blocks/base/text]]
[[reference/blocks/base/variable]]
[[reference/blocks/base/comment]]
```

### Vectors

```toctree
[[reference/blocks/base/mux]]
[[reference/blocks/base/demux]]
```

### Logic

```toctree
[[reference/blocks/base/if]]
[[reference/blocks/base/compare]]
[[reference/blocks/base/in_range]]
[[reference/blocks/base/and]]
[[reference/blocks/base/or]]
[[reference/blocks/base/not]]
[[reference/blocks/base/xor]]
```

### Time

```toctree
[[reference/blocks/base/now]]
[[reference/blocks/base/interval]]
[[reference/blocks/base/timeout]]
[[reference/blocks/base/delay]]
```

### Conversions

```toctree
[[reference/blocks/base/to_number]]
[[reference/blocks/base/to_text]]
[[reference/blocks/base/to_boolean]]
[[reference/blocks/base/type_of]]
```

### Recorded signals

```toctree
[[reference/blocks/base/to_series]]
[[reference/blocks/base/from_series]]
```

### Keys

```toctree
[[reference/blocks/base/key]]
[[reference/blocks/base/key_hold]]
```
