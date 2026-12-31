# Work in a shared hub

Several people can work on the same flows at once, each in a browser of their own. One of them, the *host*, shares a [hub](pb:paperboat/concepts/hubs), a project folder that Paperboat keeps. The others are its *guests*. They install nothing, because the flows run on the host's computer, and everybody sees the same curves.

![A Scope with two curves that are still growing. On the time line of the run controls is a disc with the letter T.](../../shots/simplicial-work-in-a-shared-hub-run-light.webp)

*Mei watches the run that Tomas started. His disc moves along the time line (2) while the curves grow (1).*

## Come together

The host shares the hub with one command and leaves it running:

```text
$ paperboat share ~/Documents/paperboat/"Furuta Lab"
Shared hub http://127.0.0.1:30470/h/h_my0nhgz65d3f7adb/
Developer code <five groups of five letters and digits>
```

Each guest opens the address, types the code and a name, and clicks a flow. A guest at another computer reaches the address through an SSH tunnel. The Paperboat guide goes through both sides, step by step: [Share a hub](pb:paperboat/guides/hubs/share).

> [!note] If you are the host, sign in too
> Open the shared address in your own browser, with the code and your name. The Simplicial window that you use otherwise shows the same files, but it isn't part of the session: you don't see the others in it. Press **Edit live** there before you change a flow that they work on, or it can't save over their changes.

A disc for each person stands at the top of the window. Press the discs to read who has which flow open, and choose a name to open that flow yourself. How you change a flow together is on a page of its own: [[guides/share/edit-a-flow-together|Edit a flow together]].

## Run a flow for everybody

Tomas and Mei both have `motor-speed.psf` open, and Tomas presses **Run**. The curves grow on the Board of both. In Mei's window his disc stands on the run controls, so she sees whose run it is.

While the run goes on:

- **The others can edit.** What Mei changes now counts for the next run.
- **Everybody can stop it.** Simplicial asks first: *Tomas is running motor-speed.psf. Stop it?*
- **Only Tomas can change its speed.**

A station does one run at a time. If Mei presses **Run** as well, her run starts when his has ended. Until then the key reads **Queued · Cancel**. The same happens when they run two different flows on one station.

A run needs the person who started it. If Tomas closes his browser, his run goes on for 30 seconds, and stops unless he comes back.

Everybody can save the results of a run into the hub: [[guides/see-results/save-results|Save results to a file]].

## Bring your own station

Flows on the built-in blocks run in every shared hub. A flow on a [[concepts/flows-and-stations|station]] of your own needs the station as a file in the hub, [[guides/share/pack-a-station|packed]] into a `.pst`. Guests can start stations that are written in C++ or exported from Articula. They can't start a station written in Python or Julia.

## What only the host can do

Guests make, change and run flows, and save results. What would change the host's computer is left to the host: installing toolkits and packages, restarting a station, and managing runtimes. Guests find these keys grey. An [[guides/write/open-an-example|example]] opens for a guest as a copy in the hub.

Running code is a right of its own. With the command above no guest has it, unless the host adds `--run-code`. In a hub that [stays on a server](pb:paperboat/guides/hubs/share-from-a-server), the host says [for each person what they may do](pb:paperboat/guides/hubs/invite), and whether they may run code. A guest who may not can still [[guides/share/make-a-package|make a package]] of subsystem files. Code files are grey there with *needs host permission*, and a package that holds them is refused: *The host hasn't let you run code in this hub. Ask the host to allow it.*

A hub that lies inside the shared one is the host's alone, as the packages of the hub are. Guests read what is in it, and change nothing there.

What a guest chooses in **Settings** counts in that guest's browser alone.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *Can't start tank* · *Guests can start only a C++ station packed with WebAssembly…* | The station is written in Python or Julia. The host can run its flows, on the host's own computer. |
| *cart-pole is an unpackaged station* | The station is a folder. The host packs it with the command in the message, `paperboat pack stations/cart-pole`. |
| *Only the host can install or remove toolkits* | The host installs the toolkit, and restarts the station if it is running. |
| The host reads *Can't save motor-speed.psf* | A guest has changed the flow. Open it again and press **Edit live**, or work at the shared address, as described above. |

## See also

- **Topics:** [[guides/share/edit-a-flow-together|Edit a flow together]], [[guides/organise/work-in-a-hub|Work in a hub]], [[guides/share/pack-a-station|Pack a station]]
- **Concepts:** [[concepts/trust-and-starting-stations|Trust and starting stations]]
- **Paperboat:** [Share a hub](pb:paperboat/guides/hubs/share), [Connect to a remote hub](pb:paperboat/guides/hubs/connect-remote)
