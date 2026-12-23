# Item

The item of its list at index (0 the first, -1 the last); input i, when wired, is the index.

![The Item block](item-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `item`

## Description

The item at `index` (0 the first, -1 the last), or at input `i` when it is wired. An index
outside the list fails the run, naming the block.

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `list` | `numbers` | numbers |  |
| `i` | `numbers`, `points` | signal |  |
| `list` | `points` | points |  |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `numbers` | signal |  |
| `y` | `points` | vector |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `numbers`, `points` | `numbers` |  |
| `index` | number | `0` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
