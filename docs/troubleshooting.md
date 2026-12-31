# Troubleshooting

What goes wrong most often in Simplicial, and what to do. When Simplicial shows a message, press **Learn more** on it, or look for its words in [[reference/messages|Messages]].

## Stations

| Problem | Cause and fix |
| --- | --- |
| The first start of a station takes minutes | Paperboat downloads Python or Julia, or the container that compiles C++. This happens once. **Show log** says what the station waits for. |
| A station doesn't start | The waiting page says why. Press **Show log** for the details, put the cause right and press **Retry**. **Open without a station** shows the flow meanwhile. |
| *this Simplicial needs Paperboat … or newer: the paperboatd running here doesn't keep the list of what runs …* | Paperboat is older than Simplicial needs, or its background program still runs from before an update. Update Paperboat, then run `paperboat daemon stop` in a terminal. |
| *the python runtime didn't start: …*, or the same with *julia* | Paperboat couldn't start Python or Julia, so none of the station's code has run. The reason stands at the end of the message. `paperboat runtime list` in a terminal shows what they run with, which is Podman, Docker or your own installation (*native*), and what is wrong with it. Put that right and press **Retry**. |
| *This station waits for you to start it* | It is code that you haven't started before, or that has changed since. Press **Start station** if you trust it: [[concepts/trust-and-starting-stations\|Trust and starting stations]]. |
| *the run's solver integrates it now: delete the word "rk4"* | The object names a solver. Delete the word: [[guides/run/change-run-settings#flows-and-stations-that-choose-a-solver\|Flows and stations that choose a solver]]. |
| *nothing draws "dock", take the line out*, or a C++ station that no longer compiles | The station uses something that older versions had. [[release-notes#what-is-gone-in-0150\|What is gone in 0.15.0]] says what to write in its place. |
| On a Mac, no Python or Julia station starts | Podman needs a virtual machine. Press **Make the machine** on the notification, or run `paperboat runtime machine init` in a terminal, once. |
| A C++ station can't be built | It needs Podman or Docker, which bring the compiler. When the message says that Paperboat is too old, [update Paperboat](pb:paperboat/guides/install/update). |
| *It runs an FMU* | Simplicial doesn't run FMUs. Export the model as a station: [[guides/stations/make-a-station-from-modelica\|Make a station from a Modelica model]]. |
| *Can't find …* in place of the station | The station was moved, or isn't on this computer: [[guides/organise/open-a-flow-on-its-station\|Open a flow on its station]]. |
| Your changed code has no effect | A Python or Julia station takes it with {menu}`Run > Restart station`. A C++ station has to be compiled first: type `paperboat run` and its folder again, or the command that the Console names after a restart. |

## Flows and runs

| Problem | Cause and fix |
| --- | --- |
| **Run** is grey | Point at it to read why. Often the flow is empty, has no station, or has a block that its station doesn't know. |
| Nothing can be moved, wired or deleted | A run is going on, or the flow is an example. Stop the run with {kbd}`Esc`, or [[guides/write/open-an-example\|copy the example]]. |
| Blocks are red and marked *missing* | They come from a toolkit that isn't installed, or the flow was opened without its station. [[guides/run/install-toolkits\|Install the toolkit]], or [[guides/organise/open-a-flow-on-its-station\|choose the station]]. |
| A run fails | The Console names the block and the reason, and for the code of a Python or Julia station the file and the line. A click on the name shows the block. |
| *… may compute otherwise now* | The flow holds settings that its blocks don't have. It runs: check what the named blocks give, then save it. [[guides/run/change-run-settings#flows-and-stations-that-choose-a-solver\|Flows and stations that choose a solver]]. |
| *… is no longer finite. The run stopped at … s.* | A state grew past every number, or became none, first in the block that the message names. Make the clock step smaller, or take RK45. In a block without a state, such as a Gain or a division, look at what it computes. |
| *an algebraic loop through continuous blocks* | Each block in the loop waits for the next one. Put a block with a state into it, such as an Integrator or a Unit delay: [[concepts/sample-times-and-solvers#jumps-and-loops\|Jumps and loops]]. |
| The result looks wild | The clock step may be too large. Run once more with half the step and compare: [[concepts/sample-times-and-solvers\|Sample times and solvers]]. |
| *more than 10 million clock steps* | The run is too long for its step. [[guides/run/change-run-settings\|Change one of the two]]. |
| *out of memory: the run needs more than a station gets; use a larger dt or a shorter duration* | The same, for a run whose samples don't fit into the memory. Make the clock step larger or the length shorter. |
| Keys don't reach the flow | The cursor is in a field, or a dialog is open. {kbd}`Esc`, {kbd}`/` and everything with {kbd}`Ctrl` or {kbd}`Alt` always belong to the window. |

## Results

| Problem | Cause and fix |
| --- | --- |
| The Scope is empty | The run stopped early, or nothing is wired to the Scope. Look at the Console and at the wire. |
| The curve has corners | The samples are far apart. Take a smaller clock step, or a higher **Refine** with RK45. |
| **Save results…** is grey | There was no run, a run is going on, or no folder is open. |
| A signal isn't in the results file | A run records what goes into a monitor block. Wire the signal to a Scope and run again. |
| *3D view unavailable* | The browser or the graphics driver gives no 3D. Turn on hardware acceleration, or update the driver. The Flow, the Board and the runs work without it. |
| A box of thin lines stands in place of a part | The window can't read the part's file, such as an STL file. The Console names the file and the reason. [[guides/stations/draw-a-cad-part#troubleshooting\|Draw a CAD part]] has each message and what to do. |

## Files and toolkits

| Problem | Cause and fix |
| --- | --- |
| Saving downloads a file | You use Simplicial in a browser tab, which can't write into your folders. Open a hub, or use the Paperboat window. |
| A flow or another file is gone | Look into the trash: open {menu}`⋮` at the top of **Show files** and choose **Trash…**. [[guides/organise/manage-files#get-back-what-you-deleted\|Get back what you deleted]] shows how. |
| *A file is written only in the folder or hub this window has open* | The window has moved to another folder. Open the folder of the flow with {menu}`File > Open folder…`, then save again. |
| *This flow changed on disk. Save a copy or reopen it.* | Another window or program has written the file since you opened it. Keep your version under another name with {kbd}`Ctrl Shift S`, or open the file again to have the other one. |
| A block can't find its data file | It reads files only in the folder or hub that is open. Open the folder with the file, and give the path from there. |
| A toolkit can't be installed: *CMake or a compiler is missing* | This toolkit is built on your computer. Run the command in the message, then `paperboat package doctor --fix`. |
| New blocks aren't there after an installation | The station hasn't started again yet: it waits for the runs to end. If it still has the old blocks after that, choose {menu}`Run > Restart station`. |
| In a shared hub, a station says *Can't start* | Only C++ stations start for guests. The host runs the flows of a Python or Julia station: [[guides/share/work-in-a-shared-hub\|Work in a shared hub]]. |

## If nothing helps

1. Restart the station with {menu}`Run > Restart station`. When the window itself doesn't react, or says *Simplicial stopped*, press **Reload**, or start Simplicial again from the Launcher. What you have saved stays as it is.
2. Look at what Simplicial wrote while it ran. In a terminal, `paperboat session list` names the sessions, and `paperboat session logs simplicial-30471` shows the log of the one with that name, until you press {kbd}`Ctrl C`.
3. For a report, choose {menu}`Help > About Simplicial` and press **Copy version info**. The link **report an issue** in the same window leads to the place where we read it.

## See also

- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]], [[guides/stations/check-a-station|Check a station]]
- **Reference:** [[reference/messages|Messages]], [System requirements](pb:paperboat/reference/requirements), [Troubleshooting for all of Paperboat](pb:paperboat/troubleshooting)
