# Save results to a file

A results file keeps the signals of a run, and with them everything that led to them: the flow as it ran, its variables and its run settings. Save one when you want to compare a run with a later one, work on the numbers in another program, or play a signal back into a flow. The file ends in `.pbr`, and other apps and programs can read it, too. Saving from the window goes through Paperboat, so it has to be running. A run doesn't need it.

![A dialog with the name of a file, switches for what it holds, and the key Save.](../../shots/simplicial-save-results-light.webp)

*Simplicial suggests the folder `runs` and the name of the flow.*

## Save a run

After a run, choose {menu}`Run > Save results…` or press {kbd}`Ctrl Alt S`. The dialog has a name for the file (1), inside the folder or hub of your window, and these rows:

| Row | What it does |
| --- | --- |
| **Every monitor** (2) | Saves the signals of all Scopes, Graphs, Displays and To series blocks. Switch it off to choose some of them |
| **Parameters** (3) | Adds the variables of the flow and the properties of the station's objects |
| **Carries** (4) | Says what every file holds: the flow as it ran, the run settings, the version of Simplicial and the time of the run |

Press **Save**. Simplicial makes the folder `runs` if it isn't there, and asks before it replaces a file.

## Save the part you see in a Scope

A long run often has one interesting second. [[guides/see-results/plot-with-the-scope|Zoom in]] on it in the Scope, and choose **Save results…** in the menu {menu}`⋯` of the Scope. The dialog opens with this Scope chosen, and with one more row, **Only the visible range**, which names the times on the screen. Switch it on to save this part alone.

## Save every run by itself

A [[reference/blocks/base/to_series|To series]] block writes its signal to a file at the end of each run, without a question. You give it the name of the file in `file`. [[guides/see-results/record-and-play-signals|Record and play back signals]] shows it.

In a terminal, `--results` saves the whole run:

```sh
paperboat run motor-speed.psf --results runs/motor-speed.pbr
```

## Use the file

In the file, a signal has the name of the block that recorded it, and of the input when the block has several. A Scope that you added in the window has the name `scope-1`. In the flow file of this guide it is called `speed`, and the speed of the motor goes into its second input: that signal is `speed.b`. This is how you get at it:

| Where | How |
| --- | --- |
| Another flow | A [[reference/blocks/base/from_series\|From series]] block plays a signal of the file |
| A note in [Malachite](pb:malachite/index) | `![[runs/motor-speed.pbr]]` draws the first three signals of the file, and you choose others in the plot, see [Show a results file](pb:malachite/guides/see-results/show-a-results-file) |
| Julia, in [Julix](pb:julix/index) or in a cell of a note | `load_results("runs/motor-speed.pbr")["speed.b"]`, see [Save results](pb:julix/guides/share/save-results) in the Julix guide |
| Python | The module `paperboat.results`, see [Results in Python and C++](pb:paperboat/develop/results) |
| A spreadsheet or MATLAB | `paperboat pbr export` makes a CSV or a MAT file of it, see [Work with results files](pb:paperboat/guides/terminal/check-results) |

The file is a zip with a table of numbers in it, so any program that reads CSV can use it, also without Paperboat.

Keys, tokens and passwords are written as `[removed]` where something gives them away: the word `password=` before them, for example, or the name of a variable, such as `api_token`. A password that nothing gives away stays, and a simple one, such as a word without digits, can stay in a signal that shows it: [[reference/formats#results-files|File formats]] has the whole rule. A file from an earlier version of Simplicial may still hold all of them. When your flow has a password in it, look through the file before you share it.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| **Save results…** is grey | Point at it to read why. Either there was no run yet, or a run is going on, or the window has no folder: choose {menu}`File > Open folder…` first. |
| *Paperboat's results service doesn't answer: start or update Paperboat, then save again* | The window saves through Paperboat. The run's results are still kept: start or update Paperboat, and save again. |
| *Update Paperboat to save the results of this station's runs* | Paperboat runs this station with an engine older than your Simplicial. [Update it](pb:paperboat/guides/install/update), start the station again and run the flow. |
| *This run's results weren't kept* | They couldn't be written, for example because the disk is full. The Console says why. |
| *This run's results aren't kept any more* | Simplicial keeps a run as long as a window shows it, and the last three of all others. Run the flow again. |
| *A results file's name ends in .pbr* | Add the ending to the name. |
| A signal is missing | A run records what goes into a monitor block. Wire the signal to a Scope or a To series block, and run again. |

## See also

- **Topics:** [[guides/see-results/record-and-play-signals|Record and play back signals]], [[guides/run/run-from-the-command-line|Run a flow from the terminal]]
- **Concepts:** [[concepts/runs-and-results|Runs and results]]
- **Reference:** [[reference/formats|File formats]]
