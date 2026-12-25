# Use the station page

With no flow open, the window shows the station page: which station you are on, what it brings, and the flows that were made on it. It is where you start, and where you change to another station.

![A page with the name cart-pole, its block and signals at the left, and a list of two flows at the right.](../../shots/simplicial-use-the-station-page-page-light.webp)

*The station page of a cart-pole: what it brings (4), and the flows made on it (5).*

To get to it from a flow, choose {menu}`File > Close file`.

## See what the station brings

At the top stand the name of the station (1), its version, and the package it came from. Below **New blank flow** you see what it adds to the built-in blocks (4). The cart-pole has one block, **Cart-pole**, and four signals: `x`, `v`, `theta` and `omega`. You find the block in the search too, and the signals are the outputs of that block. The station's variables are listed at the right, as in every flow.

The *scratchpad* is the station you get when you don't choose one. It has no objects of its own. Its page lists the toolkits your blocks come from.

## Open a flow

The flows of your folder or hub that were made on this station stand at the right, the newest first (5). Click one to open it. **New blank flow** (3) begins with the station's starting flow, as {kbd}`Ctrl N` does.

Under the flows stand the folders and hubs that you opened last in any Paperboat app, and your last flows and stations (6).

## Bring a flow into the hub

A colleague has sent you `gentle-start.psf` by mail. In a hub, **Import a flow…** copies it to where it belongs: pick the file on your computer, then the folder and the name in the hub. The original stays where it was.

A notification tells you when the station of the flow isn't in the hub. The flow asks for it when you open it.

## Go to another station

| To go to | Press | Then |
| --- | --- | --- |
| A station that runs, or a package you had open lately | **Choose a station…** (2) | Pick it in the list |
| A station in a `.pst` file | **Open .pst…**, beside it | Pick the file |
| A station that is a folder of code | **Open folder…** | Pick the folder with its `station.toml` |

The window asks about unsaved changes, then changes to that station. A package or a folder opens with its station page. A station that was running already opens with its starting flow.

If you haven't started the station of a folder here before, or its code has changed since, it waits for you. A notification says so and has the key **Start station**: [[concepts/trust-and-starting-stations|Trust and starting stations]].

**Choose a station…** also takes an address, such as `51302` or `localhost:51302`. Use it for a station that you started in a terminal with `paperboat run`, which prints the address.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *Open a folder or a hub to see the flows saved on cart-pole.* | No folder is open. Press **Open folder…** on the page. |
| *No flow here uses cart-pole yet.* | None of the flows in this folder was made on it. Make one with **New blank flow** and save it. |
| A flow is missing in the list | It was made on another station, or its station has moved. Open it with {kbd}`Ctrl O`. |
| The station isn't in **Choose a station…** | Press **Look again** after you started it, or type its address. |

## See also

- **Topics:** [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]], [[guides/write/edit-station-objects|Change the station's objects]], [[guides/stations/create-a-station|Create a station]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]]
- **Reference:** [[reference/interface|Interface]]
