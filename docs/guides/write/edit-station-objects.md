# Edit station objects

Use this to change what is simulated: a mass, a length, a link between two objects.

1. Press {kbd}`Alt 1` to show the Station.
2. Click an object.
3. Change its properties in the panel that opens.
4. Choose the object for each link slot, or **none**.
5. Run the flow.

The view shows the new values. A changed property has a dot; the flow keeps the change, not the station.

> [!note] Screenshot placeholder: simplicial-edit-station-objects-properties
> **Shows:** the Station panel in 3D with an object's properties open.
>
> **State:** the Cart-Pole example, copied; one property changed.
>
> **Label:** 1 3D and Graph, 2 the properties, 3 the changed dot.
>
> **Crop:** the Station panel. Light and dark.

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
