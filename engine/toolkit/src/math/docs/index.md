# Math blocks

Arithmetic, limits, angles, random values, matrices and special functions.

Most of these blocks take one or two numbers and give the result at the same moment. They hold no state, so they don't delay a signal. They also take a vector, and work on each of its elements by itself.

[[sum]] and [[gain]] are the two that every control loop needs. For a formula with several steps, one [[function]] block is easier to read than a row of blocks.

[[saturation]] keeps a signal between fixed limits, as a real actuator does. [[clamp]] takes its limits from signals. [[signal_switch]] passes one of two signals on.

A matrix travels on a wire as one value. A [[constant]] with the type **matrix** holds one that you type, and the matrix blocks work with it.

## Blocks

### Arithmetic

- `sum`, `gain`, `arithmetic`, `absolute`, `round`, `min_max`

### Limits and switches

- `saturation`, `clamp`, `deadband`, `threshold`, `signal_switch`

### Ranges

- `map_range`, `lerp`

### Angles and distances

- `deg_to_rad`, `rad_to_deg`, `wrap_angle`, `angle_diff`, `atan2`, `hypot`

### Random values

- `random_number`, `random_boolean`

### Matrices

- `identity`, `multiply`, `scale`, `transpose`, `inverse`, `determinant`, `solve`, `size`

### Special functions

- `erf`, `gamma`, `bessel`, `distribution`

## Related information

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[tutorials/closed-loop-control|Closed-loop control]]
- **Blocks:** [[constant]], [[function]], [[toolkit:base|Basic blocks]], [[toolkit:signal|Signals]]
