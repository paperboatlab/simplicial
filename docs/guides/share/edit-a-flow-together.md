# Edit a flow together

Two people can build one flow at the same time. Blocks, wires, variables and the layout of the Board reach the other person as you change them, and are saved by themselves. It works the same between two windows of your own.

![A flow of five blocks. The PID has a coloured outline with the name Mei, and Mei's disc stands in the bar.](../../shots/simplicial-share-together-light.webp)

*Tomas sees who is here (1), that the flow is live (2), and that Mei has selected the PID (3).*

## With others in a shared hub

Open a saved flow of a [[guides/share/work-in-a-shared-hub|shared hub]], as a guest at its address or, as the host, in your own window. It is live from the start: the head of the Flow panel says **Live · saved**, and every change goes to the others and into the file. A guest can't change a flow of a hub that lies inside the shared one.

You see the pointers of the others on the canvas, with their names, and a coloured outline round the blocks they have selected. When Mei types 0.3 into the **kp** of the PID and presses {kbd}`Enter`, the number under the block changes in the window of Tomas too.

You don't have to take turns. If Mei sets **kp** while Tomas sets **ki** of the same PID, or moves it, all the changes stay. [[guides/write/group-blocks|Groups and subsystems]] go to the others like blocks: you can make one, take it apart, or type a value on its card.

## In two windows of your own

The two windows can also be yours. Build the flow in one, and put the other on a second screen in **Lookout**, where the Board fills the window.

1. Save the flow in a [[guides/organise/work-in-a-hub|hub]], and open it from there in both windows.
2. Press **Edit live** at the top of the Flow panel, in both windows.

The key now says **Live · saved**. Rest the pointer on it to read how many windows are connected. A run that you start in one window is drawn in both.

A live flow also takes what another program writes into its file. When a script of yours sets a new **ki** there, the number changes in both windows, and what you are typing stays.

## What stays your own

- **The view.** Your zoom, your selection and the page you look at.
- **Undo.** {kbd}`Ctrl Z` takes back your own changes and leaves those of the others.
- **The run settings.** The length of a run, its speed and its solver count for the runs you start, and don't go into the shared file. If you change them, a dot beside the flow's name says that something isn't saved. **Save as…** keeps them, in a copy.

## Troubleshooting

| What you read | Cause and fix |
| --- | --- |
| **Live conflict** | Two of you changed the same value at the same moment, or another program changed the station or the run settings in the file. Press the words, and choose **Download draft** to keep your version. Then open the flow again. |
| *Moved to the trash* above the flow | Somebody has deleted its file. **Restore** brings it back for everybody: [[guides/organise/manage-files#delete-a-file-that-somebody-else-has-open\|Delete a file that somebody else has open]]. |
| **Not saved · retrying** | The connection is gone. Go on working, and leave the tab open. Your changes are sent when it is back. |
| **Recover live draft** in place of **Edit live** | The page was loaded again before your last changes were saved. Press the key to get them back. |
| *Save this flow and stop any run before joining.* | **Edit live** needs a saved flow and no run going on. While you share a hub, your window joins by itself once both are so. |
| *This flow is being edited live. Save a copy, or open it again without saving and choose Edit live.* | You changed the flow in a window that hasn't joined, and it can't be saved there while others edit it. Keep your changes under another name with {kbd}`Ctrl Shift S`. To join, open the flow again and choose **Don't save**. In your own window it joins by itself while you share the hub; else press **Edit live**. |
| **Edit live** isn't there | The flow isn't saved yet, or it doesn't lie in the hub that the window has open. |

## See also

- **Topics:** [[guides/share/work-in-a-shared-hub|Work in a shared hub]], [[guides/organise/open-and-save|Open and save flows]], [[guides/write/group-blocks|Group blocks]]
- **Paperboat:** [History of a hub](pb:paperboat/guides/hubs/history)
