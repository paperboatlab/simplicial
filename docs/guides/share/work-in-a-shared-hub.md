# Work in a shared hub

Several people can work on the same flows at once, each in a browser of their own. One of them, the *host*, shares a [hub](pb:paperboat/concepts/hubs), a project folder that Paperboat keeps. The others are its *guests*. They install nothing, because the flows run on the host's computer, and everybody sees the same curves.

![A Scope with two curves that are still growing. On the time line of the run controls is a disc with the letter T.](../../shots/simplicial-work-in-a-shared-hub-run-light.webp)

*Mei watches the run that Tomas started. Both work at the shared address. His disc moves along the time line (2) while the curves grow (1).*

## Come together

The host shares the hub from a terminal. Paperboat has two ways to do it, and its guide goes through both, step by step:

- **With a developer code**, for an afternoon or a lab session: [Share a hub](pb:paperboat/guides/hubs/share). The host leaves this command running:

  ```text
  $ paperboat share ~/Documents/paperboat/"Furuta Lab" --run-code
  ```

  Each guest reaches the address through an SSH tunnel, and types the code and a name. Everybody who signs in may run any code on the host's computer.

- **With invitation links**, one for each person, where the host says **Edit** or **Edit and run code**: the same command without `--run-code`. It asks [who may reach the hub](pb:paperboat/guides/hubs/share-from-a-server#who-can-reach-the-hub), and it works on your own Linux computer too.

The address opens the [hub's page](pb:paperboat/guides/hubs/join#the-hubs-page), with a card for each app. A guest presses **Open** on the card of Simplicial, and clicks a flow. A disc for each person stands at the top of the window. Press the discs to read who has which flow open, and choose a name to open that flow yourself. How you change a flow together is on a page of its own: [[guides/share/edit-a-flow-together|Edit a flow together]].

## Your own window

A window of yours that has the hub open is live while you share it. A saved flow of the hub joins by itself and reads **Live · saved**. You see the others and their changes, and yours reach them at once. A flow with changes that you haven't saved joins when you save it, and one with a run going on joins when the run has ended. When the share ends, your window goes on by itself, and **Edit live** is back.

Runs stay apart. A run that you start in your own window is yours alone: the guests don't see it, and you don't see theirs. To run a flow for everybody, open the address in a browser as well, as they do.

## Run a flow for everybody

Tomas and Mei both have `motor-speed.psf` open at the shared address, and Tomas presses **Run**. The curves grow on the Board of both. In Mei's window his disc stands on the run controls, so she sees whose run it is.

While the run goes on:

- **The others can edit.** What Mei changes now counts for the next run.
- **Everybody can stop it.** Simplicial asks first: *Tomas is running motor-speed.psf. Stop it?*
- **Only Tomas can change its speed.**

A station does one run at a time. If Mei presses **Run** as well, her run starts when his has ended. Until then the key reads **Queued · Cancel**. The same happens when they run two different flows on one station.

A run needs the person who started it. If Tomas closes his browser, his run goes on for 30 seconds, and stops unless he comes back. A run also stops when the person who started it signs out, or when the host takes them out.

Everybody can save the results of a run into the hub: [[guides/see-results/save-results|Save results to a file]]. A file that somebody makes, renames or deletes shows so in the others' [[guides/organise/manage-files|Show files]] at once.

## Bring your own station

Flows on the built-in blocks run in every shared hub. A flow on a [[concepts/flows-and-stations|station]] of your own needs the station as a file in the hub, [[guides/share/pack-a-station|packed]] into a `.pst`. Guests can start stations that are written in C++ or exported from Articula. They can't start a station written in Python or Julia.

## What only the host can do

Guests make, change and run flows, and save results. What would change the host's computer is left to the host: installing toolkits and packages, restarting a station, and managing runtimes. Guests find these keys grey. Where a flow needs a toolkit that isn't installed, the line above it has no key for them, and each row says *isn't installed. The host has to install it.* An [[guides/write/open-an-example|example]] opens for a guest as a copy in the hub.

Running code is a right of its own. With a developer code, every guest has it. With invitation links, the host says [for each person what they may do](pb:paperboat/guides/hubs/invite), and whether they may run code. A guest who may not can still [[guides/share/make-a-package|make a package]] of subsystem files. Code files are grey there with *needs host permission*, and a package that holds them is refused: *The host hasn't let you run code in this hub. Ask the host to allow it.*

A hub that lies inside the shared one is the host's alone, as the packages of the hub are. Guests read what is in it, and change nothing there.

What a guest chooses in **Settings** counts in that guest's browser alone.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *Can't start tank* · *Guests can start only a C++ station packed with WebAssembly…* | The station is written in Python or Julia. The host can run its flows, on the host's own computer. |
| *cart-pole is an unpackaged station* | The station is a folder. The host packs it with the command in the message, `paperboat pack stations/cart-pole`. |
| *Only the host can install or remove toolkits* | The host installs the toolkit. The station starts again by itself, at once or when its runs have ended. |
| A line above a flow says that a toolkit *isn't installed. The host has to install it.* | The computer that shares lacks a toolkit that a subsystem file of the flow needs. The host installs it there. |
| A window says **Taken out of this hub** | The host removed you, and the window says who. If it offers **Download draft**, it has changes that the hub doesn't have, so take that first. **Close** leaves the flow to read and to copy from. To come back, ask for a new invitation. |
| A window says **Access ended** | With a developer code, your sign-in is more than a week old. With a link, the host stopped sharing. You may also have signed out in another tab. If the window offers **Download draft**, take that first. **Close** leaves the flow to read and to copy from. To come back, press **Sign in, in a new tab**, sign in there and load this page again: it brings Simplicial back, or says why you can't come in. |

## See also

- **Topics:** [[guides/share/edit-a-flow-together|Edit a flow together]], [[guides/organise/work-in-a-hub|Work in a hub]], [[guides/share/pack-a-station|Pack a station]]
- **Concepts:** [[concepts/trust-and-starting-stations|Trust and starting stations]]
- **Paperboat:** [Share a hub](pb:paperboat/guides/hubs/share), [Connect to a remote hub](pb:paperboat/guides/hubs/connect-remote)
