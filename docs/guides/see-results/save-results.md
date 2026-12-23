# Save results

Use this to keep a run's samples.

1. Run the flow.
2. Choose {menu}`Run > Save results…`.
3. Name the file, ending in `.pbr`.
4. Choose what it holds.
5. Press **Save**.

The `.pbr` file is in your folder or hub.

> [!note] Screenshot placeholder: simplicial-save-results
> **Shows:** the Save results dialog.
>
> **State:** after a run of the getting-started flow.
>
> **Label:** 1 Name, 2 what it holds, 3 the Carries line, 4 Save.
>
> **Crop:** the dialog. Light and dark.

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
