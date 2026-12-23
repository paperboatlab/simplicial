# Variable

Give the value of a variable.

![The Variable block](variable-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `variable`

## Description

The Variable block puts a variable of the flow, or of its station, on a wire. A block's settings take variables by their names, so you need this block only where the value has to travel on a wire.

The value stays the same during a run, unless the variable is tunable. Then the wire follows while you move the variable in the Variables card.

A number comes out as a number, a boolean as 1 or 0, a matrix as a matrix, and an option or a text as text. While Julix runs on the same computer, its variables can be chosen too.

> [!warning] Known fault
> A text from this block is refused by blocks whose input takes only text, such as [[reference/blocks/string/change_case|Change Case]]. Put a [[reference/blocks/base/to_text|To Text]] between them.

## Examples

### Set a motor's voltage in one place

The flow has a variable `volts` with the value 6, and the motor turns at 2 rad/s for each volt.

![[reference/blocks/base/variable-voltage.psf]]

The Display shows 12 rad/s. Set `volts` to 12 in the Variables card, and the next run shows 24. Every block that uses `volts` follows.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The variable's value. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `name` | a variable | empty | The variable, chosen from a list. The run fails when there is none by that name. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/write/use-variables|Use variables]]
- **Blocks:** [[reference/blocks/base/constant|Number]], [[reference/blocks/base/boolean|Boolean]], [[reference/blocks/base/text|Text]]
