---
help: ["simplicial.block.scope"]
---

# Scope

Compare signals over time, with axes, zoom and cursors.

![The Scope block](scope-light.svg)

**Toolkit:** [[reference/blocks/board/index|board]] · **Type:** `scope`

## Description

The Scope block draws its inputs over the time of the run, each as a channel with its own name and colour. A vector gives one channel for each of its numbers.

On the Board you can zoom, measure with two cursors, plot one signal against another, look at the frequencies in a signal and set a trigger. These settings belong to the Board's layout, so the block has only one parameter.

## Examples

### See how far a motor lags behind

The target jumps to 100 rad/s at 1 s. The motor follows it with a time constant of 0.5 s.

![[reference/blocks/board/scope-target.psf]]

Half a second after the jump the motor turns at 63.2 rad/s, and a second after it at 86.5 rad/s:

![[reference/blocks/board/scope-target.csv]]

Two cursors on the Scope show the same: from the jump to 63 rad/s the motor takes 0.5 s.

## Ports

### Inputs

The parameter `inputs` sets how many there are. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a`, `b` | signal | The signals, one channel each. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `inputs` | whole number, `1` to `26` | `2` | How many inputs there are, named `a`, `b`, `c` and so on. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## Tips

- To add a signal from the Board, choose **+ tap** under the Scope and pick an output. On a small Scope it is under **⋯**. Simplicial draws the wire, and adds an input when none is free.
- A Scope draws numbers. A text or a matrix has to go to a [[reference/blocks/board/display|Display]].

## See also

- **Topics:** [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]], [[reference/shortcuts|Keyboard shortcuts]]
- **Blocks:** [[reference/blocks/board/graph|Graph]], [[reference/blocks/signal/fft|FFT]], [[reference/blocks/base/mux|Mux]], [[reference/blocks/board/display|Display]]
