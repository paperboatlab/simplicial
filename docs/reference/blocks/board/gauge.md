---
help: ["simplicial.block.gauge"]
---

# Gauge

Show a number on a dial with a needle.

![The Gauge block](gauge-light.svg)

**Toolkit:** [[reference/blocks/board/index|board]] · **Type:** `gauge`

## Description

The Gauge block puts a dial on the Board. Its needle points at what arrives at `in`, between `from` and `to`, and the dial says the number with the unit of the output it is wired to. Outside the range the needle stops at the end, and the number still says what arrived.

With `red_from` the dial is red from that number up.

A `from` or `to` written as a formula shows once a run has worked it out.

With `full_turn` on, the dial is a whole circle for an angle in degrees, zero at the top. `from`, `to` and `red_from` don't count then.

## Examples

### Watch a speed with a red zone

The speed swings between 2 and 10 m/s. The gauge is red from 8 m/s.

![[reference/blocks/board/gauge-speed.psf]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | signal | The number to show. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `from` | number | `0` | The number at the left end of the dial. |
| `to` | number | `10` | The number at the right end, above `from`. |
| `red_from` | text | empty | The number the red part begins at, empty for none. |
| `full_turn` | on, off | off | The dial is a whole circle for an angle in degrees. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]]
- **Blocks:** [[reference/blocks/board/level|Level]], [[reference/blocks/board/display|Display]], [[reference/blocks/board/lamp|Lamp]], [[reference/blocks/board/slider|Slider]]
