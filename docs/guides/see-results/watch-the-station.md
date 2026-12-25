# Watch the station

The Station page shows what a station simulates as a scene in 3D, such as a cart on its rail or a train under its wire. The objects move during a run. In the replay you can stop them at any moment and look at them from all sides, while the plots show the numbers of the same moment.

This page uses the example 02 Cart-Pole. [[guides/write/open-an-example|Open an example]] shows how to get it.

![A cart with a pole on a rail in a 3D scene, and the run controls with the replay at 1.6 s.](../../shots/simplicial-watch-the-station-3d-light.webp)

*The cart at 1.6 s of the run, farthest from the middle of its rail.*

## Play a run in 3D

1. Press {kbd}`Alt 1` to go to the Station page.
2. Press {kbd}`Ctrl R`. The run is computed at once, and the scene shows its end: the pole stands upright.
3. Press the play key in the run controls at the foot of the window.

The pole leans to the right at first. The cart runs after it, brings it upright and rolls back. Drag the line of the replay (5) to 1.6 s to stop the cart where it is farthest from the middle, 0.34 m to the right.

To see the scene and the plots together, choose the view **Lookout** at the top right of the window. The scene then stands beside the Board, and both follow the same replay. In **Commander** you have the flow as well.

## Look from another side

| To | Do this |
| --- | --- |
| Turn the scene | Drag it |
| Move it | Drag it with the right mouse button |
| Come closer | Turn the mouse wheel |
| Look straight from one side | Click a face, an edge or a corner of the cube (3) at the top right |
| Go back to the first view | Press the house (4) under the cube |

**Grid** (2) shows or hides the floor, whose squares are one metre wide. A click on an object opens its properties, and **Graph** (1) shows the objects as cards: [[guides/write/edit-station-objects|Change the station's objects]] explains both.

## Put the scene on the Board

A [[reference/blocks/board/view3d|3D view]] block puts the same scene on the Board, among the other instruments. It needs no wire. This is handy for a Board that shows a machine to somebody else: the scene in the middle, and the switches and numbers around it.

## Show your own machine

An object of your own station can look like the real thing: the scene draws parts from STL, OBJ, PLY, GLB and glTF files, which CAD programs export. [[guides/stations/draw-a-cad-part|Draw a CAD part]] shows how, with a pendulum.

## Stations without objects

The *scratchpad*, the station that every new flow starts on, simulates nothing and has no Station page: **Station** at the left edge is grey. A [[guides/stations/create-a-station|station of your own]] has the page from the start. Until you give it objects, its **Graph** says *This station has no objects*.

Some stations draw their scene in their own code. You can watch it like any other, but you can't click its parts, and **Graph** says *No station objects: this station draws its scene from code*.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| Nothing moves | The flow doesn't drive the objects. Check that wires go into the blocks that stand for them. |
| A box of thin lines stands in place of a part | The file of the part can't be read. The Console says why: [[guides/stations/draw-a-cad-part#troubleshooting\|Draw a CAD part]] has the messages. |
| *3D view unavailable* | The browser or the graphics driver gives no 3D. Turn on hardware acceleration, or update the driver. The flow, the Board and the runs work without it. |

## See also

- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]], [[guides/see-results/use-the-board|Arrange the Board]], [[guides/stations/create-a-station|Create a station]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]]
