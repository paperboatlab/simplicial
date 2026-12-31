---
help: ["simplicial.block.choice"]
---

# Choice

Pick one of several options by hand during a run.

![The Choice block](choice-light.svg)

**Toolkit:** [[reference/blocks/board/index|board]] · **Type:** `choice`

## Description

The Choice block puts its options on the Board, and you click the one you want. `y` gives its place, counted from 0, and `name` its text.

You can choose during a run only. The run goes in real time. Before a run the Board marks the option at `initial`, which the run starts with. After the run it keeps the last one, until you change `initial` or `options`. An `initial` written as a formula is marked once a run has worked it out.

While the flow runs on a board you choose the same way, and `y` alone goes there: text stays on this computer. Before an Upload you confirm the option it keeps there, filled in with the last run's, or with `initial` before any run.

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
| `name` | any | The text of the option. |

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
