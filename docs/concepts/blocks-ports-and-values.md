# Blocks, ports and values

A block takes values in, computes, and gives values out. This page explains what a value can be, how one block can work on several signals at once, and why some things are inputs and others params.

## Ports and wires

The ports at the left of a block are its inputs, those at the right its outputs. A wire joins an output to an input. One output can feed any number of inputs. An input takes one wire, because two could disagree.

An input without a wire reads 0. A Sum with one of its two wires missing passes the other signal on, and a PID with no error to correct does nothing. A source such as Sine or Step has an input `t` for its time. Without a wire there, it follows the time of the run.

## What a wire carries

| Value | Example | Blocks that make it |
| --- | --- | --- |
| Number | A speed, a voltage. On and off are 1 and 0 | Most blocks |
| Vector | Several numbers in a fixed order: the speeds of two wheels | [[reference/blocks/base/mux\|Mux]] |
| Matrix or table | Rows of numbers: the points of an outline | [[reference/blocks/base/constant\|Constant]], [[reference/blocks/list/points\|Points]] |
| Text | The name of a recipe | [[reference/blocks/base/constant\|Constant]], [[reference/blocks/string/format\|Format]] |
| Something only its toolkit understands | A camera picture | Blocks of that toolkit |

The ports of a [[guides/write/write-a-step-flow|step flow]] are different: a wire between them carries no value, but says which block has its turn next.

A wire joins two ports of the same kind. Numbers and vectors go together, a list goes into a matrix's input as a column, and the port of a Display takes any value. A matrix of 1 by 1 is its number at an input that takes a number. When both ports have a unit, the units have to match as well. The canvas refuses a wire that doesn't fit and says why, for example *carries N into a port in rad* or *joins a text port to a signal port*.

Some outputs can give any kind of value, so only the run shows what comes. When a text, or a matrix larger than 1 by 1, reaches an input that takes a number, the run stops and names the block, the input and what reached it. The text `7` is a text too: [[reference/blocks/base/to_number|To number]] makes a number of it.

## Several signals on one wire

A robot has two wheels, each with a motor of its own. You don't need to draw the motor twice:

![[two-wheels.psf]]

*One Transfer function computes both motors.*

The Mux joins the two voltages into one vector and gives them the names `left` and `right`. The Transfer function works *element by element*: a vector goes in, every element gets a state of its own, and a vector comes out. With 3 V for the left motor from 1 s and 5 V for the right one from 2 s, the Scope draws two lines with those names. They settle at 60 and 100 rad/s:

![[two-wheels.csv]]

*The speeds of both motors in rad/s.*

Most blocks that compute with numbers work like this. The page of a block says so under **Block characteristics**. When a vector and a number meet in one block, the number counts for every element. Two vectors that meet need the same length, or the run stops and says which lengths it found. A [[reference/blocks/base/demux|Demux]] takes a vector apart again.

## Inputs and params

An input can change at every step of a run. A *param* belongs to the design: the gains of a PID, the limits of an Integrator, the time at which a Step jumps. You set it before the run, and it stays.

A param takes a number, or the name of a [[guides/write/use-variables|variable]] that several blocks share. Make the variable *tunable* and you can move it while the flow runs.

A wire can't go into a param. Some blocks have an input that takes the place of one, such as the limits of a [[reference/blocks/math/clamp|Clamp]], or the gains of a [[reference/blocks/continuous/pid|PID]] with `external_gains` on. In other blocks, multiply by the signal with an [[reference/blocks/math/arithmetic|Arithmetic]] block.

## Names

Every block has a name in its flow. One that you add gets its type and a number, such as `pid-1`. The flows of this guide use names that say what a block is for, such as `controller`. To do the same in a flow of yours, open the [[reference/formats|flow file]] in a text editor and change the name everywhere it stands, in the wires too.

A signal is called after the block and the port it comes from: `controller.u` is what the PID gives out. You meet these names in the plots, in the Console and in results files. For a name that you choose in the window, wire the signal to a [[reference/blocks/base/to_series|To series]] block, which records it under the name you type, or join signals with a Mux: its names become the names of the lines in a plot.

## See also

- **Topics:** [[guides/write/add-and-wire-blocks|Add and wire blocks]], [[guides/write/use-variables|Use variables]]
- **Concepts:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Reference:** [[reference/blocks/index|Blocks]]
