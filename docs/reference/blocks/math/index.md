# Math blocks

Arithmetic, limits, angles, random values, matrices and special functions.

Most of these blocks take one or two numbers and give the result at the same moment. They hold no state, so they don't delay a signal. They also take a vector, and work on each of its elements by itself.

[[reference/blocks/math/sum|Sum]] and [[reference/blocks/math/gain|Gain]] are the two that every control loop needs. For a formula with several steps, one [[reference/blocks/signal/function|f(t)]] block is easier to read than a row of blocks.

[[reference/blocks/math/saturation|Saturation]] keeps a signal between fixed limits, as a real actuator does. [[reference/blocks/math/clamp|Clamp]] takes its limits from signals. [[reference/blocks/math/signal_switch|Signal switch]] passes one of two signals on.

A matrix travels on a wire as one value. [[reference/blocks/math/matrix_constant|Matrix]] makes one, and the other matrix blocks work with it.

## Blocks

### Arithmetic

|  | Block | What it does |
| :---: | --- | --- |
| ![Sum](sum-light.svg) | [[reference/blocks/math/sum\|Sum]] | Add signals, or take them away. |
| ![Gain](gain-light.svg) | [[reference/blocks/math/gain\|Gain]] | Multiply a signal by a number. |
| ![Arithmetic](arithmetic-light.svg) | [[reference/blocks/math/arithmetic\|Arithmetic]] | Add, subtract, multiply, divide or raise two numbers. |
| ![Absolute](absolute-light.svg) | [[reference/blocks/math/absolute\|Absolute]] | Get the size of a number, without its sign. |
| ![Round](round-light.svg) | [[reference/blocks/math/round\|Round]] | Round a number to a whole one. |
| ![Min / Max](min_max-light.svg) | [[reference/blocks/math/min_max\|Min / Max]] | Get the smallest or the largest of several numbers. |

### Limits and switches

|  | Block | What it does |
| :---: | --- | --- |
| ![Saturation](saturation-light.svg) | [[reference/blocks/math/saturation\|Saturation]] | Keep a signal between a minimum and a maximum. |
| ![Clamp](clamp-light.svg) | [[reference/blocks/math/clamp\|Clamp]] | Keep a number between two limits that can change. |
| ![Deadband](deadband-light.svg) | [[reference/blocks/math/deadband\|Deadband]] | Ignore a signal while it is close to 0. |
| ![Threshold](threshold-light.svg) | [[reference/blocks/math/threshold\|Threshold]] | Tell when a signal is above a level. |
| ![Signal switch](signal_switch-light.svg) | [[reference/blocks/math/signal_switch\|Signal switch]] | Pass one of two signals on, chosen by a third. |

### Ranges

|  | Block | What it does |
| :---: | --- | --- |
| ![Map Range](map_range-light.svg) | [[reference/blocks/math/map_range\|Map Range]] | Turn a number from one range into another. |
| ![Lerp](lerp-light.svg) | [[reference/blocks/math/lerp\|Lerp]] | Get a value between two others. |

### Angles and distances

|  | Block | What it does |
| :---: | --- | --- |
| ![Deg to Rad](deg_to_rad-light.svg) | [[reference/blocks/math/deg_to_rad\|Deg to Rad]] | Turn an angle from degrees into radians. |
| ![Rad to Deg](rad_to_deg-light.svg) | [[reference/blocks/math/rad_to_deg\|Rad to Deg]] | Turn an angle from radians into degrees. |
| ![Wrap Angle](wrap_angle-light.svg) | [[reference/blocks/math/wrap_angle\|Wrap Angle]] | Bring an angle back into one turn. |
| ![Angle Diff](angle_diff-light.svg) | [[reference/blocks/math/angle_diff\|Angle Diff]] | Get the shortest turn between two angles. |
| ![Atan2](atan2-light.svg) | [[reference/blocks/math/atan2\|Atan2]] | Get the direction of a point from its coordinates. |
| ![Hypot](hypot-light.svg) | [[reference/blocks/math/hypot\|Hypot]] | Get the length of the long side from the two short ones. |

### Random values

|  | Block | What it does |
| :---: | --- | --- |
| ![Random Number](random_number-light.svg) | [[reference/blocks/math/random_number\|Random Number]] | Give a random number between two limits. |
| ![Random Boolean](random_boolean-light.svg) | [[reference/blocks/math/random_boolean\|Random Boolean]] | Give 1 or 0 by chance. |

### Matrices

|  | Block | What it does |
| :---: | --- | --- |
| ![Matrix](matrix_constant-light.svg) | [[reference/blocks/math/matrix_constant\|Matrix]] | Give a matrix that you type. |
| ![Identity](identity-light.svg) | [[reference/blocks/math/identity\|Identity]] | Make an identity matrix. |
| ![Matrix multiply](multiply-light.svg) | [[reference/blocks/math/multiply\|Matrix multiply]] | Multiply two matrices. |
| ![Scale matrix](scale-light.svg) | [[reference/blocks/math/scale\|Scale matrix]] | Multiply a matrix by a number. |
| ![Transpose](transpose-light.svg) | [[reference/blocks/math/transpose\|Transpose]] | Swap the rows and the columns of a matrix. |
| ![Inverse](inverse-light.svg) | [[reference/blocks/math/inverse\|Inverse]] | Get the inverse of a square matrix. |
| ![Determinant](determinant-light.svg) | [[reference/blocks/math/determinant\|Determinant]] | Get the determinant of a square matrix. |
| ![Solve](solve-light.svg) | [[reference/blocks/math/solve\|Solve]] | Solve a system of linear equations. |
| ![Size](size-light.svg) | [[reference/blocks/math/size\|Size]] | Get the number of rows and columns of a matrix. |

### Special functions

|  | Block | What it does |
| :---: | --- | --- |
| ![Error Function](erf-light.svg) | [[reference/blocks/math/erf\|Error Function]] | Get the error function of a number. |
| ![Gamma](gamma-light.svg) | [[reference/blocks/math/gamma\|Gamma]] | Get the gamma function of a number, its logarithm or its digamma. |
| ![Bessel](bessel-light.svg) | [[reference/blocks/math/bessel\|Bessel]] | Get the Bessel function of a number. |
| ![Distribution](distribution-light.svg) | [[reference/blocks/math/distribution\|Distribution]] | Get the density, the probability or the quantile of a random value. |

## Related information

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[tutorials/closed-loop-control|Closed-loop control]]
- **Blocks:** [[reference/blocks/signal/function|f(t)]], [[reference/blocks/base/index|Basic blocks]], [[reference/blocks/signal/index|Signals]]

## Contents

### Arithmetic

```toctree
[[reference/blocks/math/sum]]
[[reference/blocks/math/gain]]
[[reference/blocks/math/arithmetic]]
[[reference/blocks/math/absolute]]
[[reference/blocks/math/round]]
[[reference/blocks/math/min_max]]
```

### Limits and switches

```toctree
[[reference/blocks/math/saturation]]
[[reference/blocks/math/clamp]]
[[reference/blocks/math/deadband]]
[[reference/blocks/math/threshold]]
[[reference/blocks/math/signal_switch]]
```

### Ranges

```toctree
[[reference/blocks/math/map_range]]
[[reference/blocks/math/lerp]]
```

### Angles and distances

```toctree
[[reference/blocks/math/deg_to_rad]]
[[reference/blocks/math/rad_to_deg]]
[[reference/blocks/math/wrap_angle]]
[[reference/blocks/math/angle_diff]]
[[reference/blocks/math/atan2]]
[[reference/blocks/math/hypot]]
```

### Random values

```toctree
[[reference/blocks/math/random_number]]
[[reference/blocks/math/random_boolean]]
```

### Matrices

```toctree
[[reference/blocks/math/matrix_constant]]
[[reference/blocks/math/identity]]
[[reference/blocks/math/multiply]]
[[reference/blocks/math/scale]]
[[reference/blocks/math/transpose]]
[[reference/blocks/math/inverse]]
[[reference/blocks/math/determinant]]
[[reference/blocks/math/solve]]
[[reference/blocks/math/size]]
```

### Special functions

```toctree
[[reference/blocks/math/erf]]
[[reference/blocks/math/gamma]]
[[reference/blocks/math/bessel]]
[[reference/blocks/math/distribution]]
```
