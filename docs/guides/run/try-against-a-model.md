# Try a flow against a model

Before you wire a motor to a board, you can let the board run your controller against a model of the motor. The program runs on the board, your computer works out what the motor would do, and no pin of the board is read or driven. The flow is the same as the one you later run on the real pins.

The model is a [[concepts/flows-and-stations|station]], a rig of objects with inputs and outputs, whose ports are called like pins, such as `D9` or `A0`. One made in [Articula](pb:articula/index) with the Uno on it has them, and so does a station of your own that names them so.

> [!note] Picture: simplicial-behind-the-pins-choice
> **Shows:** The two choices opened from the run controls, over a flow with pin blocks on a station.
> **State:** A copy of the example `arduino/motor-rig-station` in a folder `bench`, its flow renamed `speed.psf`, with an Uno plugged in; press **Uno R3 · Model** in the run controls.
> **Labels:** 1 **Runs on**; 2 **Behind the pins**.
> **Crop:** The lower half of the window, with the flow above the run controls.
> **Alt:** A small panel over the run controls with Runs on set to Uno R3 and Behind the pins set to Model.
> **Caption:** Where the program runs (1), and whether the model or the real pins stand behind it (2).

## Pins and ports of the same name

With such a station open, each [[reference/blocks/pins/index|pin block]] is joined to the port that is called like its pin, with no wire drawn. A PWM output on `D9` drives the station's input `D9`, and an Analog input on `A0` reads its output `A0`. An Encoder and a Distance sensor go by their first pin, `a` and `trigger`.

The join works on your computer too. A model of blocks that you wired to a `sim` port makes way where the station has that pin, and the Console says so, for example *D2 comes from the station, not from shaft's input*.

## Choose what is behind the pins

In a flow joined to a station like this, the run controls name where it runs and what is behind its pins, such as **Simulation** or **Uno R3 · Model**. Press the name.

| Runs on | Behind the pins | What happens |
| --- | --- | --- |
| **This computer** | **Model** | The whole flow is computed on your computer |
| **Uno R3** | **Model** | The controller runs on the board, the model on your computer. Nothing on the board's pins moves |
| **Uno R3** | **Real pins** | The board reads and drives its pins, as in [[guides/run/run-on-a-board\|Run a flow on an Arduino Uno]] |

Another **Runs on** starts with **Model**. Neither can change while the flow runs. **Upload** is for **Real pins** only, because a board that is alone has no model to talk to.

## A flow from another station

A flow that you built on the scratchpad, with blocks as its model, can be tried on the rig as it is. Open it while the window works on the rig. Simplicial asks **Another station**: choose **Open on** and the rig's name. The pins find the rig's ports by their names, and the flow is marked as changed until you save it. [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]] has the other keys of that question.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| The run controls say only **Uno R3** | The flow has no pin block, or its station has no port called like one of its pins. Then the board's pins are all there is. |
| *export this station again to run its model behind a board's pins, or choose Real pins* | The station was made by an older version. Export it again from the app that made it. |
| *this station can't run its model behind a board's pins yet: choose Real pins* | The station is one that can't work out its model in step with a board. |
| *D2 comes from the station, not from shaft's input* | Nothing is wrong. The station's pin takes the place of the model you wired to the block. |

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]], [[guides/stations/check-a-station|Check a station]]
- **Reference:** [[reference/python-julia-api|Python and Julia API]]
