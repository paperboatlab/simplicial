# Run settings

{menu}`Run > Run settings…` sets how the next run goes. The flow keeps in its file what differs from its station. **Reset to the station's** drops the changes. A change applies as made, each row shows the station's default, and the length and speed are the same settings as in the run controls.

## Time

| Setting | Values | Default | Meaning |
| --- | --- | --- | --- |
| Length | seconds, 0 or more | the station's, else 10 | 0 runs until cancelled |
| Speed | max, 0.1×, 0.5×, 1× (real time), 2×, 10× | max | times real time; max is as fast as it can |
| Clock step | seconds, more than 0 | 0.01 | how often blocks run and monitors sample |

## Output

| Setting | Values | Default | Meaning |
| --- | --- | --- | --- |
| Refine | whole number, 1 to 1000 | 1 | points drawn per solver step; off when Output step is above 0 |
| Output step | seconds, 0 or more | 0 | draw at these multiples only; 0 draws at the solver's steps |

Neither changes what the run computes. A run with more than 10 million clock steps or output points is refused.

## Solver

The solver integrates every block and station object whose own solver is `auto`. The default is `rk4`.

| Name | Label | What it is | Options it reads |
| --- | --- | --- | --- |
| `rk4` | RK4 | fourth order, fixed sub-steps per clock step | sub-steps |
| `rk45` | RK45 | Dormand–Prince 4(5): adaptive, steps to meet the tolerances | tolerances and steps |
| `rk2` | RK2 | Heun, second order: cheaper and rougher | sub-steps |
| `euler` | Euler | first order; gains energy on oscillators | sub-steps |
| `discrete` | Discrete | a difference equation per clock step | none |
| `cvode` | CVODE | SUNDIALS, variable-order BDF for stiff systems | tolerances and steps |
| `ida` | IDA | SUNDIALS, BDF on the residual x′ − f(x), as for DAEs | tolerances and steps |

## Solver options

| Setting | Key | Values | Default | Meaning |
| --- | --- | --- | --- | --- |
| Relative tolerance | `rtol` | more than 0 | 1e-6 | |
| Absolute tolerance | `atol` | 0 or more | 1e-9 | |
| Max step | `max_step` | 0 or more | 0 | 0 is a fiftieth of the run |
| Min step | `min_step` | 0 or more | 0 | 0 is automatic |
| Max sub-steps | `max_steps` | whole number, 1 or more | 100000 | |
| Sub-steps | `sub_steps` | 1 to 10000 | 1 | fixed-step solvers |

## Example

A stiff model with a short time constant: set **Solver** to CVODE, `rtol` to 1e-8, and **Refine** to 4.

## See also

- [[concepts/sample-times-and-solvers]]
- [[guides/run/change-run-settings]]
