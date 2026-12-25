# Valves

One output per valve named.

![The Valves block](valves-light.svg)

**Toolkit:** [[rig/index|rig]] · **Type:** `valves`

## Description

An output for each of `names`, open while `u` is above `0`.

## Ports

### Inputs

| Port | Form | Type |
| --- | --- | --- |
| `u` | `signal`, `step` | signal |
| `in` | `step` | step |

### Outputs

One output for each name in `names`. With its default:

| Port | Form | Type |
| --- | --- | --- |
| `a` | `signal` | signal |
| `b` | `signal` | signal |
| `a` | `step` | step |
| `b` | `step` | step |

## Parameters

| Parameter | Values | Default |
| --- | --- | --- |
| `form` | `signal`, `step` | `signal` |
| `names` | text | `a b` |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
