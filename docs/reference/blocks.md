# Blocks

Every block, by toolkit: 117 built in and 77 in the optional toolkits. A station adds blocks of its own. Each toolkit's own reference gives the settings of each block. Add optional toolkits as in [[guides/run/install-toolkits]].

| Toolkit | Blocks | Comes |
| --- | --- | --- |
| base | 26 | built in |
| signal | 9 | built in |
| math | 34 | built in |
| continuous | 7 | built in |
| discrete | 5 | built in |
| list | 7 | built in |
| string | 9 | built in |
| board | 8 | built in |
| step | 10 | built in |
| group | 2 | built in |
| control | 31 | optional |
| optimization | 3 | optional |
| opencv | 37 | optional |
| meshop | 6 | optional |

## base

Logic, values, time, keys and signals in the results. [Reference for base](https://paperboatlab.org/toolkits/base/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| And | `and` | `a`, `b` → `y` | Holds when all of its inputs hold. |
| Boolean | `boolean` | none → `y` | On or off: 1 or 0. |
| Compare | `compare` | `a`, `b` → `y` | Compares a with b: greater, less, equal… |
| Delay | `delay` | `in` → `y` | Delays values by delay milliseconds. |
| Demux | `demux` | `u` → `a`, `b` | Splits a vector into numbers, one output per name. |
| From series | `from_series` | none → `y` | Plays a signal saved in a results file (.pbr). |
| If | `if` | `cond`, `a`, `b` → `y` | Picks a or b by a condition; on a Step flow, branches the path. |
| In Range | `in_range` | `u`, `min`, `max` → `y` | Holds when u is between min and max. |
| Interval | `interval` | `start`, `stop` → `y` | Pulses 1.0 periodically every interval milliseconds. |
| Key | `key` | none → `pressed` | 1 while a key is held down in the app. |
| Key Hold | `key_hold` | none → `held`, `duration` | Outputs 1 while a key is held, plus the duration in seconds. |
| Mux | `mux` | `a`, `b` → `y` | Joins numbers into one vector, one input per name. |
| Not | `not` | `u` → `y` | Holds when its input doesn't. |
| Note | `comment` | none → none | A canvas note or annotation card. |
| Now | `now` | none → `y` | Current run clock in milliseconds. |
| Number | `constant` | none → `y` | A number you set. |
| Or | `or` | `a`, `b` → `y` | Holds when any of its inputs holds. |
| Text | `text` | none → `y` | A piece of text you set. |
| Timeout | `timeout` | `reset` → `y` | Outputs 1.0 after a delay in milliseconds has elapsed. |
| To Boolean | `to_boolean` | `in` → `y` | Truthiness coercion: non-zero numbers and non-empty values become 1, else 0. |
| To Number | `to_number` | `in`, `fallback` → `y` | Converts any value or text to a number, or uses a fallback. |
| To series | `to_series` | `u` → none | Records its input as a series in the run's results. |
| To Text | `to_text` | `in` → `y` | Converts numbers, booleans, or lists to formatted text. |
| Type Of | `type_of` | `in` → `y` | Returns the type name: number, text, vector, table, handle, or empty. |
| Variable | `variable` | none → `y` | A variable's value: constant for the run, or live if the variable is tunable. |
| Xor | `xor` | `a`, `b` → `y` | Holds when exactly one of a or b holds. |

## signal

Sources and signal shapes. [Reference for signal](https://paperboatlab.org/toolkits/signal/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| Clock | `clock` | `t` → `t` | The run's time, in seconds. |
| Ease | `ease` | `t` → `y` | Shapes a 0–1 progress into a smooth curve. |
| f(t) | `function` | `t` → `y` | Any f(t) you type. |
| FFT | `fft` | `u` → `magnitude`, `peak_hz` | The amplitude spectrum of the last N samples of u (pocketfft), and its strongest frequency. rate 0 reads the run clock's. |
| Pulse | `pulse` | `t` → `y` | A pulse train: amplitude for width % of each period, from delay on. |
| Ramp | `ramp` | `t` → `y` | Rises steadily from a start. |
| Sine | `sine` | `t` → `y` | A smooth wave: amplitude, frequency, phase. |
| Square | `square` | `t` → `y` | Flips between plus and minus its amplitude. |
| Step | `step` | `t` → `y` | Jumps to a value at a time. |

## math

Arithmetic, matrices and special functions. [Reference for math](https://paperboatlab.org/toolkits/math/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| Absolute | `absolute` | `u` → `y` | Computes the absolute value of u. |
| Angle Diff | `angle_diff` | `a`, `b` → `y` | Computes the shortest signed difference (a - b) normalized to [-pi, pi]. |
| Arithmetic | `arithmetic` | `a`, `b` → `y` | Applies an arithmetic operator to a and b. |
| Atan2 | `atan2` | `y`, `x` → `y` | Computes the 2-argument arctangent atan2(y, x) in radians. |
| Bessel | `bessel` | `u` → `y` | The Bessel function of u, of the chosen kind and order (Boost.Math). |
| Clamp | `clamp` | `u`, `min`, `max` → `y` | Restricts u between min and max. |
| Deadband | `deadband` | `u` → `y` | Suppresses signals within [-width, +width]. |
| Deg to Rad | `deg_to_rad` | `u` → `y` | Converts an angle from degrees to radians. |
| Determinant | `determinant` | `a` → `det` | The determinant of a square matrix. |
| Distribution | `distribution` | `u` → `y` | The pdf, cdf or quantile of a normal, uniform or exponential distribution (Boost.Math). |
| Error Function | `erf` | `u` → `y` | The error function of u (Boost.Math). |
| Gain | `gain` | `u` → `y` | Multiplies its input by k. |
| Gamma | `gamma` | `u` → `y` | The gamma, log-gamma or digamma function of u (Boost.Math). |
| Hypot | `hypot` | `a`, `b` → `y` | Computes the Euclidean distance hypot(a, b) = sqrt(a*a + b*b). |
| Identity | `identity` | none → `y` | The n × n identity matrix: ones on the diagonal, zeros elsewhere. |
| Inverse | `inverse` | `a` → `y` | The inverse of a square, non-singular matrix (A⁻¹). |
| Lerp | `lerp` | `a`, `b`, `t` → `y` | Linearly interpolates between a and b by factor t. |
| Map Range | `map_range` | `u`, `in_min`, `in_max`, `out_min`, `out_max` → `y` | Maps u linearly from [in_min, in_max] to [out_min, out_max]. |
| Matrix | `matrix_constant` | none → `y` | A matrix from its rows: "1 2; 3 4" (commas, newlines and brackets are welcome). |
| Matrix multiply | `multiply` | `a`, `b` → `y` | The matrix product A·B; the inner dimensions must agree. |
| Min / Max | `min_max` | `a`, `b` → `y` | Selects the minimum or maximum among inputs. |
| Rad to Deg | `rad_to_deg` | `u` → `y` | Converts an angle from radians to degrees. |
| Random Boolean | `random_boolean` | `p` → `y` | Generates random booleans with probability p. |
| Random Number | `random_number` | `min`, `max` → `y` | Generates random numbers between min and max. |
| Round | `round` | `u` → `y` | Rounds u to an integer using the chosen mode. |
| Saturation | `saturation` | `u` → `y` | Keeps its input between a minimum and a maximum. |
| Scale matrix | `scale` | `a` → `y` | Multiplies every element of a matrix by k. |
| Signal switch | `signal_switch` | `u1`, `u2`, `u3` → `y` | u1 when u2 meets the criterion (u2 ≥ threshold by default), else u3. |
| Size | `size` | `a` → `rows`, `cols` | The shape of a matrix: how many rows and columns it has. |
| Solve | `solve` | `a`, `b` → `x` | Solves A·x = B for x (MATLAB's A \ B); A must be square and non-singular. |
| Sum | `sum` | `a`, `b` → `y` | Adds a and b. |
| Threshold | `threshold` | `u` → `y` | 1 above a level, else 0. |
| Transpose | `transpose` | `a` → `y` | The transpose of a matrix: rows become columns. |
| Wrap Angle | `wrap_angle` | `u` → `y` | Wraps an angle in radians into the range [-pi, pi]. |

## continuous

Continuous dynamics. Every station has them. [Reference for continuous](https://paperboatlab.org/toolkits/continuous/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| Derivative | `derivative` | `u` → `y` | The rate of change of its input, filtered: s / (tau s + 1). |
| Integrator | `integrator` | `u`, `reset` → `y` | Accumulates its input over time: y' = u from its initial value. Limit holds it between lower and upper; a rising reset puts it back to its initial value. A feedback loop may pass through it. |
| PID | `pid` | `e` → `u` | Drives an error to zero: proportional, integral and derivative terms. n filters the derivative; u_min < u_max limits the output, with anti-windup (clamp or back_calc with kt). Equal limits: none. |
| State space | `state_space` | `u` → `y`, `x` | A state-space model: x' = A x + B u and y = C x + D u for s, or x[k+1] = A x + B u and y = C x + D u for z. A is n x n, B n x m, C p x n, D p x m, and x0 is the initial state. |
| Transfer function | `transfer_fn` | `u` → `y` | A transfer function H(s) or H(z) from its numerator and denominator coefficients (descending powers). s: integrated (controllable canonical form) or discretized by Tustin; z: direct form II transposed. |
| Transport delay | `transport_delay` | `u` → `y` | Its input delay seconds ago (y = u(t − delay)), its initial value until then. |
| Zero-pole-gain | `zpk` | `u` → `y` | A transfer function from its zeros, poles and gain: k Π(s − z) / Π(s − p). Roots like -1 or -2+3j. |

## discrete

Sampled dynamics. Every station has them. [Reference for discrete](https://paperboatlab.org/toolkits/discrete/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| Discrete integrator | `discrete_integrator` | `u`, `reset` → `y` | Sums its input times the step (or sample_time): forward, backward or trapezoid. lower < upper limits it (equal: none); reset > 0.5 returns it to initial. |
| Rate transition | `rate_transition` | `u` → `y` | Between rates: takes its input at its own hits and holds it, or (delay) gives the one from its previous hit. |
| Relay | `relay` | `u` → `y` | A switch with hysteresis: on_value once the input reaches on_at, off_value once it falls to off_at. |
| Unit delay | `unit_delay` | `u` → `y` | Its input at its last hit (z⁻¹), its initial value before: every sample_time s, or the clock step (0). |
| Zero-order hold | `zoh` | `u` → `y` | Samples its input every sample_time and holds it: what a digital controller sees. |

## list

Lists and points. [Reference for list](https://paperboatlab.org/toolkits/list/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| Aggregate | `aggregate` | `list` → `y` | One number from its list: the sum, mean, min or max. Of points, one per coordinate (the mean is the centroid, min and max the corners of the bounding box). |
| Coordinates | `coordinates` | `points` → `x`, `y` | Splits a list of points into lists of coordinates, one output per name. |
| Item | `item` | `list`, `i` → `y` | The item of its list at index (0 the first, -1 the last); input i, when wired, is the index. |
| List Length | `list_length` | `list` → `n` | How many items its list has (numbers, or points in the points form). |
| Points | `points` | `x`, `y` → `points` | Joins lists of coordinates into a list of points, one input per name. |
| Range | `range` | none → `y` | A list of count numbers evenly spaced from start to stop, both included. |
| Series | `series` | none → `y` | A list of count numbers: start, then each one step more. |

## string

Text. [Reference for string](https://paperboatlab.org/toolkits/string/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| Change Case | `change_case` | `text` → `y` | Converts text to upper, lower, or title case. |
| Concat | `concat` | `a`, `b` → `y` | Concatenates its inputs formatted as text. |
| Format | `format` | none → `y` | Fills template string with values from dynamic input sockets. |
| Length | `length` | `text` → `y` | Returns the character count of text. |
| Replace | `replace` | `text`, `find`, `replace` → `y` | Replaces occurrences of find with replace in text. |
| Split | `split` | `text`, `delimiter` → `y`, `vector`, `count` | Splits text by delimiter into tokens, a numeric vector, and count. |
| Substring | `substring` | `text`, `start`, `length` → `y` | Extracts a substring from text. |
| Text Test | `text_test` | `text`, `test` → `y` | Tests if text contains, starts with, or ends with a query string. |
| Trim | `trim` | `text` → `y` | Trims leading and/or trailing whitespace from text. |

## board

Monitors and controls on the Board. [Reference for board](https://paperboatlab.org/toolkits/board/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| 3D view | `view3d` | none → none | Shows the Station's 3D scene — its objects and meshes — on the Board. |
| Choice | `choice` | none → `y`, `name` | Pick one option on the Board; outputs its index and name. |
| Display | `display` | `in` → none | Shows its latest value on the Board. |
| Graph | `graph` | `in` → none | Plots its input over time on the Board. |
| Lamp | `lamp` | `in` → `y` | Lights on the Board while its input passes a threshold; can latch until the run ends. |
| Scope | `scope` | `a`, `b` → none | Plots several signals over time to study: axes, zoom, cursors, triggers. |
| Speaker | `speaker` | `in` → none | Plays a control step's PCM vector through the browser's audio output. |
| Switch | `switch` | none → `y` | A board switch: toggle (click to flip) or momentary (press and hold). |

## step

The blocks of a step flow. [Reference for step](https://paperboatlab.org/toolkits/step/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| Join | `join` | `in` → `next` | Waits for paths to arrive, then goes on as one. |
| Repeat | `repeat` | `in` → `loop`, `done`, `count` | Leaves by loop a number of times, then by done; count is the lap. |
| Say | `say` | `in`, `value` → `next` | Writes a line to the Console as the path passes. |
| Signal → Step | `signal_step` | `signal` → `next` | Turns a 0/1 (boolean) signal into a step: starts a path when it rises (or falls). |
| Start | `start` | none → `next` | Starts a path once, when the run begins. |
| Step → Signal | `step_signal` | `in` → `next`, `y` | Sets its signal y to value when a path passes, and holds it until one passes again. |
| Stop | `stop` | `in` → none | Ends the whole run. |
| Wait | `wait` | `in` → `next` | Holds the path for a while. |
| When | `when` | `cond` → `next` | Starts a path each time its condition rises (or falls): a key, a threshold. |
| While | `while` | `in`, `cond` → `loop`, `done` | Leaves by loop while its condition holds. |

## group

Ports of a subsystem or story. Every station has them. [Reference for group](https://paperboatlab.org/toolkits/group/).

| Block | Type | Inputs → outputs | What it does |
| --- | --- | --- | --- |
| In | `inport` | `outer` → `y` | An input of the subsystem or story it is in: a port on the group's block outside, named by name, and its value here. |
| Out | `outport` | `u` → `outer` | An output of the subsystem or story it is in: what is wired to it leaves by a port on the group's block outside, named by name. |

## control

Optional. Controllers, filters and estimators. It depends on optimization. [Reference for control](https://paperboatlab.org/toolkits/control/).

| Block | Type | What it does |
| --- | --- | --- |
| Backlash | `backlash` | Gear play: the output moves only once the input crosses a gap of width, then follows at its edge. |
| Biquad | `biquad` | One second-order section from the Audio EQ Cookbook: lowpass, highpass, bandpass, notch, allpass, peak, lowshelf or highshelf at freq with q (and gain_db for peak and shelves). |
| Bode | `bode` | The frequency response of num/den: magnitude in dB (20 log10 \|H\|) and phase in degrees. For z, sample_time sets z = exp(j w sample_time). |
| Continuous to discrete | `c2d` | Discretizes x' = A x + B u at dt: Ad and Bd as matrix text, by zoh (exact for a held input) or tustin. |
| Controllability | `controllability` | The rank of the controllability matrix [B AB ... A^(n-1) B], the system order and whether the system is controllable. A and B are matrix text. |
| Discrete derivative | `discrete_derivative` | The difference of its last two samples over the step (or sample_time); unfiltered, see derivative. |
| Dynamic LP | `lp_step` | Solves a linear program every clock step from a JSON file. |
| Exponential average | `ema` | An exponential moving average: y += alpha (u − y) every step (or sample_time). Smaller alpha, smoother. |
| Filter | `filter` | An IIR filter: Butterworth, Chebyshev I/II or Bessel; lowpass, highpass, bandpass or bandstop. Tustin with prewarped edges by default, so the cutoff is exact at any step. |
| First-order hold | `foh` | Samples its input every sample_time and extends the line through the last two samples between. |
| Friction | `friction` | The friction force at velocity u: Coulomb, viscous, and a Stribeck peak (static) near rest. |
| Kalman filter | `kalman` | A discrete Kalman filter: each sample (every step, or sample_time) it predicts with A, B and u, then corrects with y. Q: process noise, R: measurement noise (a number is that times I). |
| Kalman gain | `kalman_gain` | The steady-state Kalman gain L for process noise Q and measurement noise R, and the error covariance P, as matrix text: the gain an observer takes. |
| Lag | `lag` | Smooths its input with a time constant: a first-order lag. |
| Lead-lag | `lead_lag` | A lead-lag compensator k (s/zero + 1) / (s/pole + 1): lead when zero < pole, lag when zero > pole. |
| LQR | `lqr` | The optimal state-feedback gain K (u = −K x) for weights Q (states) and R (inputs), and the Riccati solution P, as matrix text. A number for Q or R is that times the identity. |
| Median | `median` | The median of its last window samples: removes spikes and keeps edges. |
| Moving average | `moving_average` | The mean of its last window samples (every step, or every sample_time). |
| MPC | `mpc` | Solves a condensed QP every clock step (A, B, Q, R, N, u bounds from a JSON file). |
| NMPC | `nmpc` | Solves a nonlinear program every clock step from a JSON file (needs Ipopt). |
| Notch | `notch` | Cuts one frequency: depth dB at freq, width sets how wide. For a resonance or mains hum. |
| Observability | `observability` | The rank of the observability matrix [C; CA; ...; CA^(n-1)], the system order and whether the system is observable. A and C are matrix text. |
| Observer | `observer` | Estimates the state from u and y: x̂' = A x̂ + B u + L (y − C x̂). L from kalman_gain or by hand. No feedthrough, so it can close a loop with state_feedback. |
| ODE RHS | `rhs` | User-supplied ODE right-hand side x' = f(t, x, u), separated by ';' for multi-state systems (x1..xn, u1..um, t). Integrated by the run's solver. |
| Pole placement | `place` | The state-feedback gain K that puts the poles of A − B K at poles (like -1 -2+3j -2-3j), as matrix text. One input. |
| Quantizer | `quantizer` | The input in steps of interval, rounded or floored: what an ADC or an encoder reads. |
| Rate limiter | `rate_limiter` | Follows its input no faster than rise up and fall down, per second: an actuator's slew limit. |
| Second order | `second_order` | A second-order system k wn² / (s² + 2 zeta wn s + wn²): natural frequency wn, damping zeta, dc gain k. |
| State feedback | `state_feedback` | u = −K x + N r. Wire an lqr or place block's K into the K input, or type K. N empty: the identity. |
| Tapped delay | `tapped_delay` | Its last taps samples as a numbers list, newest first (this step's input included). |
| Washout | `washout` | Removes the steady part of its input, passing changes: tau s / (tau s + 1). |

## optimization

Optional. LP, QP and NLP solvers. [Reference for optimization](https://paperboatlab.org/toolkits/optimization/).

| Block | Type | What it does |
| --- | --- | --- |
| Solve LP | `lp` | Solves min c'x with l <= Ax <= u from a JSON file (OSQP). |
| Solve NLP | `nlp` | Solves min f(x) with g_l <= g(x) <= g_u from a JSON file (NLopt, SLSQP by default). |
| Solve QP | `qp` | Solves min 1/2 x'Px + q'x with l <= Ax <= u from a JSON file (OSQP). |

## opencv

Optional. Images and vision. [Reference for opencv](https://paperboatlab.org/toolkits/opencv/).

| Block | Type | What it does |
| --- | --- | --- |
| Background | `background` | Learns a background and shows what changed: a motion mask, the background and the changed fraction. |
| Bitwise | `bitwise` | Combines two images pixel by pixel (and with a grey second image: a mask). |
| Blend | `blend` | Mixes two images: alpha of the first, the rest of the second. |
| Blur (Gaussian) | `blur` | Softens an image. |
| Blur (median) | `median` | Removes speckle noise, keeping edges. |
| Centroid | `centroid` | The largest white blob's centroid, area and radius, plus a marked image. |
| CLAHE | `clahe` | Local histogram equalisation (CLAHE), for uneven lighting. |
| Close (fill gaps) | `close` | Fills small black holes. |
| Contours | `contours` | The white blobs' count, the largest one's centre, area and box, and a marked image. |
| Convert colour | `convert` | Changes the colour space (grey, BGR, RGB, HSV, HLS, Lab). |
| Crop | `crop` | Keeps a rectangle of an image (0 width or height: the rest of it). |
| Difference | `absdiff` | How much two images differ: motion against a background, a before and after. |
| Dilate | `dilate` | Grows white areas. |
| Distance | `distance` | How far each white pixel is from black. |
| Draw | `draw` | Draws a box, circle, cross or text on an image (u, v centre; width, height or radius). |
| Edges (Canny) | `canny` | Finds edges. |
| Equalize | `equalize` | Spreads the histogram: more contrast in a flat or dark image. |
| Erode | `erode` | Shrinks white areas. |
| Flip | `flip` | Mirrors an image horizontally, vertically or both. |
| Gray | `gray` | Turns an image to grey. |
| Hough circles | `hough_circles` | Finds circles: how many, the largest one's centre and radius, and a marked image. |
| Hough lines | `hough_lines` | Finds straight lines: how many, the longest one's angle and length, and a marked image. |
| HSV range | `hsv_range` | Keeps the pixels within a range of colour. |
| Image | `image` | A picture from a file, for a flow to work on. |
| Image stats | `stats` | Mean, spread, range and non-black count of an image. |
| Image view | `view` | Shows an image on the Board. |
| Invert | `invert` | Swaps black and white. |
| Laplacian | `laplacian` | The second derivative: edges in every direction. |
| Normalize | `normalize` | Stretches an image's values into a range. |
| Open (remove specks) | `open` | Removes small white specks. |
| Resize | `resize` | Changes an image's size (pixels, or a scale when both are 0). |
| Rotate | `rotate` | Rotates an image about its centre (expand = 1 keeps the corners in view). |
| Save image | `save` | Writes its input to a picture file (once, or every step) and passes it on. |
| Sobel | `sobel` | A directional derivative: bright where the image changes along x or y. |
| Template match | `template_match` | Finds a template picture in an image: where, how well, and a marked image. |
| Threshold | `threshold` | Splits an image into black and white at a level. |
| Threshold (adaptive) | `adaptive_threshold` | Black and white by local brightness: for uneven light. |

## meshop

Optional. Triangle meshes. It is GPL-3.0. [Reference for meshop](https://paperboatlab.org/toolkits/meshop/).

| Block | Type | What it does |
| --- | --- | --- |
| Check mesh | `check` | Topology for print: watertight, holes, genus, non-manifold edges, components. |
| Import mesh | `import` | Imports a triangle mesh (obj, ply, stl, off) from a file. |
| Load mesh | `load` | Reads a triangle mesh (obj, ply, stl, off) from a file. |
| Mesh | `mesh` | A triangle mesh from a file, for a flow to work on. |
| Mesh stats | `stats` | Counts, bounding box, surface area and volume of a mesh. |
| Save mesh | `save` | Writes its mesh to a file (obj, ply, stl, off), by the extension. |

## See also

- [[reference/interface|Interface]]
- [[guides/write/add-and-wire-blocks|Add and wire blocks]]
- [[guides/run/install-toolkits|Install a toolkit]]
