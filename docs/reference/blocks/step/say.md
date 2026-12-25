---
help: ["simplicial.block.say"]
---

# Say

Write a line to the Console as a path passes.

![The Say block](say-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `say`

## Description

The Say block writes `text` to the Console when a path arrives, and lets the path go on at once. With a wire at `value` the line ends with that value, as it is at this moment.

A number is written with up to six digits. A list shows its first eight numbers and its length, and a table its rows and columns.

## Examples

### Write how full a tank is

The water in a tank stands at 1 m and rises by 0.5 m each second. The path writes a line, waits 2 s and writes the level.

![[reference/blocks/step/say-level.psf]]

| Time | Console |
|---|---|
| 0 s | *filling* |
| 2 s | *level 2* |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | step | The path comes in here. |
| `value` | any | Any value, to write after the text. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `next` | step | The path leaves here. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `text` | text | `hello` | The text of the line. When it is empty, the line is the value alone. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |
| Direct feedthrough | Yes |

## Tips

- To put a value into the middle of a sentence, make the line with a [[reference/blocks/string/format|Format]] and leave `text` empty.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/string/format|Format]], [[reference/blocks/board/display|Display]], [[reference/blocks/step/repeat|Repeat]]
