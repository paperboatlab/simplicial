# Blocks

Every built-in block, by toolkit, each with a page of its own.

## Built-in toolkits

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
| [[reference/blocks/base/boolean\|Boolean]] | Give on or off, as 1 or 0. |
| [[reference/blocks/base/comment\|Note]] | Write a note on the canvas. |
| [[reference/blocks/base/compare\|Compare]] | Test how two numbers compare. |
| [[reference/blocks/base/constant\|Number]] | Give a number you set. |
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
| [[reference/blocks/base/now\|Now]] | Give the time of the run, in milliseconds. |
| [[reference/blocks/base/or\|Or]] | Test whether at least one of several conditions holds. |
| [[reference/blocks/base/text\|Text]] | Give a piece of text you set. |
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
| [[reference/blocks/math/matrix_constant\|Matrix]] | Give a matrix that you type. |
| [[reference/blocks/math/min_max\|Min / Max]] | Get the smallest or the largest of several numbers. |
| [[reference/blocks/math/multiply\|Matrix multiply]] | Multiply two matrices. |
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

### Discrete

The discrete blocks, as Simulink's Discrete library: `unit_delay` (z⁻¹: its input at its last hit, any value), `zoh` (sample and hold), `discrete_integrator` (forward, backward or trapezoidal, with limits and a reset), `relay` (a switch with hysteresis) and `rate_transition` (between rates: hold, or one period late for a deterministic transfer). They are built in and come with every catalog. See [[reference/blocks/discrete/index|Discrete]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/discrete/discrete_integrator\|Discrete integrator]] | Sums its input times the step (or sample\_time): forward, backward or trapezoid. lower \< upper limits it (equal: none); reset \> 0.5 returns it to initial. |
| [[reference/blocks/discrete/rate_transition\|Rate transition]] | Between rates: takes its input at its own hits and holds it, or (delay) gives the one from its previous hit. |
| [[reference/blocks/discrete/relay\|Relay]] | A switch with hysteresis: on\_value once the input reaches on\_at, off\_value once it falls to off\_at. |
| [[reference/blocks/discrete/unit_delay\|Unit delay]] | Its input at its last hit (z⁻¹), its initial value before: every sample\_time s, or the clock step (0). |
| [[reference/blocks/discrete/zoh\|Zero-order hold]] | Samples its input every sample\_time and holds it: what a digital controller sees. |

### signal

Signals f(t). `t` is the block's input `t` when wired (a step's `progress`, so the signal follows the step's own time), else the run clock. All output `y` except `clock` (out `t`). See [[reference/blocks/signal/index|signal]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/signal/clock\|Clock]] | The run's time, in seconds. |
| [[reference/blocks/signal/fft\|FFT]] | The amplitude spectrum of the last N samples of u (pocketfft), and its strongest frequency. rate 0 reads the run clock's. |
| [[reference/blocks/signal/pulse\|Pulse]] | A pulse train: amplitude for width % of each period, from delay on. |
| [[reference/blocks/signal/sine\|Sine]] | A smooth wave: amplitude, frequency, phase. |
| [[reference/blocks/signal/step\|Step]] | Jumps to a value at a time. |
| [[reference/blocks/signal/ramp\|Ramp]] | Rises steadily from a start. |
| [[reference/blocks/signal/square\|Square]] | Flips between plus and minus its amplitude. |
| [[reference/blocks/signal/ease\|Ease]] | Shapes a 0–1 progress into a smooth curve. |
| [[reference/blocks/signal/function\|f(t)]] | Any f(t) you type. |

### list

Lists on the wires. A port of type `numbers` carries a list of numbers (any length); one of type `points` a list of points (one row per point, `[x, z]`). A list wire is drawn heavier than a signal's (a points wire also broken), and a list port's dot is a double ring. See [[reference/blocks/list/index|list]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/list/aggregate\|Aggregate]] | One number from its list: the sum, mean, min or max. Of points, one per coordinate (the mean is the centroid, min and max the corners of the bounding box). |
| [[reference/blocks/list/coordinates\|Coordinates]] | Splits a list of points into lists of coordinates, one output per name. |
| [[reference/blocks/list/item\|Item]] | The item of its list at index (0 the first, -1 the last); input i, when wired, is the index. |
| [[reference/blocks/list/list_length\|List Length]] | How many items its list has (numbers, or points in the points form). |
| [[reference/blocks/list/points\|Points]] | Joins lists of coordinates into a list of points, one input per name. |
| [[reference/blocks/list/range\|Range]] | A list of count numbers evenly spaced from start to stop, both included. |
| [[reference/blocks/list/series\|Series]] | A list of count numbers: start, then each one step more. |

### string

Text on the wires: formatting, joining, splitting, searching and changing case. `format` makes its inputs from the placeholders in its template (`"{first} {last}"`), `concat` joins any values as text, and `text_test` is a magic block: a 1 or 0 in its signal form, a `yes`/`no` branch in its step form. See [[reference/blocks/string/index|string]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/string/change_case\|Change Case]] | Converts text to upper, lower, or title case. |
| [[reference/blocks/string/concat\|Concat]] | Concatenates its inputs formatted as text. |
| [[reference/blocks/string/format\|Format]] | Fills template string with values from dynamic input sockets. |
| [[reference/blocks/string/length\|Length]] | Returns the character count of text. |
| [[reference/blocks/string/replace\|Replace]] | Replaces occurrences of find with replace in text. |
| [[reference/blocks/string/split\|Split]] | Splits text by delimiter into tokens, a numeric vector, and count. |
| [[reference/blocks/string/substring\|Substring]] | Extracts a substring from text. |
| [[reference/blocks/string/text_test\|Text Test]] | Tests if text contains, starts with, or ends with a query string. |
| [[reference/blocks/string/trim\|Trim]] | Trims leading and/or trailing whitespace from text. |

### board

The blocks the Board shows: monitors drawn as instruments, and controls the user works during a run. See [Run](https://paperboatlab.org/apps/simplicial/user_manual.html#run) for how the Board follows a run. See [[reference/blocks/board/index|board]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/board/choice\|Choice]] | Pick one option on the Board; outputs its index and name. |
| [[reference/blocks/board/display\|Display]] | Shows its latest value on the Board. |
| [[reference/blocks/board/graph\|Graph]] | Plots its input over time on the Board. |
| [[reference/blocks/board/lamp\|Lamp]] | Lights on the Board while its input passes a threshold; can latch until the run ends. |
| [[reference/blocks/board/scope\|Scope]] | Plots several signals over time to study: axes, zoom, cursors, triggers. |
| [[reference/blocks/board/speaker\|Speaker]] | Plays a control step's PCM vector through the browser's audio output. |
| [[reference/blocks/board/switch\|Switch]] | A board switch: toggle (click to flip) or momentary (press and hold). |
| [[reference/blocks/board/view3d\|3D view]] | Shows the Station's 3D scene — its objects and meshes — on the Board. |

### step

The path of a Step flow (`flows = ["step"]`): control passes along step wires from one block to the next. Hats start a path: `start` once, `when` each time its signal `cond` rises. Then `wait`, `repeat` (leaves by `loop` `times` times, then by `done`), `while`, `say`, `join` and `stop`, which ends the whole run. To branch, use a [base](../base/index.md) logic block in its step form. See [Flows](https://paperboatlab.org/apps/simplicial/user_manual.html#flow). See [[reference/blocks/step/index|step]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/step/join\|Join]] | Waits for paths to arrive, then goes on as one. |
| [[reference/blocks/step/repeat\|Repeat]] | Leaves by loop a number of times, then by done; count is the lap. |
| [[reference/blocks/step/say\|Say]] | Writes a line to the Console as the path passes. |
| [[reference/blocks/step/signal_step\|Signal → Step]] | Turns a 0/1 (boolean) signal into a step: starts a path when it rises (or falls). |
| [[reference/blocks/step/start\|Start]] | Starts a path once, when the run begins. |
| [[reference/blocks/step/step_signal\|Step → Signal]] | Sets its signal y to value when a path passes, and holds it until one passes again. |
| [[reference/blocks/step/stop\|Stop]] | Ends the whole run. |
| [[reference/blocks/step/wait\|Wait]] | Holds the path for a while. |
| [[reference/blocks/step/when\|When]] | Starts a path each time its condition rises (or falls): a key, a threshold. |
| [[reference/blocks/step/while\|While]] | Leaves by loop while its condition holds. |

### group

A subsystem's or story's ports, as blocks inside it. `inport` (In) is an input: a port on the group's block outside, and its value inside. `outport` (Out) is an output: what is wired to it inside leaves by a port outside. Each port is named by the block's `name` (else In 1, Out 2… in the order they stand inside, top to bottom). Both pass their value through unchanged, of any type. Every station's catalog has them, without importing `group`. See [Flows](https://paperboatlab.org/apps/simplicial/user_manual.html#flow). See [[reference/blocks/group/index|group]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/group/inport\|In]] | An input of the subsystem or story it is in: a port on the group's block outside, named by name, and its value here. |
| [[reference/blocks/group/outport\|Out]] | An output of the subsystem or story it is in: what is wired to it leaves by a port on the group's block outside, named by name. |

## Contents

### Built-in toolkits

```toctree
[[reference/blocks/continuous/index]]
[[reference/blocks/base/index]]
[[reference/blocks/math/index]]
[[reference/blocks/discrete/index]]
[[reference/blocks/signal/index]]
[[reference/blocks/list/index]]
[[reference/blocks/string/index]]
[[reference/blocks/board/index]]
[[reference/blocks/step/index]]
[[reference/blocks/group/index]]
```
