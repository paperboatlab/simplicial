# Trust and starting stations

A station is a program, and a program can do anything your account can do. This page explains when Simplicial starts one without asking, when it waits for you, and what that means for flows you get from others.

## Why a station waits

You open a flow to look at it. If its station started at once, looking at a flow from somebody else would already run their code on your computer. So a flow opens, and its blocks show, but a station that Simplicial doesn't know yet stays off. The window says so and has the key **Start station**. {kbd}`Ctrl R` starts the station too, and then runs the flow. When you open the folder of such a station, a notification says that it waits, and has the same key.

![A page that says This station waits for you to start it, with the key Start station.](../shots/simplicial-trust-and-starting-stations-wait-light.webp)

*A station with code that you never started here waits until you say so.*

Your start is the answer to one question: do you trust this code? Simplicial remembers it, together with a fingerprint of the station's files. From then on the station starts by itself, as long as nothing in it changed.

## When it asks again

When a file that decides what the station does is different from the last time you started it, the station waits again, and the message names the file. After you edit your own station that is a moment's work: press **Start station**. When you didn't change anything, it is worth a look, because somebody or something else did.

| What the station is | Starts by itself |
| --- | --- |
| A folder with Python or Julia code | When no file in it changed since you started it. Flows, subsystems and results don't count, so saving your work never makes it wait |
| A folder with C++ code | When its sources, its descriptor and its settings are as you started them |
| A C++ station that runs *natively*, as a program of its own | Never: it waits each time |
| A packed C++ station (`.pst`), which holds a module | Yes |
| A packed Python or Julia station | Like a folder: once you started it, and as long as nothing changed |
| The examples of Paperboat | Yes |

A link in the folder that leads out of it makes the station wait each time, because what it points to can change without the folder changing.

A package with a module may start by itself because of how it runs. Its code is a WebAssembly module, a program in a box: it sees the files of its own station and nothing else of your computer.

A start in the terminal, with `paperboat run` or `paperboat open`, counts as yours.

## Who a running station answers

A station answers the programs of the user it runs as. Another user of the same computer can't watch it or send it a run, and gets *This Simplicial belongs to another user of this computer.* A station that you start with `sudo` answers you too. On Windows the station doesn't ask who it is.

## In a shared hub

When you share a hub, the flows of your guests run on your computer. So a guest can start only what runs in that box: a station written in C++ or exported from Articula, [[guides/share/pack-a-station|packed]] into a `.pst` in the hub. A station written in Python or Julia doesn't start for a guest.

## See also

- **Topics:** [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]], [[guides/share/work-in-a-shared-hub|Work in a shared hub]], [[guides/share/pack-a-station|Pack a station]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]]
- **Reference:** [[reference/station-files|Station files]]
