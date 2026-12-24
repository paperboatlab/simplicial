# Subsystem blocks

Give a subsystem or a story its inputs and outputs.

A subsystem folds several blocks into one block with ports of its own. Each of these ports is a block inside: an [[reference/blocks/group/inport|In]] for an input, an [[reference/blocks/group/outport|Out]] for an output. Both pass any value on as it is.

You seldom add them yourself. When you put blocks into a subsystem, every wire that crosses its border gets an In or an Out. Add one where the subsystem needs another port.

A story, the group that works as one step of a step flow, has its ports in the same way.

These two blocks are part of every station, also of one that has none of the other toolkits.

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![In](inport-light.svg) | [[reference/blocks/group/inport\|In]] | Give a subsystem an input. |
| ![Out](outport-light.svg) | [[reference/blocks/group/outport\|Out]] | Give a subsystem an output. |

## Related information

- **Topics:** [[guides/write/group-blocks|Group blocks]], [[guides/write/save-a-subsystem|Reuse a subsystem]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/base/index|Basic blocks]], [[reference/blocks/step/index|Step blocks]]

## Contents

### Blocks

```toctree
[[reference/blocks/group/inport]]
[[reference/blocks/group/outport]]
```
