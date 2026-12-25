# Settings

{menu}`File > Settings…`, or {kbd}`Ctrl ,`, opens the settings. What you change applies at once, and there is nothing to save.

| Page | What it has |
| --- | --- |
| **General** | The theme, the size of everything in the window, and how other apps open |
| **Simplicial** | The station, its toolkits, the run defaults and the small map |
| **Hub** | The hub that you work in |
| **Shortcuts** | Every key |

All Paperboat apps share the page **General**, so the theme that you set here is also the theme of Julix. The Paperboat guide explains it: [Settings in every app](pb:paperboat/reference/settings). **Hub** is there only while a hub is open.

## Simplicial

| Row | What it does |
| --- | --- |
| **Station** | Shows the name and the address of the station that this window is on. **Choose a station…** goes to another one |
| **Toolkits** | **Toolkits…** installs and removes [[guides/run/install-toolkits\|toolkits]] |
| **Run defaults** | Shows the run settings of the station, for example *10 s · step 0.01 s · as fast as it can · RK4*. **Run settings…** changes them for the flow that is open |

One setting of this page is a choice of yours, and Simplicial remembers it for every flow:

```reference settings
```

The small map is there in the view **Navigator**. The other two views have no room for it.

What a flow itself needs isn't here. The length of its run, its solver and the layout of its Board are in the flow file, so they go with the flow to another computer.

## Hub

| Row | What it does |
| --- | --- |
| **Hub** | Says which hub is open. **Switch hub…** opens the list of your hubs |
| **Folder** | Says where the hub is on this computer. **Close hub** leaves it, and its files stay |

The hub has settings of its own, such as its name and how long it keeps deleted files. The Paperboat guide shows [where to change them](pb:paperboat/guides/hubs/settings).

## In a shared hub

A guest in a [[guides/share/work-in-a-shared-hub|shared hub]] can change the theme, the size and the small map too. Their choices stay in their own browser and change nothing for the host.

## In a terminal

`paperboat settings set` changes settings without a window. This hides the small map:

```sh
paperboat settings set '{"simplicial.minimap": false}'
```

## See also

- **Topics:** [[guides/run/change-run-settings|Change the run settings]], [[guides/run/install-toolkits|Install a toolkit]]
- **Reference:** [[reference/run-settings|Run settings]], [[reference/shortcuts|Keyboard shortcuts]], [Settings in every app](pb:paperboat/reference/settings)
