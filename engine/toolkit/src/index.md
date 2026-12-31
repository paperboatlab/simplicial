# Blocks

Every block that comes with Simplicial, each with a page of its own.

A *toolkit* is a set of blocks on one subject. The ones on this page are built in. The scratchpad has all of them, and a station has those its author chose, often with blocks of its own.

## Find and add a block

Double-click an empty spot of the Flow, type the name of a block and press {kbd}`Enter`. When you don't know the name, press **Add block**. The search of the Block library also reads what the blocks do. [[guides/write/add-and-wire-blocks|Add and wire blocks]] shows both.

Number, Matrix, Text and Boolean are the four types of one block, the [[constant]].

## Read a block's page

A page says what its block computes and shows an example with the result. After that come the ports, the parameters and a table of characteristics:

| Characteristic | What it says |
| --- | --- |
| Flows | Whether the block works in signal flows, in step flows or in both. |
| Signals | *Element by element* means that a vector can go in, and the block works on each of its numbers. |
| Continuous states | How many values the solver works out over time for this block. |
| Direct feedthrough | *Yes* means that the output follows the input at once. A loop needs a block with *No* in it. |

A parameter takes a value, the name of a variable or a formula. When the variable is [[guides/write/use-variables|tunable]], the [[pid]], the [[lamp]] and all blocks that keep nothing from the past follow it during the run. The others take the new value with the next run, and the Console says so.

## Built-in toolkits

- `continuous`, `base`, `math`, `discrete`, `signal`, `list`, `string`, `board`, `pins`, `step`, `group`

## Optional toolkits

You install these when you need them: [[guides/run/install-toolkits|Install a toolkit]]. Their blocks have pages of their own.

| Toolkit | What it brings |
| --- | --- |
| [control](https://paperboatlab.org/toolkits/control/) | Filters, nonlinear blocks, state-space design and estimation, and model predictive control. |
| [optimization](https://paperboatlab.org/toolkits/optimization/) | Linear, quadratic and nonlinear programs, each solved as one step of a step flow. |
| [opencv](https://paperboatlab.org/toolkits/opencv/) | Image processing, and an instrument for images on the Board. |
| [meshop](https://paperboatlab.org/toolkits/meshop/) | Operations on triangle meshes. |

When an optional toolkit has a type of block that is built in, the built-in one stays, and the station's log says that the other was skipped.

## Related information

- **Topics:** [[guides/write/add-and-wire-blocks|Add and wire blocks]], [[guides/write/use-variables|Use variables]], [[guides/stations/index|Write stations]]
- **Concepts:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[concepts/flows-and-stations|Flows and stations]]
