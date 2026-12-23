# Plot with the Scope

Use this to study signals over time.

1. Add a **Scope** block and wire signals into it.
2. Set `inputs` for more than two signals (up to 26).
3. Run the flow.
4. Click the Scope, press {kbd}`Z` and drag a box to zoom. Press {kbd}`Z` again to pan by dragging.
5. Press {kbd}`C` for two cursors.
6. Press {kbd}`A` to fit again.

The Scope shows each signal against time, with the cursors' differences.

> [!note] Screenshot placeholder: simplicial-plot-with-the-scope-cursors
> **Shows:** a Scope with two traces and two cursors.
>
> **State:** the getting-started flow, run once, cursors on.
>
> **Label:** 1 cursors, 2 their differences, 3 the + tap, 4 the ⋯ menu.
>
> **Crop:** the Scope. Light and dark.

## Variations

- Modes: time, **xy** (one signal against another) and **fft**.
- **+** taps another output without a new wire.
- Tracking: **Span** keeps a window (10 s by default); **squishing** fits the whole run.
- **⋯ > Export**: CSV, MAT, a picture as PNG or SVG, **Copy picture**, or **Save results…**.
- All keys are in [[reference/shortcuts]].

## If it doesn't work

- The plot is empty: run the flow, and check the wire.
- A vector wire draws one trace per element.

## See also

- [[guides/see-results/save-results]]
- [[guides/see-results/use-the-board]]
