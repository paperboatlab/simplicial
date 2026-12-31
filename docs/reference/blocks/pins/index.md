# Pins blocks

Read the sensors on a board's pins and drive what is wired to them.

Each block under Inputs and Outputs is a pin of a board, or a part on its pins. The boards come from the packages that you install. Pick the flow's board under **Runs on** in **Run settings**: the blocks then offer that board's pins.

Each of them has a **stand-in**, a port named `sim`, so that a flow runs in a simulation without the board. A model wired to the stand-in takes the place of the part, and stays on the computer when the flow runs on the board. A station with a board in it has its pins on its own block, and the flow is wired straight to them: these blocks are for a flow without it, and for the pins that it doesn't have.

## Blocks

### Inputs

```toctree hidden
[[reference/blocks/pins/analog_in]]
[[reference/blocks/pins/digital_in]]
[[reference/blocks/pins/encoder]]
[[reference/blocks/pins/distance_sensor]]
```

|  | Block | What it does |
| :---: | --- | --- |
| ![Analog input](analog_in-light.svg) | [[reference/blocks/pins/analog_in\|Analog input]] | Read a voltage on a pin of the board. |
| ![Digital input](digital_in-light.svg) | [[reference/blocks/pins/digital_in\|Digital input]] | Read a button or a switch. |
| ![Encoder](encoder-light.svg) | [[reference/blocks/pins/encoder\|Encoder]] | Read the angle and the speed of a shaft. |
| ![Distance sensor](distance_sensor-light.svg) | [[reference/blocks/pins/distance_sensor\|Distance sensor]] | Measure a distance with an ultrasonic sensor. |

### Outputs

```toctree hidden
[[reference/blocks/pins/digital_out]]
[[reference/blocks/pins/pwm_out]]
[[reference/blocks/pins/servo]]
```

|  | Block | What it does |
| :---: | --- | --- |
| ![Digital output](digital_out-light.svg) | [[reference/blocks/pins/digital_out\|Digital output]] | Switch a light or a relay. |
| ![PWM output](pwm_out-light.svg) | [[reference/blocks/pins/pwm_out\|PWM output]] | Drive a motor driver, a heater or a light by a share of the time. |
| ![Servo](servo-light.svg) | [[reference/blocks/pins/servo\|Servo]] | Turn a hobby servo to an angle. |

### The board

```toctree hidden
[[reference/blocks/pins/board]]
```

|  | Block | What it does |
| :---: | --- | --- |
| ![Board picture](board-light.svg) | [[reference/blocks/pins/board\|Board picture]] | Show the flow's board on the Board, with the pins its blocks are on. |

## Related information

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[reference/blocks/signal/index|Signal blocks]], [[reference/blocks/board/index|Board blocks]]
