# Basic blocks

Values, logic, time and conversions: what nearly every flow needs.

These blocks go into signal flows and step flows alike. A [[constant]] holds a number, a matrix, a text or a boolean and feeds it to the other blocks. [[mux]] and [[demux]] put several numbers on one wire and take them off again.

The logic blocks work with conditions. A condition is a number, and it holds while it is above 0. In a signal flow a logic block gives 1 or 0. In a step flow the same block, with `form` at `step`, sends the path out by `yes` or by `no`.

Text and numbers don't mix by themselves: the conversions turn one into the other. [[to_series]] records a signal and [[from_series]] plays it back, in the same flow or in another one.

## Blocks

### Values

- `constant`, `variable`, `comment`

### Vectors

- `mux`, `demux`

### Logic

- `if`, `compare`, `in_range`, `and`, `or`, `not`, `xor`

### Time

- `now`, `interval`, `timeout`, `delay`

### Conversions

- `to_number`, `to_text`, `to_boolean`, `type_of`

### Recorded signals

- `to_series`, `from_series`

### Keys

- `key`, `key_hold`

## Related information

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[guides/write/use-variables|Use variables]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[toolkit:math|Math]], [[toolkit:string|Text]], [[toolkit:step|Step flows]]
