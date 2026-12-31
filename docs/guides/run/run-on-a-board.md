# Run a flow on an Arduino Uno

Simplicial can turn a flow into a program for an Arduino Uno, the small board that reads sensors and drives motors and lights. **Run** sends the program to the board and shows its values in the window. **Upload** leaves it there, so the board goes on without your computer. You write no code. With no board at hand, an [[#Run on an emulated board|emulated one]] runs the same program.

> [!note] Picture: simplicial-run-on-a-board-window
> **Shows:** The example flow running on an Uno, with the slider, the gauge and the lamp on the Board.
> **State:** A copy of the example `arduino/blink`, `blink.psf` running; the Board in front, the run controls open.
> **Labels:** 1 the slider **speed**; 2 the board **Uno R3** in the run controls with its time; 3 **Stop**.
> **Crop:** The window.
> **Alt:** The Board with a gauge, a lamp and a slider, and below it the run controls with Stop, Uno R3, the time of the run and Upload.
> **Caption:** The board runs the flow. The slider (1) changes how fast its light blinks, the run controls show the board (2), and **Stop** (3) ends the run.

## What you need

- An Arduino Uno R3, or a board that is compatible with it.
- A USB cable that carries data. Many cables only charge.
- The package `arduino`, which holds the board, the compiler and the program that sends to it. You don't need the Arduino IDE. In a terminal:

```text
$ paperboat package install arduino
```

It works on Linux, and on a Mac with Apple silicon. Simplicial reaches no board on Windows. The package is free for you, your school and your hobby. Its licence doesn't allow you to sell a device with a program made with it, or to use it for work that earns money.

## Blink the light

The package brings an example that needs no other part: it makes the light marked **L** on the Uno blink.

1. Copy the example into a folder of yours and open it:

```text
$ paperboat example copy arduino/blink --to ~/Documents
$ paperboat open ~/Documents/blink/blink.psf
```

2. Plug the board into your computer.
3. Press {kbd}`Ctrl R`.

The run controls say *Building*, then *Sending*, and then show the time of the run. The light blinks once a second. On the Board ({kbd}`Alt 3`), move the slider: the light follows.

**Stop** ({kbd}`Esc`) ends the run, and the board switches every output off. It does the same when it hears nothing from the computer for half a second, for example when you pull the cable.

## Choose what the flow runs on

A flow runs on your computer until you choose a board. Press the solver in the run controls, such as **RK4 · dt 0.01 s**, to open the run settings, and choose **Arduino Uno R3** under **Runs on**. The flow keeps this in its file.

A flow can name a board whose package isn't installed, one that somebody sent you for example. A line over the flow then says which package it is, with the command that installs it and **Copy**. The run controls read *Not installed*, and **Run** is grey until the package is there. To try the flow on your computer instead, choose **This computer** under **Runs on**.

![The Run settings with the groups Target, Time, Solver and Code.](../../shots/simplicial-run-on-a-board-settings-light.webp)

*The board (1) and its port (2), what a step that is late does (3), and whether to keep the program (4).*

| Setting | What it says |
| --- | --- |
| **Runs on** | **This computer**, a board that an installed package brings, or its emulated one. Under the name you read how much room the board has for a program and for its memory |
| **Port** | Where the board is plugged in. **Automatic** takes the Uno that it finds. An emulated board has no port |
| **Late step** | What a step that takes too long does: **Count** it and go on, or **Stop** the board and switch every output off |
| **Keep the sketch** | Writes a folder beside the flow, with the flow's name, that holds the program and the library it calls. You can open it in the Arduino IDE |

A board runs in real time and takes steps of one size, so the speed reads *real time* and RK45 isn't offered. The **Clock step** of an Uno goes from 1 ms to 60 s, in whole milliseconds. **Run** needs one below 500 ms. A longer one is for **Upload**. [[guides/run/change-run-settings|Change the run settings]] has the other settings.

## Run on an emulated board

An *emulated* board is the board's chip, imitated by your computer. Under **Runs on** choose **Emulated Uno R3**, and press {kbd}`Ctrl R`. The program is built as for the board and runs on the imitated chip, in real time. There is nothing to plug in, and no **Upload**, because an emulated board keeps no program.

Nothing is wired to its pins. A block that reads a pin gives 0, and the Console says so once in each run, for example *knob: nothing is behind the emulated Uno R3's pins, so it reads 0*. To have a motor or a sensor behind the pins, run the flow on a [[guides/run/try-against-a-model|station with a model of it]].

The flow keeps the choice in its file, and saved results say that they come from the emulated board. **Runs on** offers it where the board's package brings an emulator. When you don't see it, update the package:

```text
$ paperboat package update arduino
```

## Use the pins

To read a sensor or drive something, put a [[reference/blocks/pins/index|pin block]] on the flow and set its `pin`. The block then shows the pin, and it lists only the pins of your board that can do its work. A station with a board in it has its pins on its own block, and there you [[guides/run/try-against-a-model#wire-the-flow-to-the-pins|wire the flow to them]].

| Block | For |
| --- | --- |
| [[reference/blocks/pins/analog_in\|Analog input]] | A knob or a sensor that gives a voltage |
| [[reference/blocks/pins/digital_in\|Digital input]] | A button or a switch |
| [[reference/blocks/pins/encoder\|Encoder]] | The angle and speed of a shaft |
| [[reference/blocks/pins/distance_sensor\|Distance sensor]] | An ultrasonic sensor |
| [[reference/blocks/pins/digital_out\|Digital output]] | A light or a relay |
| [[reference/blocks/pins/pwm_out\|PWM output]] | A motor driver, a heater or a dimmed light |
| [[reference/blocks/pins/servo\|Servo]] | A hobby servo |

Each pin takes one block. A second block on a pin is marked at once, for example *D5 is already used by PWM output*, and **Run** and **Upload** refuse the flow. Give one of the two another pin.

A pin block also has a port called `sim`. What you wire there takes the place of the part when the flow runs on your computer, so you can try the flow before the part is there. The board's program leaves it out, and the canvas draws those blocks faded while a board is chosen.

## Change things while it runs

While the board runs your flow, you can:

- type another number on a block's card, such as the gain of a PID or the level of a threshold;
- work a [[reference/blocks/board/slider|Slider]], a [[reference/blocks/board/knob|Knob]], a [[reference/blocks/board/switch|Switch]] or a [[reference/blocks/board/choice|Choice]] on the Board;
- press the keys of [[reference/blocks/base/key|Key]] and [[reference/blocks/base/key_hold|Key Hold]] blocks.

Blocks, wires and pins stay as they are until you stop. After the run you can [[guides/see-results/save-results|save its results]], as after a run on your computer.

## See the wiring

The [[reference/blocks/pins/board|Board picture]] block draws your board on the Board, with each block's name at its pin: the wiring plan of the flow. It needs no wire. Click a name or a pin to see that block on the canvas.

![[reference/blocks/pins/board-light.svg]]

![A drawing of an Arduino Uno with block names at its pins, and three bars under it.](../../shots/simplicial-run-on-a-board-picture-light.webp)

*Each block's name stands at its pin (1). The bars say how full the board is (2).*

The bars say how much of the room for a program and of the memory your flow takes, and how much of a clock step the board needs.

## Leave the flow on the board

**Upload**, beside the board's name in the run controls, sends the program and leaves the board running it. It starts again by itself each time the board gets power, with no computer.

A flow with a Slider, a Knob, a Switch or a Choice asks first what each of them keeps, because nothing can move them on a board that is alone. The dialog is filled in with what the last run left, or with where the flow starts. Change what you like and press **Upload**.

![A dialog called Upload, for the Uno R3, with a number for the slider speed and the keys Cancel and Upload.](../../shots/simplicial-run-on-a-board-upload-light.webp)

*What the slider keeps on the board.*

The run controls then say *Uploaded* and the time. **End it** takes the place of **Upload** and puts a program on the board that does nothing. It's there while the board still runs this flow as this window left it. Another **Run** or **Upload** replaces the program too.

## Troubleshooting

The run controls say how the board stands. Point at a grey **Run** or **Upload** to read why. Where one command clears the way, the window shows it with a **Copy** key: run it once in a terminal.

| Problem | Cause and fix |
| --- | --- |
| *Not plugged in*, *No Uno R3 is plugged in; check the cable, many only charge*, or *Plug in the Uno R3, or choose Emulated Uno R3 in Run settings* | Plug the board in, or take another cable. A Mac may ask whether to allow the device: press **Allow**. Without a board, run on the emulated one. |
| *No access*, *Your account may not use …* | Linux gives no program the board's port by itself. Run the command that stands with the message. It asks for your password, adds a rule for this board, and works from then on. |
| *Port busy*, or *… holds …: close it there* | Another program has the port, often the serial monitor of the Arduino IDE. Close it and try again. |
| *No Uno R3 is found by itself; choose its port, a copy shows only its serial chip* | A compatible board with another USB chip. Choose its port under **Port**. |
| *The braille program brltty has taken the USB serial chip …* | On some Linux systems a program for braille displays takes the port. Run the command shown, then unplug the board and plug it in again. |
| *The board uno-r3 is in the package arduino, which isn't installed* | Run the command shown with it. |
| *… can't run on a board* | The block works only on a computer. **Take it out** removes it. Text, vectors and step flows don't go to a board. |
| *D5 is already used by …* | Two blocks are on one pin. Choose another pin for one of them. A station's block has its pins already: wire to it, and delete the pin block. |
| *pick a pin for it* | A block has no pin yet. Set its `pin`. |
| *the program is too big for the Uno R3* | An Uno has 32 KB for a program and 2 KB of memory. Use fewer blocks, or fewer signals on Scopes. |
| *The board is plugged into the host's computer*, or *An emulated board runs on the host's computer* | You are a guest in a [[guides/share/work-in-a-shared-hub\|shared hub]]. Only the host can run a flow on a board, emulated or real. |

## See also

- **Topics:** [[guides/run/try-against-a-model|Try a flow against a model]], [[guides/run/run-and-replay|Run and replay a flow]], [[guides/see-results/use-the-board|Arrange the Board]]
- **Blocks:** [[reference/blocks/pins/index|Pins blocks]]
