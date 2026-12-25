---
help: ["simplicial.block.square"]
---

# Square

Change back and forth between two values.

![The Square block](square-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `square`

## Description

The Square block gives `amplitude` for the first half of each period and −`amplitude` for the second. A period takes 1 / `frequency` seconds. The solver ends a step at each jump, so none is missed or late.

With `frequency` at 0 the output stays at `amplitude`. For an output that goes between 0 and a value, take [[reference/blocks/signal/pulse|Pulse]].

## Examples

### Move a table back and forth

The table of a machine moves at 0.1 m/s, 2 s one way and 2 s back. An [[reference/blocks/continuous/integrator|Integrator]] makes its position from the speed.

![[reference/blocks/signal/square-table.psf]]

The table goes 0.2 m and comes back, once in 4 s:

![[reference/blocks/signal/square-table.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal | A time that replaces the run's. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | `amplitude` or −`amplitude`. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `amplitude` | number | `1` |  | The value in the first half of each period. |
| `frequency` | number | `1` | Hz | Periods in each second. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/signal/pulse|Pulse]], [[reference/blocks/signal/sine|Sine]], [[reference/blocks/signal/step|Step]], [[reference/blocks/math/signal_switch|Signal switch]]
