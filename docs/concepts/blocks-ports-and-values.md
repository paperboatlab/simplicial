# Blocks, ports and values

A block takes values on its input ports and gives values on its output ports. A wire joins an output to an input. A value is a number, a vector, a matrix, a table, text or an opaque handle such as an image. In a step flow, step ports carry control instead of a value.

An unwired number input reads 0. Many blocks run element by element on a vector, so one Gain serves six signals. One output can feed many inputs; an input takes one wire.

A setting on a block takes a number, a variable or a formula of variables. A tunable variable changes the block while the run goes on.

In practice: use **Mux** and **Demux** to build and split vectors, and **In** and **Out** to give a subsystem its ports.

## See also

- [[guides/write/add-and-wire-blocks]]
- [[reference/blocks/index|Blocks]]
