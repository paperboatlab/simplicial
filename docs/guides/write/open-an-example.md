# Open an example

Simplicial comes with fifteen finished examples. Ten bring a station of their own, from a room thermostat to the pantograph of a train, and five show control methods on a motor, a tank, a heater and a pendulum. Open one to see how something is done, or to start your own work from it. An example is read-only: you can run it and look into every block, and nothing you do changes it. The [[tutorials/index#control-examples|control examples]] need the toolkit `control` first.

![A flow of seven blocks with a line above it: This example is read-only. Copy it to make changes.](../../shots/simplicial-open-an-example-banner-light.webp)

*An example runs like any flow, but can't be changed (1). The key on its line makes a copy that can (2).*

## Run an example

1. Press {kbd}`Ctrl K` and type `example`.
2. Choose **Open example: 02 Cart-Pole**. It opens in a window of its own.
3. When the flow is there, press {kbd}`Ctrl R`.

The cart-pole is a pole hinged on a cart, and the flow moves the cart so that the pole stays up. It starts tilted by 0.12 rad, about 7°. The cart runs 0.34 m to the side to catch it, and the pole stands upright after half a second. **Board** ({kbd}`Alt 3`) shows both curves, and **Station** ({kbd}`Alt 1`) the cart in 3D.

The program behind a flow is called its [[concepts/flows-and-stations|station]], and an example brings its own. The first start can take a while: a station in C++, like this one, is built on your computer in about half a minute, and a station in Python or Julia downloads the runtime of its language once. After that an example is there in a few seconds.

[[tutorials/index#examples|Tutorials and examples]] shows all of them with a picture. In the search, a few more stand under **Examples in packages to install**. When you choose one of those, Simplicial offers to install its package first.

## Copy it to change it

The key on the line above the flow makes the copy. It names the folder you came from, as in **Copy to ~/flows**, or it says **Copy to a folder…** and asks for one.

The copy is a folder with everything the example is made of: the code of its station and a `README.md` that explains the model. It opens in a new window. The station of the copy is a program in your folder now, which Simplicial starts only when you say so:

1. Press **Start station** on the notification *Opened 02-cart-pole-cpp*. A station in C++ is built first.
2. Press **New flow**. It begins with the flow of the example.

Now nothing is locked. For example, set `pole_length` to `2` under **Variables** and run the flow: with the longer pole, the cart has to run 0.42 m.

A control example on the built-in blocks has no station of its own, so there is nothing to start: the copy opens on its flow, ready to change. When the example has two flows, the second one is in the list of files, {kbd}`Ctrl Shift E`.

Press {kbd}`Ctrl S` and save the flow in the folder of the copy, for example as `long-pole.psf`. From then on you open this file, and its station starts by itself:

```sh
paperboat open ~/flows/02-cart-pole-cpp/long-pole.psf
```

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| The window says *Taking longer than usual* | The station is being built, or its runtime downloaded. **Show log** says how far it is. |
| The notification with **Start station** is gone | The bell at the top right still has it. |
| *01-smart-thermostat-python didn't start* · *nothing draws "dock", take the line out* | The copy is older than your Simplicial. Delete the line that the message names in its `descriptor.toml`, or make a new copy. |
| *… is read-only: it is an example; copy it to change it* in the Console | The code of the station writes a file. Run a copy. |

## See also

- **Examples:** [[tutorials/index#examples|The examples of Simplicial]]
- **Topics:** [[guides/organise/open-and-save|Open and save flows]], [[guides/stations/index|Write stations]], [Open an example in any app, or from a terminal](pb:paperboat/guides/packages/examples)
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]], [[concepts/trust-and-starting-stations|Trust and starting stations]]
