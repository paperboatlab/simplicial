# Work in a hub

A [hub](pb:paperboat/concepts/hubs) is a folder that all Paperboat apps share. In it your flows lie beside the stations they need, the results of their runs, and the notes, scripts and models of the same project. The hub keeps earlier versions of every file, and you can let other people in.

You make hubs in the Launcher or in Malachite: [Make a hub](pb:paperboat/guides/hubs/create) shows how.

## Open the hub

Choose {menu}`File > Connect to a hub…`. The Hubs window lists the hubs on your computer. Pick one, and the Simplicial window works in it: its name stands beside the menus, and the mark to the left of the name takes you back to your other hubs.

From a terminal, the same is:

```sh
paperboat app open simplicial ~/Documents/paperboat/Furuta\ Lab
```

{menu}`File > Close hub` leaves it.

## Put the stations beside the flows

A flow finds its station by the way from one file to the other. Keep both in the hub, and that way stays the same on every computer that has the hub:

| Folder | Holds |
| --- | --- |
| `stations` | The packages of your stations: `cart-pole.pst`, `tank.pst` |
| `flows` | The flows made on them: `balance.psf`, `swing-up.psf`, `fill.psf` |
| `runs` | Results you want to keep: `balance.pbr` |

The names are up to you. A station that you write yourself becomes a `.pst` file with [[guides/share/pack-a-station|Pack a station]].

## Find a flow by its station

Press {kbd}`Ctrl O`. In a hub, each station stands in the list with the flows made on it below. At the right you see what the file is that you pick: its station, the version, and where it lies.

![A list with two stations, their flows below them, and a flow with no station.](../../shots/simplicial-organise-open-light.webp)

*In a hub, **Open file…** lists each station (1) with the flows made on it (2). The switch (3) changes to **Folders**, which shows the files where they lie.*

Flows of the scratchpad come first: they need no package. A flow whose station isn't in the hub stands at the end, under **No station**. **Folders** shows the files as they lie on the disk, and **Find…** searches both lists by name.

{kbd}`Enter` opens what is picked. A `.pst` opens as the station's page, a `.psf` on its station.

## Save into the hub

{kbd}`Ctrl S` writes the flow back to its place. {kbd}`Ctrl Shift S` shows the folders of the hub, to choose a place and a name.

If the name is taken, the button says **Replace**. The hub keeps the version that you replace, and you can [go back to it](pb:paperboat/guides/hubs/history) in Malachite.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| **Connect to a hub…** isn't in the menu | Hubs come with Malachite: install it on the **Apps** page of the Launcher. In a browser tab the command is missing too. |
| A flow is under **No station** | Its station isn't in the hub. Put the `.pst` file into it, or [[guides/organise/open-a-flow-on-its-station\|let Simplicial find it]]. |
| A flow from my computer isn't in the list | The list shows the hub only. Bring the flow in with **Import a flow…** on the [[guides/organise/use-the-station-page\|station page]]. |

## See also

- **Topics:** [[guides/share/work-in-a-shared-hub|Work in a shared hub]], [[guides/organise/manage-files|Manage files]]
- **Paperboat:** [Open and close a hub](pb:paperboat/guides/hubs/open), [Share a hub](pb:paperboat/guides/hubs/share), [Go back to an earlier version](pb:paperboat/guides/hubs/history)
