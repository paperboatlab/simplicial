---
help: ["simplicial.block.demux"]
---

# Demux

Split a vector into numbers.

![The Demux block](demux-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `demux`

## Description

The Demux block takes a vector apart. It has one output for each name in `names`: the first name gets the first element, the second name the second one, and so on.

The names are your own. They don't have to be those of the [[reference/blocks/base/mux|Mux]] or the model that made the vector, but there must be as many names as elements.

## Examples

### Take the speed and the angle out of a model

The State space block gives the states of a motor as one vector: its speed and its angle. The Demux gives each its own wire.

![[reference/blocks/base/demux-states.psf]]

The motor gets 12 V at 0.5 s. Its speed settles at 24 rad/s, and its angle grows to 72 rad at 4 s:

![[reference/blocks/base/demux-states.csv]]

## Ports

### Inputs

| Port | Type | Size | Description |
| --- | --- | --- | --- |
| `u` | vector | 2: `a`, `b` | The vector. Its length must be the number of names. |

### Outputs

One output for each name in `names`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a`, `b` | signal | One element each. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `names` | text | `a b` | Up to 64 names, with spaces or commas between them: letters, digits and `_`. `u` is taken. |
| `units` | text | empty | A unit for each name, in the same order, such as `rad/s rad`. `-` is none. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[reference/blocks/base/mux|Mux]], [[reference/blocks/continuous/state_space|State space]], [[reference/blocks/list/item|Item]]
