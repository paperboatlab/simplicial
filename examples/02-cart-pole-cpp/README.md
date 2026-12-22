# Tutorial 02: Modernized Cart-Pole

> **Level**: 02 · Elementary  
> **Domain**: Inverted Pendulum Balancing on Precision Rail  
> **Language**: C++  
> **Port**: 51302  
> **UI Cockpit**: Commander Mode Split View (`Alt+C`)  
> **Core Concepts**: C++ SDK (`<paperboat/sdk.hpp>`), ISA-88 `StationObject`, Variables Sheet (`Alt+V`) formula bindings (`kd = kp / 5`), closed-loop PID control.

> **Needs**: Simplicial v0.1.0-beta.15 or later (simplicial#109: the run integrates Models and
> continuous blocks with its solver), and the control toolkit v0.2.0 or later (the PIDs'
> continuous form). On older versions it still runs: the PIDs discrete, the Model on a solver of
> its own.

---

## 1. Overview & Physics

Tutorial 02 modernizes Paperboat's classic benchmark into a precision instrument. A free-swinging inverted pendulum is attached to a carriage sliding along a horizontal guide rail. Left unassisted, gravity causes the pole to topple. By accelerating the cart horizontally, a feedback controller stabilizes the pole upright ($\theta \to 0$) while keeping the cart centered ($x \to 0$).

### 1.1 Physical Constants & Parameters
- **Cart Mass ($M$)**: $1.0\,\text{kg}$ (machined brushed aluminum chassis)
- **Pole Mass ($m$)**: $0.1\,\text{kg}$ (carbon-fiber rod with brass top bob)
- **Pole Length ($2l$)**: $1.0\,\text{m}$ (half-length $l = 0.5\,\text{m}$)
- **Rail Travel Limits**: $x \in [-1.50\,\text{m}, +1.50\,\text{m}]$ (hard rubber end stops)
- **Actuator Force Limit**: $F_{\text{cmd}} \in [-25.0\,\text{N}, +25.0\,\text{N}]$

### 1.2 Equations of Motion
The nonlinear system dynamics are governed by:
$$\ddot{\theta} = \frac{g \sin\theta + \cos\theta \left( \frac{-F - m l \dot{\theta}^2 \sin\theta}{M + m} \right)}{l \left( \frac{4}{3} - \frac{m \cos^2\theta}{M + m} \right)}$$
$$\ddot{x} = \frac{F + m l \left( \dot{\theta}^2 \sin\theta - \ddot{\theta}\cos\theta \right)}{M + m}$$

---

## 2. Cockpit Exploration (The Web UI)

Launch the station and open the Paperboat Cockpit:
```bash
paperboat run 02
```
Navigate to `http://localhost:30471/?station=ws://localhost:51302`.

### 2.1 Commander Mode Split View (`Alt+C`)
Switch to **Commander Mode** (`Alt+C`):
- **Left Pane (Station Page)**: 3D WebGL scene showing the rail, stops, aluminum cart, and carbon pole.
- **Right Pane (Flow Page)**: Visual block diagram driving the cart's motor force.
- **Bottom Drawer (Board)**: Real-time oscilloscopes graphing $\theta(t)$ and $x(t)$.

### 2.2 Variables Sheet (`Alt+V`) & Dynamic Formula Bindings
Press `Alt+V` to open the **Variables Sheet**:
- `kp_theta`: Proportional angle gain (default `45.0`).
- `kd_theta`: Evaluates the formula `= kp_theta / 5` ($9.0\,\text{N}\cdot\text{s}/\text{rad}$).
- `kp_x`: Cart position gain (default `2.5`).
- `kd_x`: Evaluates the formula `= kp_x / 2` ($1.25\,\text{N}\cdot\text{s}/\text{m}$).

**Try this live**:
1. Drag the `kp_theta` slider up to `70.0`.
2. Notice how `kd_theta` automatically recalculates to `14.0` in real time.
3. Observe how the cart stiffens its response to tilt disturbances without introducing high-frequency chatter.

### 2.3 Station 3D Instrument Details
- **Linear Guide Rail**: Ground steel track with crimson end stops at $\pm 1.5\,\text{m}$.
- **Rotary Bearing Hub & Protractor**: Blue precision bearing hub with recessed degree dial.
- **Dynamic Force Vector Arrow**: A bright orange vector arrow (`#f97316`) extends horizontally from the cart proportional to the instantaneous control force $F_{\text{cmd}}$.

---

## 3. C++ SDK Architecture

The station is organized as a standalone C++ project:
```text
02-cart-pole-cpp/
├── station.toml          # Format = 0 manifest (port = 51302, solver = "rk45")
├── descriptor.toml       # Variables, starter Station, and starter Flow wiring
├── CMakeLists.txt        # Native C++ build against Simplicial's engine and its control toolkit
├── toolkit_requirements.toml  # the optional toolkits it needs: control, optimization
├── main.cpp              # Canonical paperboat::main entrypoint
├── domain/
│   ├── cart_pole.hpp     # Registration declaration
│   └── cart_pole.cpp     # the cart-pole, a Model: derivatives() and entities()
├── expected.json         # Golden run verification baseline
├── example.toml          # how the golden harness builds and runs it (docs/golden.md)
└── README.md
```

### 3.1 Defining the Model (`domain/cart_pole.cpp`)
The cart-pole is a `paperboat::Model`: its state is $[x, v, \theta, \omega]$, and the run's solver
integrates it (Run › Run settings: the method and its tolerances).
- `derivatives(t, x, in)`: the equations of motion under the actuator `force` from the Flow. The
  rubber end stops at ±1.5 m are a stiff spring and damper while the cart presses into one, so
  the solver steps through the contact.
- `read()`: Emits telemetry $[x, v, \theta, \omega]$ into the linked Flow block.
- `entities(id, z)`: Yields 3D entities for WebGL rendering.

The rubber end stops are a stiff spring and damper while the cart presses into one (5000 N/m,
68 N·s/m): the cart rebounds at about 0.3 of its impact speed and overshoots the stop by about
35 mm, the pole pushing back during the ~45 ms contact. (The old instant bounce kept a fifth of
the speed and never overshot.) The starter never reaches the stops.

### 3.2 The controller: PIDs with a derivative filter

The two PIDs now filter their derivative (`n = 50` rad/s), as a real PD does: it rolls off the
derivative's gain well above the loop's own bandwidth (a few rad/s). That is a controller change,
and it is what gives them a continuous form (simplicial#108): the solver evaluates them, the Sum
and the cart-pole together at its own steps. Against the unfiltered PIDs (`n = 0`, discrete at
the clock) it changes θ by at most 2.5e-3 rad over the run; θ(10) is −0.002946 rad instead of
−0.002706. Set `n = 0` on both to get the old controller back, discrete and unfiltered.

### 3.3 Solver settings (Run › Run settings)

The station runs on **rk45**. The Board's Scope draws θ and x with a dot at every sample, and
nothing in the flow is discrete, so every dot is a step the solver took.

- **rtol**: a coarse tolerance takes fewer steps, 128 at rtol 1e-1 against 201 at 1e-9, and
  you can see the dots spread out. The trace itself changes little. The largest difference
  in θ between rtol 1e-1 and 1e-9 is 2.8e-3 rad (about 2 % of θ's swing), at 0.26 s; at 1e-6
  it is 1.1e-4 rad, and θ(10) is the same at every tolerance. The derivative filter's fast
  pole (−50 rad/s) holds rk45's step to about 0.07 s whatever the tolerance, so a coarse rtol
  can't stray far.
- **The method**: rk4 at the 0.01 s clock agrees with rk45 at a tight tolerance.

---

## 4. Verification

Run verification from the command line:
It needs Simplicial's optional control and optimization toolkits (`toolkit_requirements.toml`),
installed into its `engine/toolkit/`: `paperboat toolkit install control` installs both.

```sh
python3 golden.py simplicial/02-cart-pole-cpp   # from the repository root: build, run, compare
paperboat check simplicial/02-cart-pole-cpp     # manifest, catalog, smoke and golden
```
