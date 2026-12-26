# Sample times and solvers

A flow has no time of its own. A run gives it one: it moves a clock forward and computes the blocks at each step. This page explains which block computes when, what happens between two steps, and how to tell whether a result is good enough.

## The clock and the solver

The clock of a run ticks every *clock step*, 0.01 s unless you change it. For a filter in software or a relay, that is all there is: it reads its inputs at a tick and holds its output until the next.

A motor is different. Its speed changes all the time, also between two ticks. Such a block doesn't compute its output directly. It says how fast its state is changing now, and the *solver* adds that up over the step. A run has one solver for all such blocks. Simplicial has several of them to choose from. They differ in how carefully they follow the curve between two points.

## What a step costs

Take the motor flow of [[getting-started|Getting started]] with `kp` 0.4 and `ki` 0.8. This loop is simple enough to solve on paper: the speed peaks at 125.87 rad/s. Here is what a run finds.

| Solver | Clock step | Highest speed | Error |
| --- | --- | --- | --- |
| RK4 | 0.01 s | 125.87 | too small to see |
| Euler | 0.001 s | 126.4 | 0.6 |
| Euler | 0.01 s | 132.3 | 6.4 |
| Euler | 0.05 s | 181 | 55 |
| Euler | 0.1 s | $10^{11}$ | the speed runs away |

Euler looks at the slope once, at the start of a step, and goes straight on from there. RK4, the default, looks four times in each step and follows the bend. In the last row Euler's errors feed on themselves: the real motor settles, only the computed one explodes. Over a long enough run its speed passes every number that a computer can hold. The run then stops and names the block where that began, here the Transfer function with the name `motor`: *motor is no longer finite. The run stopped at 301.4 s.*

Two habits follow from this table. When a result looks wild, make the step smaller before you doubt the model. And when a number matters, run once more with half the step: if the number stays, the step was small enough.

The adaptive solvers, RK45, CVODE and IDA, do that check themselves. They take large steps where little happens and small ones where much does, so that the error stays within a tolerance you set. For the same flow, RK45 takes 137 steps where RK4 takes 1000, and finds the same peak.

## Sample times

The *sample time* of a block says when it computes. Simplicial works it out for every block, and the words are those of Simulink.

| Sample time | Which blocks | When they compute |
| --- | --- | --- |
| Continuous | Blocks with a continuous state (Integrator, Transfer function, PID), station objects with equations, sources that follow time (Sine, Step), and what is computed from them | At every step of the solver, also between ticks |
| Discrete | Blocks that remember something from tick to tick, that read keys or make random numbers | At every tick |
| Discrete, at its own rate | A block whose `sample_time` is more than 0 | Every `sample_time` seconds, starting at `sample_offset` |
| Constant | The block Constant, and what is computed from constants only | Once |

A block without a state or a clock of its own, such as a Sum or a Gain, takes the sample time of its inputs.

With a `sample_offset`, the first sample comes at that time and not at the start of the run. Until then the block gives its `initial` value, and a Zero-order hold gives 0.

## A digital controller

A real controller is a small computer. It reads the speed, sets a voltage, and holds that voltage until it reads again. A [[reference/blocks/discrete/zoh|Zero-order hold]] with a `sample_time` of 0.1 s does the same to the voltage in this flow:

![[digital-motor.psf]]

*The motor flow with a controller that sets its voltage ten times a second.*

The gains are the same as before, but now the speed shoots up to 158 rad/s and swings for three seconds. A hold of 0.05 s gives 141 rad/s:

![[digital-motor.csv]]

*The speed in rad/s, with a voltage that changes at any time, and with one that is held for 0.05 s and for 0.1 s.*

This time a smaller clock step doesn't help, because the overshoot is no error of the computer: the motor always gets a voltage that is a little old, and a real one would swing in the same way.

Choose {menu}`View > Sample times` after a run to see it. Continuous blocks get a black frame, constant ones magenta, and each discrete rate a colour of its own, the fastest in red.

![A flow of six blocks. The Zero-order hold has a red frame, the others a black one.](../shots/simplicial-sample-times-and-solvers-colours-light.webp)

*The Zero-order hold computes every 0.1 s, the other blocks at the steps of the solver.*

The [Console](pb:paperboat/reference/interface) says the same in words at the start of each run: *sample times: continuous, at rk4's steps: Step, Transfer function, Sum, PID; discrete, every 0.1 s: Zero-order hold*.

## Jumps and loops

The solver never steps over a jump. Its step ends exactly where a Step jumps, a Relay switches or a discrete block has its next sample, and a new one starts there.

A feedback loop should have a block with a state in it, as the motor is in this flow. In a loop without one each block waits for the next one's output, and there is no first one to compute. Such a loop is called *algebraic*. At the ticks of the clock Simplicial solves it by trial. Behind a block with a continuous state it can't, and the run stops with *an algebraic loop through continuous blocks* and their names. Put an Integrator, a Unit delay or a [[reference/blocks/discrete/discrete_integrator|Discrete integrator]] in the loop.

A step flow keeps to the ticks of the clock: its path moves on at a tick. Inside a [[guides/write/write-a-step-flow|story]] the solver works as above, for as long as the path is there.

## See also

- **Topics:** [[guides/run/change-run-settings|Change the run settings]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[reference/blocks/discrete/zoh|Zero-order hold]], [[reference/blocks/discrete/unit_delay|Unit delay]], [[reference/blocks/discrete/rate_transition|Rate transition]]
- **Reference:** [[reference/run-settings|Run settings]]
