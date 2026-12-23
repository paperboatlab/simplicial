# Record and play back signals

Use this to take a signal from one run, or from another app, into a flow.

> [!note] Picture: simplicial-record-and-play-signals-card
> **Shows:** the card of a From series block with the signals of its file, and the block with the shape of the signal.
> **State:** `play-speed.psf` (beside this page) with `speed.pbr` written by `record-speed.psf`; the From series block's card open; the signal `speed` chosen.
> **Labels:** 1 the file, 2 its signals, 3 the shape of the signal on the block
> **Crop:** the block and its card.
> **Alt:** A From series block with a small curve on it, and its card with a list of signals.
> **Caption:** The card lists the signals of the file. The block draws the one you choose.

1. Add a **To series** block to the flow that makes the signal.
2. Give it a name and, in `file`, a `.pbr` file.
3. Run the flow.
4. In the other flow, add a **From series** block.
5. Choose the file and the signal in its card.
6. Run.

**From series** puts the recorded signal on its wire.

## Variations

- The card shows the file's signals and the first three elements of the one chosen. Files over 20 MiB, or outside the hub or folder, are not previewed.
- `interpolation` follows the series, or is linear or hold. `before` and `after` say what happens outside the samples; `after` can also repeat. `offset` moves the start.
- `every` keeps every n-th sample; `limit` keeps only the last ones.

## If it doesn't work

- The run fails naming the block: the file has no such signal, or it has another number of elements.

## See also

- [[guides/see-results/save-results]]
- [[reference/blocks/base/from_series|From series]], [[reference/blocks/base/to_series|To series]]
- [[with-other-apps]]
