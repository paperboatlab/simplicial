# Discrete

The discrete blocks, as Simulink's Discrete library: `unit_delay` (z⁻¹: its input at its last hit,
any value), `zoh` (sample and hold), `discrete_integrator` (forward, backward or trapezoidal, with
limits and a reset), `relay` (a switch with hysteresis) and `rate_transition` (between rates: hold,
or one period late for a deterministic transfer). They are built in and come with every catalog.

`sample_time` (s; 0: the clock step) and `sample_offset` give a block a rate of its own: it runs at
`sample_offset + k · sample_time` only, its outputs held between, and every hit is a step of the run.
A Relay switches only at a major step, and its levels are zero crossings: on a solver, a step ends
where it switches.

`zoh`, `discrete_integrator` and `relay` were the control toolkit's (0.2.0), under the same types
and params, so a flow saved with those blocks runs on these; a toolkit that still defines one of these
types is skipped for that type, and the station's log says so.

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Discrete integrator](discrete_integrator-light.svg) | [[reference/blocks/discrete/discrete_integrator\|Discrete integrator]] | Sums its input times the step (or sample\_time): forward, backward or trapezoid. lower \< upper limits it (equal: none); reset \> 0.5 returns it to initial. |
| ![Rate transition](rate_transition-light.svg) | [[reference/blocks/discrete/rate_transition\|Rate transition]] | Between rates: takes its input at its own hits and holds it, or (delay) gives the one from its previous hit. |
| ![Relay](relay-light.svg) | [[reference/blocks/discrete/relay\|Relay]] | A switch with hysteresis: on\_value once the input reaches on\_at, off\_value once it falls to off\_at. |
| ![Unit delay](unit_delay-light.svg) | [[reference/blocks/discrete/unit_delay\|Unit delay]] | Its input at its last hit (z⁻¹), its initial value before: every sample\_time s, or the clock step (0). |
| ![Zero-order hold](zoh-light.svg) | [[reference/blocks/discrete/zoh\|Zero-order hold]] | Samples its input every sample\_time and holds it: what a digital controller sees. |

## Contents

### Blocks

```toctree
[[reference/blocks/discrete/discrete_integrator]]
[[reference/blocks/discrete/rate_transition]]
[[reference/blocks/discrete/relay]]
[[reference/blocks/discrete/unit_delay]]
[[reference/blocks/discrete/zoh]]
```
