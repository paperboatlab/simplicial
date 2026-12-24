# Change the station's objects

A station can have *objects*: the things it simulates, such as a cart with a pole, a tank or a spring. Each has properties with units, for example masses, lengths and start values, and you change them on the Station page without touching the station's code. The change belongs to your flow. The station, and other flows on it, stay as they are.

This page uses a copy of the example 02 Cart-Pole. [[guides/write/open-an-example|Open an example]] shows how to make one.

> [!note] Picture: simplicial-edit-station-objects-properties
> **Shows:** the Station page in 3D, with the properties of the cart-pole open.
> **State:** a copy of the example 02 Cart-Pole on its own station, the view Navigator, the page Station in 3D; the cart clicked and `theta0` set to `0.3`, so that the pole leans to the right and the property has its dot.
> **Labels:** 1 3D and Graph, 2 the properties of the object, 3 the dot of a changed property, 4 Show
> **Crop:** the Station panel.
> **Alt:** A cart with a leaning pole on a rail in 3D, and a card with six properties of the cart-pole, one marked with a dot.
> **Caption:** A click on the cart opens its properties (2). The dot (3) marks what your flow changed.

## Change a property

1. Press {kbd}`Alt 1` to show the Station page.
2. Click the cart. A card with its properties opens.
3. Set `theta0`, the angle at which the pole starts, to `0.3`.

The pole in the view leans further at once. Run the flow with {kbd}`Ctrl R`: to catch the pole, the cart now runs 0.90 m to the side, where the 0.12 rad of the example needed 0.34 m.

![[guides/write/cart-start.csv]]

*Where the cart is, in metres, for the two start angles.*

With `theta0` at `0.6` the rail is too short: after 0.8 s the cart hits its end, and the pole falls over.

A dot beside a property says that your flow changed it. Point at the dot to read the station's own value, and press it to go back to that value.

The field of `pole_length` shows a name, because the property takes its value from a [[guides/write/use-variables|variable]]. Change it under **Variables**, where the blocks of the flow can use it too. You can give any property a variable in the same way as a param of a block.

At the foot of the card is the block that stands for the object on the Flow. Its ports are how the wires reach the object: here `force` goes in, and the position and angle come out. **Show** takes you to it. A click on the empty scene closes the card.

## Edit objects as cards

Press **Graph** at the top right of the page to see the objects as cards instead of a scene. The properties are on the cards, and you edit them there. This helps when an object is small or hidden in 3D, and it works on a computer that can't draw 3D.

## Join objects

Some objects act on others. A spring, for example, needs to know what is at its two ends, and a joint which two parts it holds together. Such an object has *link slots*, which stand at the left of its card in the Graph view.

- To fill a slot, draw a wire from the **body** of one object to the slot of the other.
- To empty it, click the wire and press {kbd}`Backspace`.

In 3D the same slots are lists at the end of the properties: choose an object, or **none**. Which objects there are and which slots they have is given by the code of the station. [[guides/stations/write-a-cpp-station|Write a station in C++]] shows how to make your own.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| The fields are grey | A run is going on, or the flow is an example. Wait for the end of the run, or [[guides/write/open-an-example\|make a copy]] |
| *No station objects: this station draws its scene from code* | The station has nothing to change here. Look for its settings under **Variables** and in its blocks |
| The page looks empty, though its head says *1 object* | Press **3D** and then **Graph**. The objects come to the middle |
| *3D view unavailable* | The browser or the graphics driver gives no 3D. Turn on hardware acceleration, or use **Graph** |

## See also

- **Topics:** [[guides/write/use-variables|Use variables]], [[guides/see-results/watch-the-station|Watch the station]], [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]]
- **Reference:** [[reference/interface|Interface]]
