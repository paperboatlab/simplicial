# Pins blocks

Read the sensors on a board's pins and drive what is wired to them.

Each of these blocks is a pin of a board, or a part on its pins. Which boards there are comes from the packages you install. Pick the flow's board under **Runs on** in **Run settings**: the blocks then offer that board's pins.

Every block has a **stand-in**, a port named `sim`, so that a flow runs in a simulation without the board. A model wired to the stand-in takes the place of the part, and stays on the computer when the flow runs on the board.

## Blocks

### Inputs

```toctree hidden
[[reference/blocks/pins/analog_in]]
[[reference/blocks/pins/digital_in]]
[[reference/blocks/pins/encoder]]
[[reference/blocks/pins/distance]]
```

|  | Block | What it does |
| :---: | --- | --- |
| ![Analog input](analog_in-light.svg) | [[reference/blocks/pins/analog_in\|Analog input]] | Read a voltage on a pin of the board. |
| ![Digital input](digital_in-light.svg) | [[reference/blocks/pins/digital_in\|Digital input]] | Read a button or a switch. |
| ![Encoder](encoder-light.svg) | [[reference/blocks/pins/encoder\|Encoder]] | Read the angle and the speed of a shaft. |
| ![Distance sensor](distance-light.svg) | [[reference/blocks/pins/distance\|Distance sensor]] | Measure a distance with an ultrasonic sensor. |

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

## Related information

- **Blocks:** [[reference/blocks/signal/index|Signal blocks]], [[reference/blocks/board/index|Board blocks]]
