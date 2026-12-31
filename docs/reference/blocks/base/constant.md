---
help: ["simplicial.block.constant"]
---

# Constant

Give a value you set: a number, a matrix, a text or a boolean.

![The Constant block](constant-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `constant`

## Description

The Constant block puts the value you set on a wire and keeps it there. Use it for a setpoint, a limit, the name of a mode, or any other value that a port needs. The block shows its value on the canvas.

Its card begins with the **type** of the value. The field **value** below it, and what goes out on the wire, change with the type:

| Type | For example | What the wire carries |
| --- | --- | --- |
| **number** | `6`, or `kp / 5` with a variable `kp` | The number |
| **matrix** | `0 -1; 1 0` | The matrix, as one value |
| **text** | `Level:` | The text |
| **boolean** | on | 1 for on, 0 for off |

Type the rows of a matrix with `;` between them, and the numbers of a row with spaces: `1 2; 3 4` has the rows 1 2 and 3 4. Commas, new lines and brackets work too. The card shows the cells below, where you can change each of them. Every row needs the same number of columns. The card says under the field which row is too short, for example *row 2 has 1 column, expected 2*, and the run stops before it starts. A single column, such as `2; 1`, is how a list of numbers goes into a matrix block.

A wire joins an output only to an input that can take its value. A matrix goes into [[reference/blocks/math/multiply|Matrix multiply]] and the other matrix blocks, a text into the [[reference/blocks/string/index|text blocks]], and all four types go into a [[reference/blocks/board/display|Display]]. To calculate with a text such as `12.5`, put a [[reference/blocks/base/to_number|To Number]] between them.

### Number, Matrix, Text and Boolean

The search that you open with {kbd}`/` on the Flow finds the block under these four names as well. Each of them places a Constant of that type. A number that you type there has a row of its own: **Number 0.2** places a Constant with the value 0.2.

A flow can be older than this block, from a time when Number, Matrix, Text and Boolean were four blocks. It opens with a Constant in the place of each, and gives the same results. Once you have saved it, an older Simplicial can't open it whole any more.

## Examples

### Turn a motor at a fixed voltage

A motor turns at 2 rad/s for each volt, and a Constant of the type **number** gives it 6 V.

![[reference/blocks/base/constant-motor.psf]]

The Display shows 12 rad/s.

### Rotate a point

The matrix `0 -1; 1 0` turns a point by 90° around the origin. The point 2, 1 is a matrix of one column, `2; 1`. Both are Constants of the type **matrix**.

![[reference/blocks/base/constant-rotate.psf]]

The Display shows a matrix of two rows, −1 and 2: the point has moved to −1, 2.

### Put a label in front of a number

[[reference/blocks/string/concat|Concat]] joins two values into one text. The label is a Constant of the type **text**, the level one of the type **number**.

![[reference/blocks/base/constant-label.psf]]

The Display shows *Level: 1.25*.

### Switch a heater on

The [[reference/blocks/base/if|If]] passes 2000 W on while `on` holds, and 0 W otherwise. `on` is a Constant of the type **boolean**.

![[reference/blocks/base/constant-heater.psf]]

With `value` on, the Display shows 2000. With `value` off, it shows 0.

## Ports

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `number`, `matrix`, `boolean` | signal | The value. A boolean is 1 for on and 0 for off. |
| `y` | `text` | text | The text. |

## Parameters

| Parameter | Form | Values | Default | Description |
| --- | --- | --- | --- | --- |
| `form` |  | `number`, `matrix`, `text`, `boolean` | `number` | The type of the value. The card calls it **type**. |
| `value` | `number` | number | `1` | The number, the name of a variable, or a formula. |
| `value` | `matrix` | matrix | `1 0; 0 1` | The rows of the matrix, or the name of a variable of the type **matrix**. |
| `value` | `text` | text | `hello` | The text, spaces included, or the name of a variable of the type **text**. |
| `value` | `boolean` | on, off | on | On or off, or the name of a variable of the type **boolean**. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Sample time | Constant |

## Tips

- When several blocks need the same value, make a [[guides/write/use-variables|variable]] of it and give each of them its name. If the variable is a tunable number or boolean, the value follows it while the flow runs.
- To switch something, or to choose between values, while the flow runs, use a [[reference/blocks/board/switch|Switch]] or a [[reference/blocks/board/choice|Choice]] on the Board.

## See also

- **Topics:** [[guides/write/use-variables|Use variables]]
- **Concepts:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[reference/blocks/base/variable|Variable]], [[reference/blocks/board/switch|Switch]], [[reference/blocks/signal/step|Step]], [[reference/blocks/math/identity|Identity]]
