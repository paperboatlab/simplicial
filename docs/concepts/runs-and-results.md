# Runs and results

By default a run goes as fast as it can and is then replayed: you watch it at any speed, and scrub. A run is paced in real time only when you choose a speed, or when something must be worked or heard as it goes.

Every run keeps its results. The engine writes them as the run goes into its cache, `<PAPERBOAT_HOME>/cache/simplicial/runs/`, and keeps the last three. A run that stops on a crash leaves a file that reads up to where it stopped. The file holds every sample the monitors took, not the thinned points drawn on screen.

**Save results…** copies what you choose to a file you keep. The replay, in contrast, lives only in the window.

Random blocks with seed 0 draw a seed, and the results record it: give it to the block and the same numbers come again. A station's module computes the same numbers on every computer.

## See also

- [[guides/see-results/save-results]]
- [[guides/run/run-and-replay]]
- [[reference/formats]]
