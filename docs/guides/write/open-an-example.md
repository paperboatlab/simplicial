# Open an example

Use this to see a finished flow, or to start from one.

> [!note] Picture: simplicial-open-an-example-banner
> **Shows:** an example's window: the flow, and the banner that says it can't be changed.
> **State:** the example 01 Smart Thermostat opened with Ctrl K, its station started, not run yet; the Flow page in Navigator.
> **Labels:** 1 the banner, 2 Copy to a folder…
> **Crop:** the Flow panel with the banner above it.
> **Alt:** A flow of six blocks with a banner above it: This example is read-only.
> **Caption:** An example opens read-only. **Copy to a folder…** gives you a copy to change.

1. Press {kbd}`Ctrl K`.
2. Type `example`.
3. Choose **Open example:** and the example's name.
4. Press {kbd}`Ctrl R` to run it.
5. To change it, press **copy it to** *folder* in the line at the top.

The copy opens in a new window, and it is yours to edit.

While an example is read-only, its Flow, Station page and Variables do not change, **Save** and **Save as…** are off, and it is not added to Recent. A run works as usual. The examples of Simplicial are a smart thermostat, a cart-pole, a low poly island, a cocktail barista, a rover lander, a robot pick-and-place, an airfoil CFD, an air hockey tracker, a modular synth and a train pantograph.

## Variations

- From a terminal, `paperboat example list --app simplicial` lists the examples.
- An example from a package you have not installed is listed under **Examples in packages to install**. Opening it offers **Install and open**.
- An example from a package shows the package's name beside it. To list the ones you could install: `paperboat example list --app simplicial --index`.
- A C++ example builds in `$PAPERBOAT_HOME/cache/simplicial/examples`, not in its own folder. An example's hub is not listed among your hubs.

## If it doesn't work

- The list is empty: examples come from Paperboat. Check that Paperboat is installed.
- An example will not save: it is read-only. Copy it first.
- A write by the station's code fails with *is read-only: it is an example; copy it to change it*: copy the example.

## See also

- [[guides/organise/open-and-save]]
- [[reference/interface]]
