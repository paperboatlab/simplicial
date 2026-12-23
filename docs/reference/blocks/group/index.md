# group

A subsystem's or story's ports, as blocks inside it. `inport` (In) is an input: a port on the
group's block outside, and its value inside. `outport` (Out) is an output: what is wired to it
inside leaves by a port outside. Each port is named by the block's `name` (else In 1, Out 2… in
the order they stand inside, top to bottom). Both pass their value through unchanged, of any type.
Every station's catalog has them, without importing `group`. See [Flows](https://paperboatlab.org/apps/simplicial/user_manual.html#flow).

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![In](inport-light.svg) | [[reference/blocks/group/inport\|In]] | An input of the subsystem or story it is in: a port on the group's block outside, named by name, and its value here. |
| ![Out](outport-light.svg) | [[reference/blocks/group/outport\|Out]] | An output of the subsystem or story it is in: what is wired to it leaves by a port on the group's block outside, named by name. |

## Contents

### Blocks

```toctree
[[reference/blocks/group/inport]]
[[reference/blocks/group/outport]]
```
