---
help: ["simplicial.block.knob"]
---

# Knob

Set a number by hand during a run, on a knob.

![The Knob block](knob-light.svg)

**Toolkit:** [[reference/blocks/board/index|board]] · **Type:** `knob`

## Description

The Knob block puts a knob on the Board. `y` is the number it stands at, between `from` and `to`. It does what a [[reference/blocks/board/slider|Slider]] does, in less room.

Write a `step` to have it go in steps counted from `from`. Where the range is no whole number of steps, it ends on the last one. With `step` empty it takes any number.

You can turn it during a run only. The run goes in real time, and takes a new number at its next step. Every run starts at `initial`. After the run it keeps the last number, until you give it another range or start: then it shows `initial` again. In a replay it shows the number at the time you are looking at.

While the flow runs on a board it works the same. Before an Upload you confirm the number it keeps there, filled in with the last run's, or with `initial` before any run.

A range or a start written as a formula shows once a run has worked it out.

## Examples

### Point a needle

Turn `heading` from -180° to 180° during the run, and the needle of the gauge `compass` follows.

![[reference/blocks/board/knob-compass.psf]]

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The number the knob stands at. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `from` | number | `0` | The lowest number. |
| `to` | number | `10` | The highest number, above `from`. |
| `step` | text | empty | The size of the steps, empty for any number. |
| `initial` | number | `0` | The number at the beginning of a run. One outside the range is brought into it. |
| `unit` | text | empty | The unit of `y`, such as `deg`. It goes with the wire, so a [[reference/blocks/board/gauge\|Gauge]] shows it. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[reference/blocks/board/slider|Slider]], [[reference/blocks/board/switch|Switch]], [[reference/blocks/board/choice|Choice]], [[reference/blocks/board/gauge|Gauge]]
