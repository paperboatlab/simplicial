# Step blocks

Start paths, wait, repeat and stop: what happens one thing after another.

In a step flow a **path** goes from block to block along the wires. It is at one block at a time and goes on when that block is done. [[start]], [[when]] and [[signal_step]] start paths. [[wait]], [[repeat]], [[while]] and [[join]] decide when a path goes on, and where to. A logic block such as [[if]] branches it, with `form` at `step`.

Several paths can run side by side. A path that reaches a block with another path in it waits until that one has left, except at a Join.

Ordinary blocks work beside the paths and are computed at every clock step. [[step_signal]] gives them a value from a path. A [[guides/write/group-blocks|story]] is a group of ordinary blocks that work while a path is in it.

The run ends at a [[stop]], when every path has ended and no block can start another, or after the run's duration.

## Blocks

### Start a path

- `start`, `when`, `signal_step`

### Lead a path

- `wait`, `repeat`, `while`, `join`

### Do something

- `say`, `step_signal`, `stop`

## Related information

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[tutorials/filling-sequence|Run a filling sequence]], [[guides/write/group-blocks|Group blocks into a story]]
- **Blocks:** [[toolkit:base|Basic blocks]]
