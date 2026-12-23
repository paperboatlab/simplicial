Give on or off, as 1 or 0.

## Description

The Boolean block puts 1 on its wire while `value` is on, and 0 while it is off. Use it for a choice you make before the run, for example whether a heater works.

To switch something while the flow runs, use a [[switch]] on the Board.

## Examples

### Switch a heater on

The If block passes 2000 W on while `on` holds, and 0 W otherwise.

![[boolean-heater.psf]]

With `value` on, the Display shows 2000. With `value` off, it shows 0.

## Outputs

- `y`: 1 for on, 0 for off.

## Parameters

- `value`: On or off, or the name of a boolean variable.

## See also

- **Topics:** [[guides/write/use-variables|Use variables]]
- **Blocks:** [[switch]], [[constant]], [[if]], [[to_boolean]]
