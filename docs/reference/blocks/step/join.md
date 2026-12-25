---
help: ["simplicial.block.join"]
---

# Join

Wait for several paths, then go on as one.

![The Join block](join-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `join`

## Description

The Join block holds every path that arrives until there are as many as `paths` says. Then one path leaves by `next`, and the others end. The paths that arrive after that begin the next count.

The block counts arrivals, whichever way they come. A path that goes round a loop counts each time.

## Examples

### Wait for the arm and the belt

The arm needs 1 s to its place, the belt 2.5 s.

![[reference/blocks/step/join-both.psf]]

The first path arrives at 1 s and waits. The second arrives at 2.5 s, and the Console shows *both ready* at that time, once.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | step | The paths come in here, each by its own wire. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `next` | step | One path leaves here when all have arrived. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `paths` | whole number, `1` or more | `2` | How many paths to wait for. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/step/start|Start]], [[reference/blocks/step/wait|Wait]], [[reference/blocks/step/when|When]]
