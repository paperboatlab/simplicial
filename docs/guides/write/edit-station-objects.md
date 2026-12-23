# Change the station's objects

Use this to change what is simulated: a mass, a length, a link between two objects.

1. Press {kbd}`Alt 1` to show the Station.
2. Click an object.
3. Change its properties in the panel that opens.
4. Choose the object for each link slot, or **none**.
5. Run the flow.

The view shows the new values. A changed property has a dot; the flow keeps the change, not the station.

> [!note] Picture: simplicial-edit-station-objects-properties
> **Shows:** the Station page in 3D with the properties of the cart-pole open.
> **State:** the example 02 Cart-Pole copied to a folder; the cart clicked in the 3D view; `pole_length` changed, so that its dot shows.
> **Labels:** 1 3D and Graph, 2 the properties of the object, 3 the dot of a changed property
> **Crop:** the Station panel.
> **Alt:** A cart with its pole in 3D and a card with the properties of the cart-pole.
> **Caption:** Click an object to see its properties. A dot marks what your flow changed.

## Variations

- The **Graph** view shows objects and their links. Drag objects there, draw a link by dragging between them and delete a link like a wire.
- Press a property's dot to put the station's value back.
- Click the empty scene to close the properties.

## If it doesn't work

- *No station objects: this station draws its scene from code*: there is nothing to edit.
- The page is greyed: the window has no station. See [[guides/organise/open-a-flow-on-its-station]].
- The 3D view asks you to turn on hardware acceleration: the Flow, the Board and runs still work.

## See also

- [[concepts/flows-and-stations]]
- [[reference/interface]]
