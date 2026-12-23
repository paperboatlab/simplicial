# Record and play signals

Use this to take a signal from one run, or from another app, into a flow.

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
- [[reference/blocks]]
- [[with-other-apps]]
