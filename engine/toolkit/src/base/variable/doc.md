Give the value of a variable.

## Description

The Variable block puts a variable of the flow, or of its station, on a wire. A block's settings take variables by their names, so you need this block only where the value has to travel on a wire.

The value stays the same during a run, unless the variable is tunable. Then the wire follows while you move the variable in the Variables card.

A number comes out as a number, a boolean as 1 or 0, a matrix as a matrix, and an option or a text as text. While Julix runs on the same computer, its variables can be chosen too.

> [!warning] Known fault
> A text from this block is refused by blocks whose input takes only text, such as [[change_case]]. Put a [[to_text]] between them.

## Examples

### Set a motor's voltage in one place

The flow has a variable `volts` with the value 6, and the motor turns at 2 rad/s for each volt.

![[variable-voltage.psf]]

The Display shows 12 rad/s. Set `volts` to 12 in the Variables card, and the next run shows 24. Every block that uses `volts` follows.

## Outputs

- `y`: The variable's value.

## Parameters

- `name`: The variable, chosen from a list. The run fails when there is none by that name.

## See also

- **Topics:** [[guides/write/use-variables|Use variables]]
- **Blocks:** [[constant]], [[boolean]], [[text]]
