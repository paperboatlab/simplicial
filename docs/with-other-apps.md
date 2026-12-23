# Work with other apps

What Simplicial takes from and gives to the other Paperboat apps. What all apps share, such as hubs, packages and settings, is in the [Paperboat guide](pb:paperboat/index).

## Paperboat and the Launcher

**Takes:** the app's install, hubs, packages, toolkits from the indexes, and the runtimes of Python and Julia stations. {menu}`Run > Manage runtimes…` opens the Launcher's runtimes page.

**Gives:** packages of subsystems, `.pst` station packages and results files. A package or toolkit installed or removed while a station runs is announced, with **Restart station**.

{kbd}`Alt A` switches app, and {menu}`Settings > General` says whether another app opens in this window or a new one.

## Julix

**Takes:** the variables of a running Julix session, shown under **From Julix** in the Variables card, read-only. Numbers, booleans, text and matrices up to 4096 values can be bound to a setting; a name the flow has itself wins. They go when Julix closes or its session restarts, and are never saved in the flow.

The values are those at the end of Julix's last run; a run in Simplicial takes the value Julix has then. A vector arrives as a matrix of one column. A larger array says so and has no value to use. A name the flow defines greys the Julix row. With several Julix windows, the latest run's value of a name wins. The variables show with no station running, and a station started later has them at once. Also series a flow plays with **From series**.

**Gives:** results files (`.pbr`). In Julia, `load_results` (JulixBase) reads them. See [Julix](pb:julix/with-other-apps).

## Articula

**Takes:** stations (`.pst`) that Articula makes from Modelica models, and in **Start in Simplicial** a model run on its starting flow. See [Export a station](pb:articula/guides/share/export-a-station).

**Gives:** nothing to Articula.

## Malachite

**Takes:** hubs. **Connect to a hub…** and a shared hub work in Simplicial; Malachite keeps the hub's history and settings.

**Gives:** flows and stations in the hub that notes can show.

## Cell integration

A note in Malachite can embed a Simplicial file:

| File | What the note shows |
| --- | --- |
| `.psf`, `.pss` | the blocks and wires, read-only; `#part` shows one group, subsystem or story |
| `.pst` | the station's name, version, objects, toolkits and starting flow |

**Open in Simplicial** edits or runs it. See [Embeds](pb:malachite/reference/embeds). Values computed by cells reach Simplicial through results files that **From series** plays, or through Julix's variables.

## See also

- [[guides/organise/work-in-a-hub]]
- [[guides/see-results/record-and-play-signals]]
