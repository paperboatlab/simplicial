# f(t)

Any f(t) you type.

![The f(t) block](function-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `function`

## Description

Its `f` is a text param, typed on the block. Its free names become its input ports, with `t`
as the clock when unwired and other unwired inputs reading as 0; renaming a name in `f` drops
the wire to the old port. `f` uses the expression language on the package's page.

## Ports

### Inputs

One input for each name that `f` uses. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `f` | text | `sin(t)` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
