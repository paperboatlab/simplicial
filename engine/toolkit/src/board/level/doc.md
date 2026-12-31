Show a number as a bar that fills.

## Description

The Level block puts a bar on the Board that fills with what arrives at `in`, from `from` to `to`. Where the range goes over zero, the bar is drawn from zero to either side.

Above the range the bar is full and red. Below it the bar is empty, with a red outline; where the range goes over zero, it is full and red to the lower side instead. The number still says what arrived.

A `from` or `to` written as a formula shows once a run has worked it out.

## Examples

### A push to both sides

The push swings between -1 and 1. The bar goes up and down from the middle.

![[level-push.psf]]

## Inputs

- `in`: The number to show.

## Parameters

- `from`: The number of an empty bar, or the lower end.
- `to`: The number of a full bar, above `from`.

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]]
- **Blocks:** [[gauge]], [[display]], [[lamp]], [[slider]]
