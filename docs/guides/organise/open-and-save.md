# Open and save flows

A flow is one file with the ending `.psf`. It holds the blocks and wires, the variables, the run settings, the layout of the Board, and what you changed on the station. You save it in the folder of your project, and open it from there the next day.

## Choose a folder

Simplicial works in one folder at a time. Press {kbd}`Ctrl Shift O` and choose the folder of your project. Its name now stands beside the menus, and what you save goes into it.

Opening a file has the same effect: the folder that holds the file becomes the one you work in. A [hub](pb:paperboat/concepts/hubs) is such a folder too, one that the Paperboat apps and other people can share. [[guides/organise/work-in-a-hub|Work in a hub]] shows what it adds.

When the folder is itself a [[guides/stations/create-a-station|station]], with a `station.toml` in it, the window goes to this station too.

## Make a flow

Press {kbd}`Ctrl N`. The new flow begins with the starting flow of its [[concepts/flows-and-stations|station]]. On the scratchpad that is a **Sine** wired to a **Graph**; on a station such as the cart-pole it is the whole control loop, ready to run.

The flow is called `untitled.psf` until you save it.

## Save it

Press {kbd}`Ctrl S`. The first time, Simplicial asks for a name and a place; from then on it writes to the same file. A dot beside the name at the top of the Flow says that something has changed since:

| At the top of the Flow | Means |
| --- | --- |
| `motor-speed.psf` | Everything is saved |
| `motor-speed.psf` ● | You changed something |

{kbd}`Ctrl Shift S` saves under another name. Use it before you try something: save `motor-speed.psf` as `motor-speed-fast.psf`, change the gains there, and the flow that worked is still as it was.

The results of a run aren't part of the flow. [[guides/see-results/save-results|Save results to a file]] keeps those.

## Open a flow

| To open | Do this |
| --- | --- |
| A flow in the folder or hub | Press {kbd}`Ctrl O`, or {kbd}`Ctrl Shift E` to see all files |
| What you had open lately | Choose it in {menu}`File > Open recent` |
| A flow, from a terminal | Type `paperboat open motor-speed.psf` |

**Open recent** is one list for all Paperboat apps, so **Clear recent** at its end empties it for all of them.

A flow opens together with its station. When the window has another station, or the flow's own station has gone, Simplicial asks what to do: see [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]].

{menu}`File > Close file` closes the flow. The window then shows the [[guides/organise/use-the-station-page|station page]], with the other flows made on this station.

## Get back what you didn't save

Before a flow with unsaved changes is closed or replaced, Simplicial asks: **Save**, **Don't save** or **Cancel**. It asks when you:

- choose {menu}`File > New flow`, {menu}`File > Close file` or {menu}`File > Close folder`
- open another flow, folder or hub
- go to another station
- sign out of a shared hub, or let the Launcher take the window to another hub
- close the window, or quit the Launcher

As the window closes, the question names the flow: *Save changes to controller.psf?* On a flow that was never saved, **Save** first asks for its name and place. When the flow can't be written, the window stays open and the question says why. When Simplicial runs in a tab of a browser, the browser shows a warning of its own, which names no file.

A flow that you [[guides/share/edit-a-flow-together|edit live]] goes into its file as you work, so there is nothing to ask about. A change that stays your own, to the run settings, is still asked about.

After **Don't save** at closing, your changes are still kept, as they are after a crash or a power cut. Open the folder again, and the window asks *Restore your last session?* with the name of the flow. **Restore** brings the changes back, unsaved, so that you can look at them first. **Discard** drops them, and **Not now** asks again next time. They wait for up to 90 days.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| Saving downloads a file, and opening asks for a path | You use Simplicial in a browser tab, which can't show the computer's folders. Open a hub, or use the Paperboat window. |
| {kbd}`Ctrl N` and {kbd}`Ctrl W` open and close browser tabs | In a browser tab these keys belong to the browser. Use the **File** menu. |
| *A file is written only in the folder or hub this window has open* | The window has moved to another folder. Open the flow's folder with {menu}`File > Open folder…`, then save again. |
| *This flow changed on disk. Save a copy or reopen it.* | Another window or program has written the file since you opened it, and Simplicial doesn't save over that. Keep your version under another name with {kbd}`Ctrl Shift S`, or open the file again to have the other one. In a hub, two windows can also [[guides/share/edit-a-flow-together\|edit the flow live]]. |
| *This flow is being edited live. Save a copy, or open it again without saving and choose Edit live.* | Another window has the flow open with **Edit live**, and what is changed there goes into the file at once. Keep your version under another name with {kbd}`Ctrl Shift S`, or [[guides/share/edit-a-flow-together#troubleshooting\|join the others]]. |

## See also

- **Topics:** [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]], [[guides/organise/manage-files|Manage files]], [[guides/run/run-from-the-command-line|Run a flow from the terminal]]
- **Reference:** [[reference/formats|File formats]], [[reference/shortcuts|Keyboard shortcuts]]
- **Paperboat:** [Open your work](pb:paperboat/guides/organise/open-work)
