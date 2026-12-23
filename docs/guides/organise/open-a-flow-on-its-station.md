# Open a flow on its station

A flow remembers its station. Use this when Simplicial asks about it.

1. Open the flow.
2. If it belongs to another station, choose **Switch** or **New window**.
3. If the station is not found, choose **Find the station…** and pick its `.pst`.
4. If changes no longer fit, choose **Review** and keep or remove each one.
5. Save the flow.

The flow runs on its station.

> [!note] Picture: simplicial-open-a-flow-on-its-station-not-found
> **Shows:** the question that comes when the station of a flow can't be found.
> **State:** the hub **Furuta Lab** with `swing-up.psf`, a flow of the station cart-pole, whose `cart-pole.pst` was moved out of the hub; the flow opened.
> **Labels:** 1 the places Simplicial looked in, 2 Find the station…, 3 Open without a station
> **Crop:** the dialog.
> **Alt:** A dialog that says Can't find cart-pole, with a list of places and three keys.
> **Caption:** Simplicial says where it looked for the station and lets you find it.

## Variations

- The station is looked for at the flow's path, then by name in the hub, among your installed stations and among running ones. The exact version comes first, then the newest.
- **Open without a station** shows the flow read-only. Nothing runs.
- A station found elsewhere marks the flow changed. **Save** keeps the new place.
- Another version of the station, or a changed one, gives a warning.
- Picking a `.pst` opens its station on its starting flow, as a new flow.
- A flow saved in another hub or folder than its station's finds the station by name next time.
- Changes and blocks that no longer fit stay in the file, unused. The bell keeps the warnings and their keys.

## If it doesn't work

- The station does not start: the wait screen says why, with **Show log**, **Retry** and **Open without a station**.
- The station calls itself another name than the flow says: **Open on this station**, or **Cancel**.
- *This station waits for you to start it*: see [[concepts/trust-and-starting-stations]].

## See also

- [[concepts/flows-and-stations]]
- [[reference/interface]]
- [[troubleshooting]]
