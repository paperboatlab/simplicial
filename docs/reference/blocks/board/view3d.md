# 3D view

Show the station's scene on the Board.

![The 3D view block](view3d-light.svg)

**Toolkit:** [[reference/blocks/board/index|board]] · **Type:** `view3d`

## Description

> [!warning] Known fault
> The setting `grid` has no effect: the Board shows the floor either way. To see the scene without it, turn **Grid** off on the Station page.

The 3D view block puts the scene of the Station page on the Board, so that you see the objects move beside the curves. It has no ports and needs no wire. It draws every object of the station, and turns and zooms like the Station page.

A flow without objects shows *0 objects* and *Add an object or a mesh on the Station*.

## Examples

### Watch a cart-pole beside its curves

1. Copy the example 02 Cart-Pole and start the station of the copy, as [[guides/write/open-an-example|Open an example]] shows.
2. Add a 3D view block to the flow of the copy.
3. Press {kbd}`Ctrl R`, then {kbd}`Alt 3` for the Board.

The cart moves on its rail beside the curves, and in the replay both show the same time.

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `grid` | on, off | on | Whether the floor shows. It has no effect in the app. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/see-results/watch-the-station|Watch the station]], [[guides/see-results/use-the-board|Arrange the Board]], [[guides/write/edit-station-objects|Change the station's objects]]
- **Blocks:** [[reference/blocks/board/graph|Graph]], [[reference/blocks/board/scope|Scope]]
