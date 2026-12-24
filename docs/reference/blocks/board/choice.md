# Choice

Pick one of several options by hand during a run.

![The Choice block](choice-light.svg)

**Toolkit:** [[reference/blocks/board/index|board]] · **Type:** `choice`

## Description

> [!warning] Known fault
> `name` counts as a number port, so a text input, such as the one of a [[reference/blocks/string/replace|Replace]], refuses its wire. Lead `name` through a [[reference/blocks/base/to_text|To Text]] first.

The Choice block puts its options on the Board, and you click the one you want. `y` gives its place, counted from 0, and `name` its text.

You can choose during a run only. The run goes in real time. Before a run the Board marks the first option, whatever `initial` is.

## Examples

### Change gears

The options are slow, normal and fast, and `initial` is 1, so the run starts at normal. The [[reference/blocks/list/series|Series]] holds the three speeds 10, 25 and 40 m/s, and the [[reference/blocks/list/item|Item]] takes the one at the place `y`. Click **fast** after about 1 s and **slow** after about 3 s.

![[reference/blocks/board/choice-speed.psf]]

The speed goes from 25 to 40 and then to 10 m/s:

![[reference/blocks/board/choice-speed.csv]]

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The place of the option, from 0. |
| `name` | signal | The text of the option. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `initial` | number | `0` | The place of the first choice. It is held between 0 and the last option. |
| `options` | text | `Negroni, Spritz` | The options, with commas, semicolons or new lines between them. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[reference/blocks/board/switch|Switch]], [[reference/blocks/list/item|Item]], [[reference/blocks/math/signal_switch|Signal switch]], [[reference/blocks/base/to_text|To Text]]
