# Release notes

Every version of Simplicial has a page on GitHub that says what is new and what was repaired: [Simplicial releases](https://github.com/paperboatlab/simplicial/releases).

{menu}`Help > About Simplicial` shows the version you have, and **Check for updates** there opens the same list. In the Launcher, the card of Simplicial has **Release notes** under **More**.

A toolkit such as `control` has versions of its own. `paperboat toolkit list` prints the ones you have, and [[guides/run/install-toolkits|Install a toolkit]] shows how to update them.

## What is gone in 0.19.0

These things aren't there any more. If a flow or a station of yours uses one of them, this is what to do:

| Gone | What to do |
| --- | --- |
| A pin block joined to a station's port because the port is called like its pin, such as `D9` | The pins are on the station's block now: [[guides/run/try-against-a-model#move-a-flow-with-pin-blocks-to-the-station\|wire the flow to them]] and delete the pin block. A station whose ports don't say which pins they are has none there, and a pin block on such a port is refused |

## What is gone in 0.16.0

These things aren't there any more. If a flow, a station or a script of yours uses one of them, this is what to do:

| Gone | What to do |
| --- | --- |
| The `solver` setting of Derivative, Integrator, State space, Transfer function and Zero-pole-gain, and `realize` and `start` of Derivative, Transfer function and Zero-pole-gain | A flow with them opens and runs, and names the blocks that may compute otherwise. Run it, look at them, and save it: [[guides/run/change-run-settings#flows-and-stations-that-choose-a-solver\|Flows and stations that choose a solver]] |
| A solver of its own for a station's object, and in C++ `set_solver()` and `solve::param()` | Delete the word or the call, and build the station again. Only `discrete` remains |
| `--duration` without `--run`, which a station read and didn't use | Leave the option out, or add `--run` |

## What is gone in 0.15.0

These things aren't there any more. If a flow, a station or a script of yours uses one of them, this is what to do:

| Gone | What to do |
| --- | --- |
| The blocks Number, Text, Boolean and Matrix | Nothing: a flow with them opens with the block [[reference/blocks/base/constant\|Constant]] in their place and gives the same values. Once you have saved it, 0.14 can't open all of it. A packed station keeps the four blocks until you pack it again |
| A text wired to the input of a number, which counted as 0 | Put a [[reference/blocks/base/to_number\|To Number]] into the wire, or delete it. Until then the flow doesn't run, and says *joins a text port to a signal port* |
| `dock` and `exposed` at a variable in `descriptor.toml` | Delete the line. With it the station doesn't start: *variables[0] (target_temp): nothing draws "dock", take the line out*. If the station is a `.pst` file, it has to be packed again |
| The tiles `station` and `controls` on the Board | Delete them in `descriptor.toml`. In a flow, press **Arrange** on the Board and remove the tile. The Variables card still changes a variable during a run |
| `Context::progress` and `Context::frame` in C++, and the messages `node.progress` and `frame` | Delete the call. No window ever showed what it sent |
| `paperboat station uninstall` | Remove a station in the Launcher, on its page [Stations](pb:paperboat/guides/launcher/stations) |
| `--var` for a station that stays open, where it never changed anything | Add `--run`, or change the value under **Variables** in the window. Without `--run` the command is refused now |
| `paperboat pack --bundle-deps` | Leave the option out. Whoever gets the station adds its packages with `paperboat addon add python-package <package>` |

## See also

- **Topics:** [Update Paperboat and the apps](pb:paperboat/guides/install/update)
- **Tutorials:** [[getting-started|Getting started with Simplicial]]
