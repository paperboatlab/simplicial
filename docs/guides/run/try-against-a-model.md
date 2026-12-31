# Try a flow against a model

Before you wire a motor to a board, you can let your controller drive a model of the motor. The model is a [[concepts/flows-and-stations|station]] with a board in it: the station's block on the Flow has the board's pins, and you wire the flow straight to them. You run the same flow on your computer, on an emulated board, on the real board with the model behind it, and in the end on the real pins.

## What you need

- A station with a board in it, whose ports [[reference/python-julia-api#objects|say which pins they are]].
- For a board or an emulated one, the package `arduino`: see [[guides/run/run-on-a-board#what-you-need|what you need]] for a board. On your computer alone, the flow runs without it.

## Wire the flow to the pins

Open the station. The block of each of its objects is on the Flow already, and the block of the object that has the board has a port for each pin that the station uses, under the board's name for it, such as `D9` or `A0`. Wire your controller to these ports. No pin block stands in between.

> [!note] Picture: simplicial-try-against-a-model-wired
> **Shows:** A controller wired to the pins on the block of a station with a board.
> **State:** A station of one object with a board in it, a motor on a PWM output `D9` and a sensor on an analog input `A0`, with a load as an input of the model's own. A Step, a Sum, a PID and a Gain into `D9`, `A0` back to the Sum, a Scope on the wanted value and `A0`. Not run.
> **Labels:** 1 the port `D9` of the station's block; 2 the port `A0`; 3 the port of the load.
> **Crop:** The Flow.
> **Alt:** A flow whose controller ends in the port D9 of one block, with a wire from that block's port A0 back to the start of the loop.
> **Caption:** The controller drives the pin `D9` (1) and reads the pin `A0` (2) of the station's block. The load (3) is the model's own.

A value in the flow is what the board has on the pin:

| The pin is | You wire | Value |
| --- | --- | --- |
| A PWM output | Into it | The share of the time that the pin is on, from 0 to 1 |
| A digital output | Into it | On above 0.5, off otherwise |
| An analog input | From it | From 0, at 0 V, to 1, at the board's highest voltage |
| A digital input | From it | 1 while the pin is high |
| A digital input with its pull-up | From it | 1 while a switch to ground is closed |

The station says which of these each pin is. A pin that the flow drives and that has nothing wired to it stays off. A controller that works in volts needs a [[reference/blocks/math/gain|Gain]] before the pin: with a motor driver that is fed with 12 V, `1/12`.

The block can have other ports as well, which are no pins: a load on the motor, say, or its speed. Only the model has them. Use them to disturb the model, and to see what no sensor on the real rig tells you.

A [[reference/blocks/pins/index|pin block]] is for a pin that the station's block doesn't have. One on a pin that it has is marked at once, for example *D9 is already used by Motor*, and **Run** and **Upload** refuse the flow.

## Choose where it runs and what is behind the pins

In a flow on such a station, the run controls name where it runs and what is behind its pins, such as **Simulation** or **Uno R3 · Model**. Press the name.

![A small panel over the run controls with Runs on set to Uno R3 and Behind the pins set to Model.](../../shots/simplicial-behind-the-pins-choice-light.webp)

*Where the program runs (1), and whether the model or the real pins stand behind it (2).*

| Runs on | Behind the pins | What happens |
| --- | --- | --- |
| **This computer** | **Model** | The whole flow is computed on your computer |
| **Emulated Uno R3** | **Model** | The controller runs on an [[guides/run/run-on-a-board#run-on-an-emulated-board\|emulated board]], with the model beside it. You need no hardware |
| **Uno R3** | **Model** | The controller runs on the board, the model on your computer. Nothing on the board's pins moves |
| **Uno R3** | **Real pins** | The board reads and drives its pins |

Another **Runs on** starts with **Model**. Neither can change while the flow runs. **Upload** is for **Real pins** only, because a board that is alone has no model to talk to.

With a model behind the pins of a board, every step goes to the computer and back. A **Clock step** of a few milliseconds can be shorter than that takes. The run is then slower than real time, and the Console says so, for example *a step over the line takes about 4 ms, and the flow's is 1 ms: the run is slower than real time*.

## Go to the real pins

Choose **Real pins**, and leave the flow as it is. What only the model has is left out of the board's program, and the canvas draws it faded: the wires at the model's own ports, and the blocks that only feed those ports or read them. A Scope that also shows something else stays, and loses only that curve.

Then wire the motor and the sensor to the board as the station has them, and [[guides/run/run-on-a-board|run the flow]].

## Move a flow with pin blocks to the station

A flow that you built with [[reference/blocks/pins/index|pin blocks]], on the scratchpad say, isn't joined to the station by the names of its pins. Open it while the window works on the station. Simplicial asks **Another station**, and **Open on** with the station's name puts the flow on it. The station's block then comes onto the Flow, and each pin block on a pin that it has is marked. Delete those blocks and their models, and wire the flow to the station's block.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *D9 is already used by Motor* | The station's block has this pin. Delete the pin block and wire to the port `D9` of the station's block. |
| *speed is not on a pin* | On the real pins, the program needs a value that only the model has, such as the model's speed, which your controller reads. Measure it with a sensor on a pin, or choose **Model**. |
| *this station does not say that D9 is a pin: …*, or *export this station again …* | The station's ports don't say which pins they are, as in one made by an older version. Export it again with a version of its app that names the pins, or update its package. In a station of your own, give the port its `pin`. |
| *this station can't run its model behind a board's pins yet: choose Real pins*, or *this station can't run its model on an emulated board yet* | The station can't work out its model in step with a board. Run the flow on **This computer**. |
| The run controls say only **Uno R3**, and there is nothing to choose behind the pins | No block of this station has pins. Its ports have to say which pins they are, as above. |

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]], [[guides/stations/check-a-station|Check a station]]
- **Reference:** [[reference/python-julia-api|Python and Julia API]], [[reference/blocks/pins/index|Pins blocks]]
