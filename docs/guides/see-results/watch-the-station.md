# Watch the station

The Station page shows what a station simulates as a scene in 3D, such as a cart on its rail or a train under its wire. The objects move during a run. In the replay you can stop them at any moment and look at them from all sides, while the plots show the numbers of the same moment.

This page uses the example 02 Cart-Pole. [[guides/write/open-an-example|Open an example]] shows how to get it.

> [!note] Picture: simplicial-watch-the-station-3d
> **Shows:** the Station page in 3D during a replay.
> **State:** the example 02 Cart-Pole, run once; Navigator on the Station page, **3D** and **Grid** on; the replay paused at 1.6 s of 10 s; the scene zoomed in so that the rail fills about half of the width; the pointer on the run controls, so that they are open.
> **Labels:** 1 3D and Graph, 2 Grid, 3 the cube, 4 the key that goes back to the first view, 5 the line of the replay
> **Place:** here. Also in reference/interface.md, section *Station*, with the same caption.
> **Crop:** the Station panel with the run controls.
> **Alt:** A cart with a pole on a rail in a 3D scene, and the run controls with the replay at 1.6 s.
> **Caption:** The cart at 1.6 s of the run, farthest from the middle of its rail.

## Play a run in 3D

1. Press {kbd}`Alt 1` to go to the Station page.
2. Press {kbd}`Ctrl R`. The run is computed at once, and the scene shows its end: the pole stands upright.
3. Press the play key in the run controls at the foot of the window.

The pole leans to the right at first. The cart runs after it, brings it upright and rolls back. Drag the line of the replay to 1.6 s to stop the cart where it is farthest from the middle, 0.34 m to the right.

To see the scene and the plots together, choose the view **Lookout** at the top right of the window. The scene then stands beside the Board, and both follow the same replay. In **Commander** you have the flow as well.

## Look from another side

| To | Do this |
| --- | --- |
| Turn the scene | Drag it |
| Move it | Drag it with the right mouse button |
| Come closer | Turn the mouse wheel |
| Look straight from one side | Click a face, an edge or a corner of the cube at the top right |
| Go back to the first view | Press the house under the cube |

**Grid** shows or hides the floor, whose squares are one metre wide. A click on an object opens its properties, which [[guides/write/edit-station-objects|Change the station's objects]] explains.

## Put the scene on the Board

A [[reference/blocks/board/view3d|3D view]] block puts the same scene on the Board, among the other instruments. It needs no wire. This is handy for a Board that shows a machine to somebody else: the scene in the middle, and the switches and numbers around it.

## Show your own machine

An object of your own station can look like the real thing: the scene draws parts from STL, OBJ, PLY, GLB and glTF files, which CAD programs export. [[guides/stations/draw-a-cad-part|Draw a CAD part]] shows how, with a pendulum.

## Stations without objects

The *scratchpad*, the station that every new flow starts on, simulates nothing, so its Station page is empty. Some other stations draw their scene in their own code. You can watch it like any other, but you can't click its parts, and **Graph** says *No station objects: this station draws its scene from code*.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| Nothing moves | The flow doesn't drive the objects. Check that wires go into the blocks that stand for them. |
| A box of thin lines stands in place of a part | The file of the part can't be read. The Console says why: [[guides/stations/draw-a-cad-part#troubleshooting\|Draw a CAD part]] has the messages. |
| *3D view unavailable* | The browser or the graphics driver gives no 3D. Turn on hardware acceleration, or update the driver. The flow, the Board and the runs work without it. |

## See also

- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]], [[guides/see-results/use-the-board|Arrange the Board]], [[guides/stations/create-a-station|Create a station]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]]
