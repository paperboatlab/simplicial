Show the latest value of a signal.

## Description

The Display block shows on the Board what arrives at `in`, with the name and the unit of the output it is wired to. After the run it keeps the last value. In a replay it shows the value at the time you are looking at.

Any value can go in:

| Input | What the display shows |
|---|---|
| a number | the number, rounded to four decimals |
| a text | the text |
| a vector | its first numbers, each after its place counted from 0, and how many there are; a larger instrument shows more |
| a matrix | its size and its first numbers, on a large instrument as a table |
| points | the first points and how many there are |

## Examples

### Show a number, a text and a vector

![[display-kinds.psf]]

| Display | Input | Shown |
|---|---|---|
| `number` | the number 21.456789 | *21.4568* |
| `text` | the text `ready` | *ready* |
| `vector` | the numbers from 0 to 9 | *0: 0.0000, 1: 1.0000, 2: 2.0000, …* and *10 vector* |

## Inputs

- `in`: The value to show. Not connected, it is 0.

## Tips

- A very small number shows as 0, for example 0.00001. Lead it through a [[gain]] first, to show it in a smaller unit.
- To see how a value changes over time, use a [[graph]].

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]]
- **Blocks:** [[graph]], [[lamp]], [[format]], [[type_of]]
