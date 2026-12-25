---
help: ["simplicial.block.boolean"]
---

# Boolean

Give on or off, as 1 or 0.

![The Boolean block](boolean-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `boolean`

## Description

The Boolean block puts 1 on its wire while `value` is on, and 0 while it is off. Use it for a choice you make before the run, for example whether a heater works.

To switch something while the flow runs, use a [[reference/blocks/board/switch|Switch]] on the Board.

## Examples

### Switch a heater on

The If block passes 2000 W on while `on` holds, and 0 W otherwise.

![[reference/blocks/base/boolean-heater.psf]]

With `value` on, the Display shows 2000. With `value` off, it shows 0.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | 1 for on, 0 for off. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `value` | on, off | on | On or off, or the name of a boolean variable. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/write/use-variables|Use variables]]
- **Blocks:** [[reference/blocks/board/switch|Switch]], [[reference/blocks/base/constant|Number]], [[reference/blocks/base/if|If]], [[reference/blocks/base/to_boolean|To Boolean]]
