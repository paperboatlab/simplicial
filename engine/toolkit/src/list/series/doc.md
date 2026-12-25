Make a list of numbers with a fixed step.

## Description

The Series block gives a list of `count` numbers. The first is `start`, and each one after it is larger by `step`.

Take this block when you know the step, and [[range]] when you know the last number.

## Examples

### Place the posts of a fence

A fence has 5 posts, 2.5 m apart. The first stands at 0 m.

![[series-posts.psf]]

The display shows 0, 2.5, 5, 7.5 and 10, in metres.

## Outputs

- `y`: The list.

## Parameters

- `start`: The first number.
- `step`: Added from one number to the next. A negative one makes the list go down.
- `count` (whole number from `0` to `1000000`): How many numbers. `0` gives an empty list.

## See also

- **Blocks:** [[range]], [[item]], [[aggregate]], [[list_length]]
