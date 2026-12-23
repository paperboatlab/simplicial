# PID

Drives an error to zero: proportional, integral and derivative terms. n filters the derivative; u\_min \< u\_max limits the output, with anti-windup (clamp or back\_calc with kt). Equal limits: none.

![The PID block](pid-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `pid`

## Description

`n` filters the derivative (0: none). With `u_min` < `u_max` the output is limited (equal: no
limit), and `anti_windup` keeps the integral from running away while it is: `none`, `clamp`
(stop integrating) or `back_calc` (bleed the excess back at rate `kt`). PID is linear for the
Analysis drawer when `n > 0`.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `e` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal |  |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `kp` | number | `1` |  |  |
| `ki` | number | `0` |  |  |
| `kd` | number | `0` |  |  |
| `n` | number | `0` | rad/s |  |
| `u_min` | number | `0` |  |  |
| `u_max` | number | `0` |  |  |
| `anti_windup` | `none`, `clamp`, `back_calc` | `clamp` |  |  |
| `kt` | number | `1` |  |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
