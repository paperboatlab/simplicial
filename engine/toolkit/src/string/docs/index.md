# Text blocks

Put texts together, cut them, search them and change their letters.

Text travels on a wire like a number does. Use it to write a line for the Console or a report, to read a line that a device or a file sends, and to choose a branch by a word.

[[format]] fills values into a sentence, and [[concat]] joins values one after the other. Both take numbers too, and turn them into text. [[split]] takes a line apart, and gives the numbers in it as a vector.

[[text_test]] looks for a word. It gives 1 or 0 in a signal flow, and chooses the way in a step flow.

> [!warning] Known fault
> Blocks whose input takes only text refuse a wire from a [[text]] block, a [[variable]] block, or the `name` of a [[choice]]. Put a [[to_text]] block between them, or let a [[format]] block give the text.

## Blocks

### Put together

- `format`, `concat`

### Take apart

- `split`, `substring`, `trim`

### Search and change

- `text_test`, `replace`, `change_case`, `length`

## Related information

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[text]], [[to_number]], [[to_text]], [[say]]
