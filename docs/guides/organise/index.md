# Organise your work

Open and save flows, find the station a flow belongs to, and keep both in a folder or a hub.

A flow is a file with the ending `.psf`. It doesn't hold its station: it holds the station's name and place, and what you changed. So a flow needs its station to run, and Simplicial looks for it when you open the flow. A station you got from somebody is one file as well, with the ending `.pst`. Keep it beside the flows that use it and everything opens together.

You work in a *folder*, or in a *hub*. A hub is a folder that the Paperboat apps share: notes, scripts, models and flows lie side by side, and you can let other people in. With no flow open, the window shows the *station page*: the station you are on, the flows made on it, and what you opened last.

![A list with two stations, their flows below them, and a flow with no station.](../../shots/simplicial-organise-open-light.webp)

*In a hub, **Open file…** lists each station (1) with the flows made on it (2). The switch (3) changes to **Folders**, which shows the files where they lie.*

## Topics

### Flows and their stations

```toctree hidden
[[guides/organise/open-and-save]]
[[guides/organise/open-a-flow-on-its-station]]
[[guides/organise/use-the-station-page]]
```

- [[guides/organise/open-and-save|Open and save flows]]: keep your flows as files, with what you changed on the station
- [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]]: what to do when the station has moved, is missing or has a new version
- [[guides/organise/use-the-station-page|Use the station page]]: see the flows made on a station, and change to another one

### Folders and hubs

```toctree hidden
[[guides/organise/work-in-a-hub]]
[[guides/organise/manage-files]]
```

- [[guides/organise/work-in-a-hub|Work in a hub]]: keep flows, stations and results in one project that all apps share
- [[guides/organise/manage-files|Manage files]]: find, open and delete the files of a project, and get them back

## Files

| File | Holds |
| --- | --- |
| `.psf` | A flow: blocks, wires, variables, run settings and the layout of the Board |
| `.pst` | A station, packed into one file |
| `.pss` | A subsystem: a group of blocks to use in several flows |
| `.pbr` | The results of a run |

## Related information

- [[concepts/flows-and-stations|Flows and stations]]: why a flow and its station are two files
- [[reference/formats|File formats]]: what is in each of these files
- [Hubs](pb:paperboat/concepts/hubs): what a hub is
