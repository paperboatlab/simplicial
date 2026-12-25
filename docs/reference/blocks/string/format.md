---
help: ["simplicial.block.format"]
---

# Format

Fill values into a sentence.

![The Format block](format-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `format`

## Description

The Format block gives the text in `template`. Each name in braces becomes an input, and its value takes the place of the name: with `Tank {name}: {level} m` the block has the inputs `name` and `level`.

Numbers are written with up to 12 digits, vectors and lists in square brackets. A name that isn't connected leaves its place empty. For a brace in the text, type it twice: `{{` or `}}`.

A template without a name gives a fixed text.

## Examples

### Write a line for a report

The name of a tank and its level go into one line. `template` is `Tank {name}: {level} m`.

![[reference/blocks/string/format-report.psf]]

The display shows *Tank north: 2.5 m*.

## Ports

### Inputs

One input for each placeholder in `template`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `name` | any | The value for the name in the template, of any kind. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text | The text. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `template` | text | `Hello {name}` | The text, with the names of the inputs in braces. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## Tips

- To write fewer digits, round the number first. An [[reference/blocks/signal/function|f(t)]] with `round(x * 100) / 100` keeps two.

## See also

- **Blocks:** [[reference/blocks/string/concat|Concat]], [[reference/blocks/base/constant|Constant]], [[reference/blocks/base/to_text|To Text]], [[reference/blocks/step/say|Say]]
