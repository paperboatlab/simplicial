# Tutorial 10: High-Speed Train Pantograph

> **Level**: 10 · Master  
> **Domain**: Rail Electrification & Multibody Dynamics  
> **Language**: C++ & Modelica reference  
> **Port**: 51310  
> **UI Cockpit**: Commander Split View  
> **Core Concepts**: articulated pantograph, compliant catenary, aerodynamic uplift, active pneumatic force regulation, bypass and arcing.

> **Needs**: Simplicial v0.1.0-beta.15 or later (simplicial#109: the run integrates Models and
> continuous blocks with its solver). On an older Simplicial it still runs, each Model on a
> solver of its own.

---

## 1. Overview

The capstone: a train accelerates from 0 to 320 km/h in 25 s under an overhead contact wire.
The pantograph head is a mass on a suspension spring/damper; the wire has a periodic height
ripple (messenger sag and droppers) and a contact spring.

```text
m·z̈ = k_s(z_base − z) − c_s·ż + F_act + F_aero − F_contact
F_contact = max(0, k_w(z − z_w) + c_w(ż − ż_w))
F_aero = ½·ρ·v²·C_L·A
```

The head is a **Model**: its state $[z, \dot z]$ is what the run's solver integrates (Run › Run
settings), the train's speed and distance being known functions of time. The Flow page is the
**active pneumatic regulator**: a PI actuator, a digital controller sampled every clock step
(1/60 s, a discrete block: simplicial#108), holds the contact force in the 90–140 N window. The
Contact Probe, discrete too, counts the steps without contact and reports arcing. The Station page shows the roof, articulated arm, contact strip, moving
wire/droppers and a force vector that turns green, amber or red.

### Solver settings (Run › Run settings)

- **The method changes the result.** At the end of the run the contact force is 111.65 N on
  rk4, rk45, cvode and ida alike (they agree within 0.01 N), and 122.7 N on Euler, a first-order
  method at the 1/60 s clock step.
- **The tolerance changes nothing you can see**, and that is the physics. The regulator is a
  digital controller sampled every 1/60 s, so every solver step stops at its samples. Inside a
  1/60 s step the head's motion (about 8.7 rad/s) is smooth enough that rk45 meets any rtol on
  its first try: rtol 1e-1 and 1e-10 give the same force within 1e-3 N.
- **It runs live, in real time.** You flip the bypass and tune `target_force` while it runs, so
  Simplicial paces it at 1× instead of as fast as it can (simplicial#106).

The Contact Probe, a discrete block too, counts the steps without contact and logs arcing. The
pantograph's own `losses` and `arcing` outputs are gone: a flow that wired them should read the
probe's `losses` instead.

### Bypass for arcing

The Board switch (or **B**) bypasses the regulator to 0 N. The pantograph then sags, contact
is lost at speed, and the Console logs `ARCING: contact lost …` until the regulator is
re-enabled. The golden starter keeps the regulator on, so it ends with zero losses.

### Modelica reference

`modelica/PantographCatenary.mo` is the acausal Articula model of the same system:
head mass, suspension, wire contact spring/damper, aerodynamic uplift and actuator force.
The C++ implementation in `domain/pantograph.cpp` carries the same equations; open the
`.mo` in Articula to inspect or edit the schematic.

---

## 2. Cockpit exploration

```sh
paperboat run 10
# http://localhost:30471/?station=ws://localhost:51310
```

1. **Commander view** (`Alt+C`) — the train/pantograph on the left, the regulator on the
   right. The speed gauge on the roof fills over the run.
2. **Variables** (`Alt+V`) — `target_force` (80–140 N) and `max_speed` (80–400 km/h).
3. **Board** — a three-channel Scope (contact force, speed, aerodynamic uplift), the
   regulator switch, and readouts for force, speed, losses, in-window flag, uplift and
   actuator command.
4. **Bypass** — turn the switch off (or press **B**) at high speed: the force drops, the
   vector turns red and the Console reports arcing. Turn it back on to restore contact.
5. **Station** — the roof fairing, lower/upper arm, tie rod, carbon contact strip, mast,
   catenary wire and droppers.

---

## 3. Files

```text
10-train-pantograph-cpp/
├── station.toml          # format = 0, port 51310
├── descriptor.toml       # station object, regulator graph, variables
├── CMakeLists.txt        # native C++ linking paperboat::core
├── main.cpp              # paperboat::main
├── domain/
│   ├── pantograph.hpp    # registration
│   └── pantograph.cpp    # Pantograph StationObject, Regulator, ContactProbe
├── modelica/
│   └── PantographCatenary.mo  # acausal reference model
├── expected.json         # golden run: 126.7 N, 320 km/h, 0 losses
├── example.toml          # how the golden harness builds and runs it (docs/golden.md)
└── README.md
```

The `Pantograph` is an ISA-88 `StationObject`: its props (mass, stiffness, damping, wire
stiffness, target force, top speed) are edited on the Station page; its linked block gives
the Flow `contact`, `speed`, `z`, `wire`, `uplift`, `losses`, `arcing` and `in_window`.

---

## 4. Verification

```sh
python3 golden.py simplicial/10-train-pantograph-cpp   # from the repository root: build, run, compare
paperboat check simplicial/10-train-pantograph-cpp     # manifest, catalog, smoke and golden
```
