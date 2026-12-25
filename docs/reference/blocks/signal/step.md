---
help: ["simplicial.block.step"]
---

# Step

Jump from 0 to a value at a time.

![The Step block](step-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `step`

## Description

The Step block gives 0, and `value` from the time `at` on. It is the usual way to try a system: switch something on, and see how fast the rest follows and whether it goes too far.

The solver ends a step at `at`, so the jump comes at that moment and not a step later.

## Examples

### Switch a motor on

A motor gets 12 V at 0.5 s. It makes 2 rad/s for each volt, with a time constant of 0.5 s.

![[reference/blocks/signal/step-motor.psf]]

The motor turns at 15.2 rad/s half a second later and comes close to 24 rad/s:

![[reference/blocks/signal/step-motor.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal | A time that replaces the run's. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | 0 before the jump, `value` after it. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `at` | number | `1` | Time of the jump, in seconds. |
| `value` | number | `1` | Output from then on. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- To jump from one value to another, add a [[reference/blocks/base/constant|Constant]] with a [[reference/blocks/math/sum|Sum]].

## See also

- **Topics:** [[tutorials/closed-loop-control|Tune a motor controller]]
- **Blocks:** [[reference/blocks/signal/ramp|Ramp]], [[reference/blocks/signal/pulse|Pulse]], [[reference/blocks/base/constant|Constant]], [[reference/blocks/continuous/transfer_fn|Transfer function]]
