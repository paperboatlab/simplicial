# Step blocks

Start paths, wait, repeat and stop: what happens one thing after another.

In a step flow a **path** goes from block to block along the wires. It is at one block at a time and goes on when that block is done. [[reference/blocks/step/start|Start]], [[reference/blocks/step/when|When]] and [[reference/blocks/step/signal_step|Signal → Step]] start paths. [[reference/blocks/step/wait|Wait]], [[reference/blocks/step/repeat|Repeat]], [[reference/blocks/step/while|While]] and [[reference/blocks/step/join|Join]] decide when a path goes on, and where to. A logic block such as [[reference/blocks/base/if|If]] branches it, with `form` at `step`.

Several paths can run side by side. A path that reaches a block with another path in it waits until that one has left, except at a Join.

Ordinary blocks work beside the paths and are computed at every clock step. [[reference/blocks/step/step_signal|Step → Signal]] gives them a value from a path. A [[guides/write/group-blocks|story]] is a group of ordinary blocks that work while a path is in it.

The run ends at a [[reference/blocks/step/stop|Stop]], when every path has ended and no block can start another, or after the run's duration.

## Blocks

### Start a path

|  | Block | What it does |
| :---: | --- | --- |
| ![Start](start-light.svg) | [[reference/blocks/step/start\|Start]] | Start a path once, when the run begins. |
| ![When](when-light.svg) | [[reference/blocks/step/when\|When]] | Start a path each time a condition begins to hold, or ends. |
| ![Signal → Step](signal_step-light.svg) | [[reference/blocks/step/signal_step\|Signal → Step]] | Start a path when a signal goes to 1, or back to 0. |

### Lead a path

|  | Block | What it does |
| :---: | --- | --- |
| ![Wait](wait-light.svg) | [[reference/blocks/step/wait\|Wait]] | Hold a path for some seconds. |
| ![Repeat](repeat-light.svg) | [[reference/blocks/step/repeat\|Repeat]] | Send a path round a loop a number of times. |
| ![While](while-light.svg) | [[reference/blocks/step/while\|While]] | Send a path round a loop while a condition holds. |
| ![Join](join-light.svg) | [[reference/blocks/step/join\|Join]] | Wait for several paths, then go on as one. |

### Do something

|  | Block | What it does |
| :---: | --- | --- |
| ![Say](say-light.svg) | [[reference/blocks/step/say\|Say]] | Write a line to the Console as a path passes. |
| ![Step → Signal](step_signal-light.svg) | [[reference/blocks/step/step_signal\|Step → Signal]] | Set a signal to a value when a path passes. |
| ![Stop](stop-light.svg) | [[reference/blocks/step/stop\|Stop]] | End the whole run when a path arrives. |

## Related information

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[tutorials/filling-sequence|Run a filling sequence]], [[guides/write/group-blocks|Group blocks into a story]]
- **Blocks:** [[reference/blocks/base/index|Basic blocks]]

## Contents

### Start a path

```toctree
[[reference/blocks/step/start]]
[[reference/blocks/step/when]]
[[reference/blocks/step/signal_step]]
```

### Lead a path

```toctree
[[reference/blocks/step/wait]]
[[reference/blocks/step/repeat]]
[[reference/blocks/step/while]]
[[reference/blocks/step/join]]
```

### Do something

```toctree
[[reference/blocks/step/say]]
[[reference/blocks/step/step_signal]]
[[reference/blocks/step/stop]]
```
