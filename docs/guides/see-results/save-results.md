# Save results to a file

Use this to keep a run's samples.

1. Run the flow.
2. Choose {menu}`Run > Save results…`.
3. Name the file, ending in `.pbr`.
4. Choose what it holds.
5. Press **Save**.

The `.pbr` file is in your folder or hub.

> [!note] Picture: simplicial-save-results
> **Shows:** the Save results dialog with every monitor chosen.
> **State:** `motor-speed.psf` in a folder, run once; {menu}`Run > Save results…` open; the name `runs/motor-speed.pbr` as it is offered.
> **Labels:** 1 the file, 2 the signals it holds, 3 what it carries with them
> **Crop:** the dialog.
> **Alt:** A dialog with the name of a file, a list of what it holds and the key Save.
> **Caption:** The file holds the signals of the run and what is needed to repeat it.

## Variations

- **Every monitor**, or only those you choose. **Parameters** adds the flow's variables and the station's properties.
- **Only the visible range** saves what a Scope shows.
- A **To series** block names a signal in the results, and can write its own file.
- Unzipped, each table opens in a spreadsheet. In Julia, `load_results` reads the file.

## If it doesn't work

- *Run the flow first*, or *This run's results weren't kept*: run again.
- *Open a folder or hub to save into*.
- *A results file's name ends in .pbr*: change the name.

## See also

- [[concepts/runs-and-results]]
- [[reference/formats]]
- [[guides/see-results/record-and-play-signals]]
