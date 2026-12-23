# Aggregate

One number from its list: the sum, mean, min or max. Of points, one per coordinate (the mean is the centroid, min and max the corners of the bounding box).

![The Aggregate block](aggregate-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `aggregate`

## Description

The sum of an empty list is 0; its mean, min and max fail the run.

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `list` | `numbers` | numbers |  |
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
| `op` | `sum`, `mean`, `min`, `max` | `sum` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
