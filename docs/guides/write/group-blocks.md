# Group blocks

Use this to fold part of a flow into one block, or to frame it with a title.

1. Select the blocks.
2. Press **Group** in the bar above them.
3. Choose **Subsystem**, **Story** or **Frame**.
4. Give it a name.
5. Double click a group to open it.

A subsystem or story shows as one block with its own ports. A frame is a titled box round the blocks.

## Variations

- Inside a group, the **In** and **Out** blocks make its ports. **New input** and **New output** add them.
- A **story** is one step of a step flow. It has **seconds**, how long it runs when a path arrives (0: once), and a reset that starts its blocks afresh each time.
- **Collapse to one block** folds a frame.
- **Ungroup** puts the blocks back.

## If it doesn't work

- *A story is one step of a Step flow, round signal blocks only*: take step blocks out of the selection.
- *A frame goes round blocks on one level, not round groups*.

## See also

- [[guides/write/save-a-subsystem]]
- [[guides/write/write-a-step-flow]]
