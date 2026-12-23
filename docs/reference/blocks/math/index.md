# math

Pointwise arithmetic and math on signals, special functions and matrices. All but the two random
blocks and the matrix blocks are [elementwise](https://paperboatlab.org/apps/simplicial/stations.html#the-definition): wire a vector in
and each output is a vector.

## Special functions

`erf`, `gamma` (gamma, log-gamma, digamma), `bessel` (J, Y, I, K of any order) and
`distribution` (normal, uniform or exponential; pdf, cdf or quantile) come from Boost.Math.

## Matrices

Matrices travel on signal ports as a rectangular table: `matrix_constant` (`"1 2; 3 4"`,
MATLAB style), `transpose`, `inverse` (a singular or non-square matrix fails),
`determinant`, `multiply` (inner dimensions must agree), `solve` (A·x = B, MATLAB's
`A \ B`), `scale`, `identity` and `size`. They use Eigen (MPL-2.0, header-only; a private
dependency of the toolkit).

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Absolute](absolute-light.svg) | [[reference/blocks/math/absolute\|Absolute]] | Computes the absolute value of u. |
| ![Angle Diff](angle_diff-light.svg) | [[reference/blocks/math/angle_diff\|Angle Diff]] | Computes the shortest signed difference (a - b) normalized to \[-pi, pi\]. |
| ![Arithmetic](arithmetic-light.svg) | [[reference/blocks/math/arithmetic\|Arithmetic]] | Applies an arithmetic operator to a and b. |
| ![Atan2](atan2-light.svg) | [[reference/blocks/math/atan2\|Atan2]] | Computes the 2-argument arctangent atan2(y, x) in radians. |
| ![Bessel](bessel-light.svg) | [[reference/blocks/math/bessel\|Bessel]] | The Bessel function of u, of the chosen kind and order (Boost.Math). |
| ![Clamp](clamp-light.svg) | [[reference/blocks/math/clamp\|Clamp]] | Restricts u between min and max. |
| ![Deadband](deadband-light.svg) | [[reference/blocks/math/deadband\|Deadband]] | Suppresses signals within \[-width, +width\]. |
| ![Deg to Rad](deg_to_rad-light.svg) | [[reference/blocks/math/deg_to_rad\|Deg to Rad]] | Converts an angle from degrees to radians. |
| ![Determinant](determinant-light.svg) | [[reference/blocks/math/determinant\|Determinant]] | The determinant of a square matrix. |
| ![Distribution](distribution-light.svg) | [[reference/blocks/math/distribution\|Distribution]] | The pdf, cdf or quantile of a normal, uniform or exponential distribution (Boost.Math). |
| ![Error Function](erf-light.svg) | [[reference/blocks/math/erf\|Error Function]] | The error function of u (Boost.Math). |
| ![Gain](gain-light.svg) | [[reference/blocks/math/gain\|Gain]] | Multiplies its input by k. |
| ![Gamma](gamma-light.svg) | [[reference/blocks/math/gamma\|Gamma]] | The gamma, log-gamma or digamma function of u (Boost.Math). |
| ![Hypot](hypot-light.svg) | [[reference/blocks/math/hypot\|Hypot]] | Computes the Euclidean distance hypot(a, b) = sqrt(a\*a + b\*b). |
| ![Identity](identity-light.svg) | [[reference/blocks/math/identity\|Identity]] | The n × n identity matrix: ones on the diagonal, zeros elsewhere. |
| ![Inverse](inverse-light.svg) | [[reference/blocks/math/inverse\|Inverse]] | The inverse of a square, non-singular matrix (A⁻¹). |
| ![Lerp](lerp-light.svg) | [[reference/blocks/math/lerp\|Lerp]] | Linearly interpolates between a and b by factor t. |
| ![Map Range](map_range-light.svg) | [[reference/blocks/math/map_range\|Map Range]] | Maps u linearly from \[in\_min, in\_max\] to \[out\_min, out\_max\]. |
| ![Matrix](matrix_constant-light.svg) | [[reference/blocks/math/matrix_constant\|Matrix]] | A matrix from its rows: "1 2; 3 4" (commas, newlines and brackets are welcome). |
| ![Min / Max](min_max-light.svg) | [[reference/blocks/math/min_max\|Min / Max]] | Selects the minimum or maximum among inputs. |
| ![Matrix multiply](multiply-light.svg) | [[reference/blocks/math/multiply\|Matrix multiply]] | The matrix product A·B; the inner dimensions must agree. |
| ![Rad to Deg](rad_to_deg-light.svg) | [[reference/blocks/math/rad_to_deg\|Rad to Deg]] | Converts an angle from radians to degrees. |
| ![Random Boolean](random_boolean-light.svg) | [[reference/blocks/math/random_boolean\|Random Boolean]] | Generates random booleans with probability p. |
| ![Random Number](random_number-light.svg) | [[reference/blocks/math/random_number\|Random Number]] | Generates random numbers between min and max. |
| ![Round](round-light.svg) | [[reference/blocks/math/round\|Round]] | Rounds u to an integer using the chosen mode. |
| ![Saturation](saturation-light.svg) | [[reference/blocks/math/saturation\|Saturation]] | Keeps its input between a minimum and a maximum. |
| ![Scale matrix](scale-light.svg) | [[reference/blocks/math/scale\|Scale matrix]] | Multiplies every element of a matrix by k. |
| ![Signal switch](signal_switch-light.svg) | [[reference/blocks/math/signal_switch\|Signal switch]] | u1 when u2 meets the criterion (u2 ≥ threshold by default), else u3. |
| ![Size](size-light.svg) | [[reference/blocks/math/size\|Size]] | The shape of a matrix: how many rows and columns it has. |
| ![Solve](solve-light.svg) | [[reference/blocks/math/solve\|Solve]] | Solves A·x = B for x (MATLAB's A \\ B); A must be square and non-singular. |
| ![Sum](sum-light.svg) | [[reference/blocks/math/sum\|Sum]] | Adds a and b. |
| ![Threshold](threshold-light.svg) | [[reference/blocks/math/threshold\|Threshold]] | 1 above a level, else 0. |
| ![Transpose](transpose-light.svg) | [[reference/blocks/math/transpose\|Transpose]] | The transpose of a matrix: rows become columns. |
| ![Wrap Angle](wrap_angle-light.svg) | [[reference/blocks/math/wrap_angle\|Wrap Angle]] | Wraps an angle in radians into the range \[-pi, pi\]. |

## Contents

### Blocks

```toctree
[[reference/blocks/math/absolute]]
[[reference/blocks/math/angle_diff]]
[[reference/blocks/math/arithmetic]]
[[reference/blocks/math/atan2]]
[[reference/blocks/math/bessel]]
[[reference/blocks/math/clamp]]
[[reference/blocks/math/deadband]]
[[reference/blocks/math/deg_to_rad]]
[[reference/blocks/math/determinant]]
[[reference/blocks/math/distribution]]
[[reference/blocks/math/erf]]
[[reference/blocks/math/gain]]
[[reference/blocks/math/gamma]]
[[reference/blocks/math/hypot]]
[[reference/blocks/math/identity]]
[[reference/blocks/math/inverse]]
[[reference/blocks/math/lerp]]
[[reference/blocks/math/map_range]]
[[reference/blocks/math/matrix_constant]]
[[reference/blocks/math/min_max]]
[[reference/blocks/math/multiply]]
[[reference/blocks/math/rad_to_deg]]
[[reference/blocks/math/random_boolean]]
[[reference/blocks/math/random_number]]
[[reference/blocks/math/round]]
[[reference/blocks/math/saturation]]
[[reference/blocks/math/scale]]
[[reference/blocks/math/signal_switch]]
[[reference/blocks/math/size]]
[[reference/blocks/math/solve]]
[[reference/blocks/math/sum]]
[[reference/blocks/math/threshold]]
[[reference/blocks/math/transpose]]
[[reference/blocks/math/wrap_angle]]
```
