# Blocks

Every block that comes with Simplicial, each with a page of its own.

A *toolkit* is a set of blocks on one subject. The ones on this page are built in. The scratchpad has all of them, and a station has those its author chose, often with blocks of its own.

## Find and add a block

Double-click an empty spot of the Flow, type the name of a block and press {kbd}`Enter`. When you don't know the name, press **Add block**. The search of the Block library also reads what the blocks do. [[guides/write/add-and-wire-blocks|Add and wire blocks]] shows both.

Number, Matrix, Text and Boolean are the four types of one block, the [[reference/blocks/base/constant|Constant]].

## Read a block's page

A page says what its block computes and shows an example with the result. After that come the ports, the parameters and a table of characteristics:

| Characteristic | What it says |
| --- | --- |
| Flows | Whether the block works in signal flows, in step flows or in both. |
| Signals | *Element by element* means that a vector can go in, and the block works on each of its numbers. |
| Continuous states | How many values the solver works out over time for this block. |
| Direct feedthrough | *Yes* means that the output follows the input at once. A loop needs a block with *No* in it. |

A parameter takes a value, the name of a variable or a formula. When the variable is [[guides/write/use-variables|tunable]], the [[reference/blocks/continuous/pid|PID]], the [[reference/blocks/board/lamp|Lamp]] and all blocks that keep nothing from the past follow it during the run. The others take the new value with the next run, and the Console says so.

## Built-in toolkits

```toctree hidden
[[reference/blocks/continuous/index]]
[[reference/blocks/base/index]]
[[reference/blocks/math/index]]
[[reference/blocks/discrete/index]]
[[reference/blocks/signal/index]]
[[reference/blocks/list/index]]
[[reference/blocks/string/index]]
[[reference/blocks/board/index]]
[[reference/blocks/pins/index]]
[[reference/blocks/step/index]]
[[reference/blocks/group/index]]
```

### Continuous blocks

Systems that change all the time, such as motors, tanks and springs, and the controllers that drive them. See [[reference/blocks/continuous/index|Continuous blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/continuous/derivative\|Derivative]] | Get the rate of change of a signal. |
| [[reference/blocks/continuous/integrator\|Integrator]] | Add up a signal over time. |
| [[reference/blocks/continuous/pid\|PID]] | Drive an error to zero with proportional, integral and derivative action. |
| [[reference/blocks/continuous/state_space\|State space]] | Model a linear system by its matrices, with several inputs and outputs. |
| [[reference/blocks/continuous/transfer_fn\|Transfer function]] | Model a linear system by its transfer function. |
| [[reference/blocks/continuous/transport_delay\|Transport delay]] | Hold a signal back for a fixed time. |
| [[reference/blocks/continuous/zpk\|Zero-pole-gain]] | Model a linear system by its zeros, poles and gain. |

### Basic blocks

Values, logic, time and conversions: what nearly every flow needs. See [[reference/blocks/base/index|Basic blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/base/and\|And]] | Test whether all of several conditions hold. |
| [[reference/blocks/base/compare\|Compare]] | Test how two numbers compare. |
| [[reference/blocks/base/constant\|Constant]] | Give a value you set: a number, a matrix, a text or a boolean. |
| [[reference/blocks/base/delay\|Delay]] | Hold any value back for a fixed time. |
| [[reference/blocks/base/demux\|Demux]] | Split a vector into numbers. |
| [[reference/blocks/base/from_series\|From series]] | Play a recorded signal back. |
| [[reference/blocks/base/if\|If]] | Choose between two values, or between two ways in a step flow. |
| [[reference/blocks/base/in_range\|In Range]] | Test whether a number lies between two limits. |
| [[reference/blocks/base/interval\|Interval]] | Give a short pulse again and again. |
| [[reference/blocks/base/key\|Key]] | Give 1 while a key is held down. |
| [[reference/blocks/base/key_hold\|Key Hold]] | Tell for how long a key has been held down. |
| [[reference/blocks/base/mux\|Mux]] | Join numbers into one vector. |
| [[reference/blocks/base/not\|Not]] | Turn a condition round. |
| [[reference/blocks/base/comment\|Note]] | Write a note on the canvas. |
| [[reference/blocks/base/now\|Now]] | Give the time of the run, in milliseconds. |
| [[reference/blocks/base/or\|Or]] | Test whether at least one of several conditions holds. |
| [[reference/blocks/base/timeout\|Timeout]] | Tell when a time has passed. |
| [[reference/blocks/base/to_boolean\|To Boolean]] | Read any value as yes or no. |
| [[reference/blocks/base/to_number\|To Number]] | Read a number out of a text. |
| [[reference/blocks/base/to_series\|To series]] | Record a signal in the results of the run. |
| [[reference/blocks/base/to_text\|To Text]] | Write a value as text. |
| [[reference/blocks/base/type_of\|Type Of]] | Tell what kind of value arrives. |
| [[reference/blocks/base/variable\|Variable]] | Give the value of a variable. |
| [[reference/blocks/base/xor\|Xor]] | Test whether exactly one of two conditions holds. |

### Math blocks

Arithmetic, limits, angles, random values, matrices and special functions. See [[reference/blocks/math/index|Math blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/math/absolute\|Absolute]] | Get the size of a number, without its sign. |
| [[reference/blocks/math/angle_diff\|Angle Diff]] | Get the shortest turn between two angles. |
| [[reference/blocks/math/arithmetic\|Arithmetic]] | Add, subtract, multiply, divide or raise two numbers. |
| [[reference/blocks/math/atan2\|Atan2]] | Get the direction of a point from its coordinates. |
| [[reference/blocks/math/bessel\|Bessel]] | Get the Bessel function of a number. |
| [[reference/blocks/math/clamp\|Clamp]] | Keep a number between two limits that can change. |
| [[reference/blocks/math/deadband\|Deadband]] | Ignore a signal while it is close to 0. |
| [[reference/blocks/math/deg_to_rad\|Deg to Rad]] | Turn an angle from degrees into radians. |
| [[reference/blocks/math/determinant\|Determinant]] | Get the determinant of a square matrix. |
| [[reference/blocks/math/distribution\|Distribution]] | Get the density, the probability or the quantile of a random value. |
| [[reference/blocks/math/erf\|Error Function]] | Get the error function of a number. |
| [[reference/blocks/math/gain\|Gain]] | Multiply a signal by a number. |
| [[reference/blocks/math/gamma\|Gamma]] | Get the gamma function of a number, its logarithm or its digamma. |
| [[reference/blocks/math/hypot\|Hypot]] | Get the length of the long side from the two short ones. |
| [[reference/blocks/math/identity\|Identity]] | Make an identity matrix. |
| [[reference/blocks/math/inverse\|Inverse]] | Get the inverse of a square matrix. |
| [[reference/blocks/math/lerp\|Lerp]] | Get a value between two others. |
| [[reference/blocks/math/map_range\|Map Range]] | Turn a number from one range into another. |
| [[reference/blocks/math/multiply\|Matrix multiply]] | Multiply two matrices. |
| [[reference/blocks/math/min_max\|Min / Max]] | Get the smallest or the largest of several numbers. |
| [[reference/blocks/math/rad_to_deg\|Rad to Deg]] | Turn an angle from radians into degrees. |
| [[reference/blocks/math/random_boolean\|Random Boolean]] | Give 1 or 0 by chance. |
| [[reference/blocks/math/random_number\|Random Number]] | Give a random number between two limits. |
| [[reference/blocks/math/round\|Round]] | Round a number to a whole one. |
| [[reference/blocks/math/saturation\|Saturation]] | Keep a signal between a minimum and a maximum. |
| [[reference/blocks/math/scale\|Scale matrix]] | Multiply a matrix by a number. |
| [[reference/blocks/math/signal_switch\|Signal switch]] | Pass one of two signals on, chosen by a third. |
| [[reference/blocks/math/size\|Size]] | Get the number of rows and columns of a matrix. |
| [[reference/blocks/math/solve\|Solve]] | Solve a system of linear equations. |
| [[reference/blocks/math/sum\|Sum]] | Add signals, or take them away. |
| [[reference/blocks/math/threshold\|Threshold]] | Tell when a signal is above a level. |
| [[reference/blocks/math/transpose\|Transpose]] | Swap the rows and the columns of a matrix. |
| [[reference/blocks/math/wrap_angle\|Wrap Angle]] | Bring an angle back into one turn. |

### Discrete blocks

Blocks that work in samples, as a computer does, and a switch with two levels. See [[reference/blocks/discrete/index|Discrete blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/discrete/discrete_integrator\|Discrete integrator]] | Add up samples over time. |
| [[reference/blocks/discrete/rate_transition\|Rate transition]] | Hand a signal on to a part that works at another rate. |
| [[reference/blocks/discrete/relay\|Relay]] | Switch on at one level and off at another. |
| [[reference/blocks/discrete/unit_delay\|Unit delay]] | Give the sample before. |
| [[reference/blocks/discrete/zoh\|Zero-order hold]] | Take samples of a signal and hold each until the next. |

### Signal blocks

Waves, steps, ramps and pulses, a block for your own formula, and a spectrum. See [[reference/blocks/signal/index|Signal blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/signal/clock\|Clock]] | Give the time of the run. |
| [[reference/blocks/signal/ease\|Ease]] | Make a movement start and end gently. |
| [[reference/blocks/signal/function\|f(t)]] | Compute any formula you type. |
| [[reference/blocks/signal/fft\|FFT]] | Find the frequencies in a signal. |
| [[reference/blocks/signal/pulse\|Pulse]] | Switch on for a part of each period. |
| [[reference/blocks/signal/ramp\|Ramp]] | Rise steadily from a time on. |
| [[reference/blocks/signal/sine\|Sine]] | Make a smooth wave. |
| [[reference/blocks/signal/square\|Square]] | Change back and forth between two values. |
| [[reference/blocks/signal/step\|Step]] | Jump from 0 to a value at a time. |

### List blocks

Lists of numbers and lists of points: make them, and take items, totals and coordinates out of them. See [[reference/blocks/list/index|List blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/list/aggregate\|Aggregate]] | Get the sum, the mean, the smallest or the largest number of a list. |
| [[reference/blocks/list/coordinates\|Coordinates]] | Take points apart into lists of coordinates. |
| [[reference/blocks/list/item\|Item]] | Take one item out of a list. |
| [[reference/blocks/list/list_length\|List Length]] | Count the items of a list. |
| [[reference/blocks/list/points\|Points]] | Join lists of coordinates into points. |
| [[reference/blocks/list/range\|Range]] | Make a list of evenly spaced numbers between two ends. |
| [[reference/blocks/list/series\|Series]] | Make a list of numbers with a fixed step. |

### Text blocks

Put texts together, cut them, search them and change their letters. See [[reference/blocks/string/index|Text blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/string/change_case\|Change Case]] | Write a text in capital or small letters. |
| [[reference/blocks/string/concat\|Concat]] | Join values into one text. |
| [[reference/blocks/string/format\|Format]] | Fill values into a sentence. |
| [[reference/blocks/string/length\|Length]] | Count the letters of a text. |
| [[reference/blocks/string/replace\|Replace]] | Replace a word or a sign in a text. |
| [[reference/blocks/string/split\|Split]] | Take a text apart at a sign. |
| [[reference/blocks/string/substring\|Substring]] | Take a piece out of a text. |
| [[reference/blocks/string/text_test\|Text Test]] | Test whether a text contains another one. |
| [[reference/blocks/string/trim\|Trim]] | Take the spaces off the ends of a text. |

### Board blocks

See values on the Board while a flow runs, and work the flow by hand. See [[reference/blocks/board/index|Board blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/board/view3d\|3D view]] | Show the station's scene on the Board. |
| [[reference/blocks/board/choice\|Choice]] | Pick one of several options by hand during a run. |
| [[reference/blocks/board/display\|Display]] | Show the latest value of a signal. |
| [[reference/blocks/board/gauge\|Gauge]] | Show a number on a dial with a needle. |
| [[reference/blocks/board/graph\|Graph]] | Plot a signal over time. |
| [[reference/blocks/board/knob\|Knob]] | Set a number by hand during a run, on a knob. |
| [[reference/blocks/board/lamp\|Lamp]] | Light up when a value passes a limit. |
| [[reference/blocks/board/level\|Level]] | Show a number as a bar that fills. |
| [[reference/blocks/board/scope\|Scope]] | Compare signals over time, with axes, zoom and cursors. |
| [[reference/blocks/board/slider\|Slider]] | Set a number by hand during a run. |
| [[reference/blocks/board/speaker\|Speaker]] | Play a signal as sound. |
| [[reference/blocks/board/switch\|Switch]] | Switch something on and off by hand during a run. |

### Pins blocks

Read the sensors on a board's pins and drive what is wired to them. See [[reference/blocks/pins/index|Pins blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/pins/analog_in\|Analog input]] | Read a voltage on a pin of the board. |
| [[reference/blocks/pins/board\|Board picture]] | Show the flow's board on the Board, with the pins its blocks are on. |
| [[reference/blocks/pins/digital_in\|Digital input]] | Read a button or a switch. |
| [[reference/blocks/pins/digital_out\|Digital output]] | Switch a light or a relay. |
| [[reference/blocks/pins/distance_sensor\|Distance sensor]] | Measure a distance with an ultrasonic sensor. |
| [[reference/blocks/pins/encoder\|Encoder]] | Read the angle and the speed of a shaft. |
| [[reference/blocks/pins/pwm_out\|PWM output]] | Drive a motor driver, a heater or a light by a share of the time. |
| [[reference/blocks/pins/servo\|Servo]] | Turn a hobby servo to an angle. |

### Step blocks

Start paths, wait, repeat and stop: what happens one thing after another. See [[reference/blocks/step/index|Step blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/step/join\|Join]] | Wait for several paths, then go on as one. |
| [[reference/blocks/step/repeat\|Repeat]] | Send a path round a loop a number of times. |
| [[reference/blocks/step/say\|Say]] | Write a line to the Console as a path passes. |
| [[reference/blocks/step/signal_step\|Signal → Step]] | Start a path when a signal goes to 1, or back to 0. |
| [[reference/blocks/step/start\|Start]] | Start a path once, when the run begins. |
| [[reference/blocks/step/step_signal\|Step → Signal]] | Set a signal to a value when a path passes. |
| [[reference/blocks/step/stop\|Stop]] | End the whole run when a path arrives. |
| [[reference/blocks/step/wait\|Wait]] | Hold a path for some seconds. |
| [[reference/blocks/step/when\|When]] | Start a path each time a condition begins to hold, or ends. |
| [[reference/blocks/step/while\|While]] | Send a path round a loop while a condition holds. |

### Subsystem blocks

Give a subsystem or a story its inputs and outputs. See [[reference/blocks/group/index|Subsystem blocks]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/group/inport\|In]] | Give a subsystem an input. |
| [[reference/blocks/group/outport\|Out]] | Give a subsystem an output. |

## Optional toolkits

You install these when you need them: [[guides/run/install-toolkits|Install a toolkit]]. Their blocks have pages of their own.

| Toolkit | What it brings |
| --- | --- |
| [control](https://paperboatlab.org/toolkits/control/) | Filters, nonlinear blocks, state-space design and estimation, and model predictive control. |
| [optimization](https://paperboatlab.org/toolkits/optimization/) | Linear, quadratic and nonlinear programs, each solved as one step of a step flow. |
| [opencv](https://paperboatlab.org/toolkits/opencv/) | Image processing, and an instrument for images on the Board. |
| [meshop](https://paperboatlab.org/toolkits/meshop/) | Operations on triangle meshes. |

When an optional toolkit has a type of block that is built in, the built-in one stays, and the station's log says that the other was skipped.

## Related information

- **Topics:** [[guides/write/add-and-wire-blocks|Add and wire blocks]], [[guides/write/use-variables|Use variables]], [[guides/stations/index|Write stations]]
- **Concepts:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[concepts/flows-and-stations|Flows and stations]]
