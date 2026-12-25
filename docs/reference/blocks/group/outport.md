---
help: ["simplicial.block.outport"]
---

# Out

Give a subsystem an output.

![The Out block](outport-light.svg)

**Toolkit:** [[reference/blocks/group/index|group]] · **Type:** `outport`

## Description

The Out block stands inside a subsystem or a story and makes one of its outputs, a port on the block outside. What is wired to `u` inside leaves by that port, whatever kind of value it is.

`name` is the name of the port outside. Without one, the ports are called Out 1, Out 2 and so on. They stand outside in the same order as their blocks inside, from top to bottom.

An Out of a story keeps its last value when the path has gone on.

## Examples

### Split a time into minutes and seconds

*Minutes and seconds* is a subsystem with one In and two Outs. Inside, a [[reference/blocks/signal/function|f(t)]] with `floor(x / 60)` gives the minutes, and one with `x - 60 * floor(x / 60)` the seconds that are left.

![[reference/blocks/group/outport-minutes.psf]]

For 135 s the displays show 2 and 15.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | any | The value to give out. Not connected, it is 0. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `outer` | any | The port outside. The app doesn't draw it on the block inside. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `name` | text | empty | The name of the port outside. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/write/group-blocks|Group blocks]], [[guides/write/save-a-subsystem|Reuse a subsystem]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/group/inport|In]]
