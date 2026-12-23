# Angle Diff

Computes the shortest signed difference (a - b) normalized to \[-pi, pi\].

![The Angle Diff block](angle_diff-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `angle_diff`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal |  |
| `b` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
