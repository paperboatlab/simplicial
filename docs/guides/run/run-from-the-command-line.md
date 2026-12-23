# Run a flow from the terminal

Use this to run a saved flow without the window, in a script.

1. Save the flow.
2. Run `paperboat run flows/motor-step.psf --results runs/motor-step.pbr`.
3. Read the line it prints: how the run ended, and the file's path.

The results file holds every sample. The exit code is 0 when the run is done and 1 when it failed.

## Variations

- `paperboat open flows/motor-step.psf --run --results runs/motor-step.pbr` does the same.
- `--verbose` prints every message of the station.
- `paperboat run <station>` runs a station's starting flow. See [[reference/commands]] for `--time` and `--var`.
- In Julia, `load_results` reads the file.
- The file is a zip, written when the run ends. The samples go to the file, not to the screen. A file that cannot be written makes the command exit with 1.

## If it doesn't work

- The path is printed for a failed run too; its file holds the log.
- The command says a station is not started: see [[concepts/trust-and-starting-stations]].

## See also

- [[reference/commands]]
- [[guides/see-results/save-results]]
