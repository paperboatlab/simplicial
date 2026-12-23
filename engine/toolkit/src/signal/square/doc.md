Change back and forth between two values.

## Description

The Square block gives `amplitude` for the first half of each period and −`amplitude` for the second. A period takes 1 / `frequency` seconds. The solver ends a step at each jump, so none is missed or late.

With `frequency` at 0 the output stays at `amplitude`. For an output that goes between 0 and a value, take [[pulse]].

## Examples

### Move a table back and forth

The table of a machine moves at 0.1 m/s, 2 s one way and 2 s back. An [[integrator]] makes its position from the speed.

![[square-table.psf]]

The table goes 0.2 m and comes back, once in 4 s:

![[square-table.csv]]

## Inputs

- `t`: A time that replaces the run's.

## Outputs

- `y`: `amplitude` or −`amplitude`.

## Parameters

- `amplitude`: The value in the first half of each period.
- `frequency`: Periods in each second, in Hz.

## See also

- **Blocks:** [[pulse]], [[sine]], [[step]], [[signal_switch]]
