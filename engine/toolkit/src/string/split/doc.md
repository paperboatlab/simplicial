Take a text apart at a sign.

## Description

The Split block cuts its text at each `delimiter`, and leaves the delimiter out. It gives the parts in three ways:

- `y` is the part at the place `index`. The first is at 0. With `index` below 0 it is all of the parts, each on a line of its own.
- `vector` holds the parts that are numbers, in their order. Other parts are left out.
- `count` is the number of parts, numbers or not.

A part that doesn't exist is an empty text. An empty text has 0 parts. An empty `delimiter` cuts after every letter.

> [!warning] Known fault
> With an empty `delimiter`, a letter such as ü or é is cut into pieces, and the run stops with an error. Set a `delimiter` for texts with such letters.

## Examples

### Read a line of measurements

A device sends `3.2;4.1;5.9`. `delimiter` is `;` and `index` is 1. A [[format]] block gives the text.

![[split-line.psf]]

`second` shows 4.1, `numbers` shows 3.2, 4.1 and 5.9, and `how_many` shows 3.

## Inputs

- `text`: The text.
- `delimiter`: Where to cut, in place of the setting.

## Outputs

- `y`: One part, or all of them.
- `vector`: The parts that are numbers.
- `count`: The number of parts.

## Parameters

- `delimiter`: Where to cut: one sign, or more in a row.
- `index`: The part for `y`. `0` is the first, below 0 all.

## See also

- **Blocks:** [[concat]], [[substring]], [[to_number]], [[aggregate]]
