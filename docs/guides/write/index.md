# Write flows

Put blocks on the canvas, wire them, and give them the values they need.

A flow is a block diagram that runs. Each *block* does one thing: it makes a signal, adds two, integrates, filters or plots. A *wire* carries a value from the output of one block to the input of another. The settings of a block are called its *params*. You type them in the block, or give them the name of a *variable* that several blocks share.

There are two kinds of flow. In a **signal flow** every block computes at every step, as in Simulink: use it for controllers, filters and plants. In a **step flow** a path goes from block to block, and each block keeps it until its work is done: use it for a sequence, such as fill, wait and empty. One flow can hold both. When it grows, put blocks that belong together in a group, and save a group you use again as a subsystem file.

> [!note] Picture: simplicial-write-flow
> **Shows:** the canvas with the motor flow, two of its blocks selected, and the bar above them.
> **State:** `motor-speed.psf` (beside [[getting-started]]) open in the view Navigator; the PID unfolded so that its settings show; the Sum and the PID selected with Ctrl and a drag.
> **Labels:** 1 a block, 2 a wire, 3 the params of a block, 4 the bar of the selection
> **Crop:** the Flow panel.
> **Alt:** A flow of five blocks on the canvas with two blocks selected and a small bar above them.
> **Caption:** A flow: a block (1), a wire (2), a block unfolded to show its params (3), and the bar for what you selected (4).

## Topics

### Build a flow

```toctree hidden
[[guides/write/open-an-example]]
[[guides/write/add-and-wire-blocks]]
[[guides/write/select-and-arrange]]
[[guides/write/use-variables]]
```

- [[guides/write/open-an-example|Open an example]]: run a finished flow, look inside it, and make a copy you can change
- [[guides/write/add-and-wire-blocks|Add and wire blocks]]: find a block, set its values and connect it to others
- [[guides/write/select-and-arrange|Select and arrange blocks]]: move, copy and turn blocks, switch some off for a run, and tidy the canvas up
- [[guides/write/use-variables|Use variables]]: give a value a name, use it in many blocks, and tune it while the flow runs

### Structure a flow

```toctree hidden
[[guides/write/group-blocks]]
[[guides/write/save-a-subsystem]]
[[guides/write/write-a-step-flow]]
```

- [[guides/write/group-blocks|Group blocks]]: fold the blocks that belong together into one, or draw a frame round them
- [[guides/write/save-a-subsystem|Reuse a subsystem]]: keep a group as a file and place it in any flow, each time with its own values
- [[guides/write/write-a-step-flow|Write a step flow]]: do one thing after another, with waits, choices and loops

### The station of a flow

```toctree hidden
[[guides/write/edit-station-objects]]
```

- [[guides/write/edit-station-objects|Change the station's objects]]: set the masses, sizes and start values of what the station simulates

## Blocks

These are the ones most flows start with. [[reference/blocks/index|Blocks]] lists all of them.

| Block | Description |
| --- | --- |
| [[reference/blocks/signal/step\|Step]], [[reference/blocks/signal/sine\|Sine]] | A signal that jumps to a value, or swings |
| [[reference/blocks/math/sum\|Sum]], [[reference/blocks/math/gain\|Gain]] | Add or subtract signals, or multiply one by a number |
| [[reference/blocks/continuous/integrator\|Integrator]], [[reference/blocks/continuous/transfer_fn\|Transfer function]] | Systems with a state, integrated over time |
| [[reference/blocks/continuous/pid\|PID]] | A controller for the difference between a wanted and a measured value |
| [[reference/blocks/step/start\|Start]], [[reference/blocks/step/wait\|Wait]] | The beginning of a step flow, and a pause in it |
| [[reference/blocks/board/scope\|Scope]], [[reference/blocks/board/display\|Display]] | A plot, or a number, on the Board |

## Examples

| Example | What it shows |
| --- | --- |
| [[tutorials/closed-loop-control\|Tune a motor controller]] | A signal flow with variables, a limit and a load |
| [[tutorials/filling-sequence\|Run a filling sequence]] | A step flow with a loop, a story and a button |
| [[tutorials/index#examples\|04 Cocktail Barista]] | A larger step flow, with groups and a subsystem |

## Related information

- [[concepts/blocks-ports-and-values|Blocks, ports and values]]: what a wire carries, and what a block does with it
- [[guides/run/index|Run flows]]: the next step
- [[reference/shortcuts|Keyboard shortcuts]]: the keys of the canvas
