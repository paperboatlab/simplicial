---
help: ["simplicial.block.comment"]
---

# Note

Write a note on the canvas.

![The Note block](comment-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `comment`

## Description

The Note block holds a text for whoever reads the flow: what a part is for, where a value comes from, what still has to be done. It has no ports, and a run passes over it.

On the canvas the block is its text, on as many lines as it needs. Double-click it, or select it and press {kbd}`Enter`, and write. {kbd}`Esc` leaves the text as it was.

## Examples

### Say what a flow shows

The note above the first block reads *A motor at 6 V turns at 12 rad/s.*

![[reference/blocks/base/comment-motor.psf]]

The Display shows 12 rad/s, with the note or without it.

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `text` | text | `Note...` | The note. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/write/group-blocks|Group blocks]], [[guides/write/select-and-arrange|Select and arrange blocks]]
