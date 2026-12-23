# Blocks

Every built-in block, by toolkit, each with a page of its own.

## Built-in toolkits

### Continuous

The continuous blocks, as Simulink's Continuous library: `integrator` (an initial value, optional `limit` between `lower` and `upper`, and a `reset` input whose rising edge puts it back to its initial value), `derivative` (filtered, s / (tau s + 1)), `transfer_fn`, `zpk` (zeros, poles and gain), `state_space`, `pid` and `transport_delay`. They are built in and come with every catalog. See [[reference/blocks/continuous/index|Continuous]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/continuous/derivative\|Derivative]] | The rate of change of its input, filtered: s / (tau s + 1). |
| [[reference/blocks/continuous/integrator\|Integrator]] | Accumulates its input over time: y' = u from its initial value. Limit holds it between lower and upper; a rising reset puts it back to its initial value. A feedback loop may pass through it. |
| [[reference/blocks/continuous/pid\|PID]] | Drives an error to zero: proportional, integral and derivative terms. n filters the derivative; u\_min \< u\_max limits the output, with anti-windup (clamp or back\_calc with kt). Equal limits: none. |
| [[reference/blocks/continuous/state_space\|State space]] | A state-space model: x' = A x + B u and y = C x + D u for s, or x\[k+1\] = A x + B u and y = C x + D u for z. A is n x n, B n x m, C p x n, D p x m, and x0 is the initial state. |
| [[reference/blocks/continuous/transfer_fn\|Transfer function]] | A transfer function H(s) or H(z) from its numerator and denominator coefficients (descending powers). s: integrated (controllable canonical form) or discretized by Tustin; z: direct form II transposed. |
| [[reference/blocks/continuous/transport_delay\|Transport delay]] | Its input delay seconds ago (y = u(t − delay)), its initial value until then. |
| [[reference/blocks/continuous/zpk\|Zero-pole-gain]] | A transfer function from its zeros, poles and gain: k Π(s − z) / Π(s − p). Roots like -1 or -2+3j. |

### base

What every domain needs, in every flow type: values of each datatype, keys, type conversions, time and logic. Import it in a descriptor with `import = ["base"]`. See [[reference/blocks/base/index|base]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/base/and\|And]] | Holds when all of its inputs hold. |
| [[reference/blocks/base/boolean\|Boolean]] | On or off: 1 or 0. |
| [[reference/blocks/base/comment\|Note]] | A canvas note or annotation card. |
| [[reference/blocks/base/compare\|Compare]] | Compares a with b: greater, less, equal… |
| [[reference/blocks/base/constant\|Number]] | A number you set. |
| [[reference/blocks/base/delay\|Delay]] | Delays values by delay milliseconds. |
| [[reference/blocks/base/demux\|Demux]] | Splits a vector into numbers, one output per name. |
| [[reference/blocks/base/from_series\|From series]] | Plays a signal saved in a results file (.pbr). |
| [[reference/blocks/base/if\|If]] | Picks a or b by a condition; on a Step flow, branches the path. |
| [[reference/blocks/base/in_range\|In Range]] | Holds when u is between min and max. |
| [[reference/blocks/base/interval\|Interval]] | Pulses 1.0 periodically every interval milliseconds. |
| [[reference/blocks/base/key\|Key]] | 1 while a key is held down in the app. |
| [[reference/blocks/base/key_hold\|Key Hold]] | Outputs 1 while a key is held, plus the duration in seconds. |
| [[reference/blocks/base/mux\|Mux]] | Joins numbers into one vector, one input per name. |
| [[reference/blocks/base/not\|Not]] | Holds when its input doesn't. |
| [[reference/blocks/base/now\|Now]] | Current run clock in milliseconds. |
| [[reference/blocks/base/or\|Or]] | Holds when any of its inputs holds. |
| [[reference/blocks/base/text\|Text]] | A piece of text you set. |
| [[reference/blocks/base/timeout\|Timeout]] | Outputs 1.0 after a delay in milliseconds has elapsed. |
| [[reference/blocks/base/to_boolean\|To Boolean]] | Truthiness coercion: non-zero numbers and non-empty values become 1, else 0. |
| [[reference/blocks/base/to_number\|To Number]] | Converts any value or text to a number, or uses a fallback. |
| [[reference/blocks/base/to_series\|To series]] | Records its input as a series in the run's results. |
| [[reference/blocks/base/to_text\|To Text]] | Converts numbers, booleans, or lists to formatted text. |
| [[reference/blocks/base/type_of\|Type Of]] | Returns the type name: number, text, vector, table, handle, or empty. |
| [[reference/blocks/base/variable\|Variable]] | A variable's value: constant for the run, or live if the variable is tunable. |
| [[reference/blocks/base/xor\|Xor]] | Holds when exactly one of a or b holds. |

### math

Pointwise arithmetic and math on signals, special functions and matrices. All but the two random blocks and the matrix blocks are [elementwise](https://paperboatlab.org/apps/simplicial/stations.html#the-definition): wire a vector in and each output is a vector. See [[reference/blocks/math/index|math]].

| Block | What it does |
| --- | --- |
| [[reference/blocks/math/absolute\|Absolute]] | Computes the absolute value of u. |
| [[reference/blocks/math/angle_diff\|Angle Diff]] | Computes the shortest signed difference (a - b) normalized to \[-pi, pi\]. |
| [[reference/blocks/math/arithmetic\|Arithmetic]] | Applies an arithmetic operator to a and b. |
| [[reference/blocks/math/atan2\|Atan2]] | Computes the 2-argument arctangent atan2(y, x) in radians. |
| [[reference/blocks/math/bessel\|Bessel]] | The Bessel function of u, of the chosen kind and order (Boost.Math). |
| [[reference/blocks/math/clamp\|Clamp]] | Restricts u between min and max. |
| [[reference/blocks/math/deadband\|Deadband]] | Suppresses signals within \[-width, +width\]. |
| [[reference/blocks/math/deg_to_rad\|Deg to Rad]] | Converts an angle from degrees to radians. |
| [[reference/blocks/math/determinant\|Determinant]] | The determinant of a square matrix. |
| [[reference/blocks/math/distribution\|Distribution]] | The pdf, cdf or quantile of a normal, uniform or exponential distribution (Boost.Math). |
| [[reference/blocks/math/erf\|Error Function]] | The error function of u (Boost.Math). |
| [[reference/blocks/math/gain\|Gain]] | Multiplies its input by k. |
| [[reference/blocks/math/gamma\|Gamma]] | The gamma, log-gamma or digamma function of u (Boost.Math). |
| [[reference/blocks/math/hypot\|Hypot]] | Computes the Euclidean distance hypot(a, b) = sqrt(a\*a + b\*b). |
| [[reference/blocks/math/identity\|Identity]] | The n × n identity matrix: ones on the diagonal, zeros elsewhere. |
| [[reference/blocks/math/inverse\|Inverse]] | The inverse of a square, non-singular matrix (A⁻¹). |
| [[reference/blocks/math/lerp\|Lerp]] | Linearly interpolates between a and b by factor t. |
| [[reference/blocks/math/map_range\|Map Range]] | Maps u linearly from \[in\_min, in\_max\] to \[out\_min, out\_max\]. |
| [[reference/blocks/math/matrix_constant\|Matrix]] | A matrix from its rows: "1 2; 3 4" (commas, newlines and brackets are welcome). |
| [[reference/blocks/math/min_max\|Min / Max]] | Selects the minimum or maximum among inputs. |
| [[reference/blocks/math/multiply\|Matrix multiply]] | The matrix product A·B; the inner dimensions must agree. |
| [[reference/blocks/math/rad_to_deg\|Rad to Deg]] | Converts an angle from radians to degrees. |
| [[reference/blocks/math/random_boolean\|Random Boolean]] | Generates random booleans with probability p. |
| [[reference/blocks/math/random_number\|Random Number]] | Generates random numbers between min and max. |
| [[reference/blocks/math/round\|Round]] | Rounds u to an integer using the chosen mode. |
| [[reference/blocks/math/saturation\|Saturation]] | Keeps its input between a minimum and a maximum. |
| [[reference/blocks/math/scale\|Scale matrix]] | Multiplies every element of a matrix by k. |
| [[reference/blocks/math/signal_switch\|Signal switch]] | u1 when u2 meets the criterion (u2 ≥ threshold by default), else u3. |
| [[reference/blocks/math/size\|Size]] | The shape of a matrix: how many rows and columns it has. |
| [[reference/blocks/math/solve\|Solve]] | Solves A·x = B for x (MATLAB's A \\ B); A must be square and non-singular. |
| [[reference/blocks/math/sum\|Sum]] | Adds a and b. |
| [[reference/blocks/math/threshold\|Threshold]] | 1 above a level, else 0. |
| [[reference/blocks/math/transpose\|Transpose]] | The transpose of a matrix: rows become columns. |
| [[reference/blocks/math/wrap_angle\|Wrap Angle]] | Wraps an angle in radians into the range \[-pi, pi\]. |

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
