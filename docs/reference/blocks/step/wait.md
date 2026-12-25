---
help: ["simplicial.block.wait"]
---

# Wait

Hold a path for some seconds.

![The Wait block](wait-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `wait`

## Description

The Wait block keeps the path that arrives for `seconds` of run time, then lets it go on by `next`. The other paths and the ordinary blocks go on meanwhile.

The time is rounded to the clock step of the run. At a clock step of 0.01 s a wait of 0.014 s takes 0.01 s.

One path is in the block at a time. A second one that arrives waits until the first has left, then waits its own time.

## Examples

### Switch a traffic light

The light is red for 2 s, then green.

![[reference/blocks/step/wait-traffic.psf]]

| Time | Console |
|---|---|
| 0 s | *red* |
| 2 s | *green* |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | step | The path comes in here. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `next` | step | The path leaves here when the time is over. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `seconds` | number | `1` | How long the path stays. At 0 or below it goes on at once. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |

## Tips

- To wait for something else than time, put a Wait into the loop of a [[reference/blocks/step/while|While]].

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/step/while|While]], [[reference/blocks/step/repeat|Repeat]], [[reference/blocks/step/join|Join]]
