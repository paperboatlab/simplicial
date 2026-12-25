---
help: ["simplicial.block.to-number"]
---

# To Number

Read a number out of a text.

![The To Number block](to_number-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `to_number`

## Description

The To Number block turns its input into a number. A number stays as it is. A text is read when it holds a number and nothing else, apart from spaces around it. `true` and `false` are read as 1 and 0.

Anything else gives `fallback`: a word, a number with a unit behind it, an empty text, a list.

## Examples

### Calculate with a typed value

![[reference/blocks/base/to_number-text.psf]]

The text `12.5` becomes a number, and the Display shows 25. With a `fallback` of −1, other inputs give:

| Input | Output |
| --- | --- |
| `12.5` | 12.5 |
| `1e3` | 1000 |
| `true` | 1 |
| `1,5` | −1 |
| `3 m` | −1 |
| `pump` | −1 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | any | The value, of any kind. |
| `fallback` | signal | What to give when there is no number, in place of the setting. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The number. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `fallback` | number | `0` | What to give when the input holds no number. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/base/to_text|To Text]], [[reference/blocks/base/to_boolean|To Boolean]], [[reference/blocks/string/split|Split]], [[reference/blocks/base/type_of|Type Of]]
