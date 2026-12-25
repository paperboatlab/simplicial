---
help: ["simplicial.block.mux"]
---

# Mux

Join numbers into one vector.

![The Mux block](mux-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `mux`

## Description

The Mux block puts several numbers on one wire, as a vector. It has one input for each name in `names`, and the vector's elements keep the names and their order.

Many blocks work on a vector element by element. One [[reference/blocks/math/gain|Gain]] or one [[reference/blocks/continuous/transfer_fn|Transfer function]] then serves all the signals in it, and a [[reference/blocks/base/demux|Demux]] takes them apart again.

`units` gives each element a unit. A wire to a block that expects another unit is refused, so a position can't end up where a speed belongs.

## Examples

### Drive two motors with one block

Two motors are alike: 2 rad/s for each volt, with a time constant of 0.5 s. Their voltages go through one Transfer function as a vector.

![[reference/blocks/base/mux-motors.psf]]

The left motor gets 12 V at 0.5 s, the right one 6 V at 1 s. The speeds keep the names, so the Scope shows `left` and `right`:

![[reference/blocks/base/mux-motors.csv]]

## Ports

### Inputs

One input for each name in `names`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a`, `b` | signal | One number each. Not connected, it is 0. |

### Outputs

| Port | Type | Size | Description |
| --- | --- | --- | --- |
| `y` | vector | 2: `a`, `b` | The vector, with one element for each name. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `names` | text | `a b` | Up to 64 names, with spaces or commas between them: letters, digits and `_`. `y` is taken. |
| `units` | text | empty | A unit for each name, in the same order, such as `m m/s`. `-` is none. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[reference/blocks/base/demux|Demux]], [[reference/blocks/continuous/state_space|State space]], [[reference/blocks/board/scope|Scope]]
