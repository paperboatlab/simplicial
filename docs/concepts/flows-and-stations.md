# Flows and stations

Every flow belongs to a station. This page explains what each of the two holds, how a flow finds its station, and what happens to your flows when the station changes.

## The station: what there is

A station is a program about one thing: a cart with a pole, a tank, a robot, a camera. It brings

- *objects*, the things themselves, with a state and with properties such as a mass. The Station page shows them;
- *blocks* that belong to them, such as one that pushes the cart and reads the angle of its pole;
- *variables* with their values, such as the length of the pole;
- a flow to start with, and a layout for the Board.

A station comes as a folder of code, or packed into one file with the ending `.pst`.

## The flow: what you do with it

A flow says what happens to the station: which blocks are wired to which, with what values, for how long. One station can serve many flows. You might balance the pole in one, swing it up in another, and try a longer pole in a third.

![[diagrams/flows-and-stations-1.diagram.svg]]

*Three flows on one station. Each is a file of its own.*

If you know Simulink, the station is the plant model and the flow is the experiment around it.

## Only the differences

A flow file doesn't copy its station. It names the station and holds what differs from it. In the station cart-pole the variable `pole_length` is 1 m. When you set it to 1.2 m and save, the file says no more than this about it:

```json
"overrides": { "variables": { "pole_length": 1.2 } }
```

Now suppose the author of the station finds that the cart weighs 1.1 kg and not 1 kg, and corrects it. All three flows use the new mass the next time they open. Your longer pole stays, because it is your own change.

So a correction in the station reaches every flow, and a flow file stays short enough to read and to compare in git. The price is that a flow can't run without its station. When you open one, Simplicial looks where the file says the station is, then for a station of that name in the hub, among the installed ones and among the running ones, and takes the same version if there is one, else the newest. If it finds none, it says where it looked and lets you point to it.

A change can stop fitting. If the next version of the station has no `pole_length`, your value has nowhere to go. Simplicial leaves it out of the run, keeps it in the file and tells you. [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]] shows what you can do then.

## The scratchpad

Not every flow needs a plant. The *scratchpad* is a station without objects: it has the built-in blocks and those of the toolkits you installed. The motor in [[getting-started|Getting started]] runs on it, because a Transfer function is all there is to that motor.

A new window opens on it. Simplicial starts the scratchpad by itself, for each window that needs one. It ends, as the other stations that the window started do, when you [[reference/interface#close-the-window|close the last window]].

## When to make a station of your own

Stay on the scratchpad as long as blocks describe your system well. Make a station when

- the computation is easier to write in code than to draw;
- you want to see the thing move in 3D, for example with [[guides/stations/draw-a-cad-part|parts from CAD files]];
- several flows, or several people, should work with the same plant.

## See also

- **Topics:** [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]], [[guides/stations/index|Write stations]], [[guides/write/edit-station-objects|Change the station's objects]]
- **Concepts:** [[concepts/trust-and-starting-stations|Trust and starting stations]]
- **Reference:** [[reference/formats|File formats]], [[reference/station-files|Station files]]
