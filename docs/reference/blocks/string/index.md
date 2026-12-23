# Text blocks

Put texts together, cut them, search them and change their letters.

Text travels on a wire like a number does. Use it to write a line for the Console or a report, to read a line that a device or a file sends, and to choose a branch by a word.

[[reference/blocks/string/format|Format]] fills values into a sentence, and [[reference/blocks/string/concat|Concat]] joins values one after the other. Both take numbers too, and turn them into text. [[reference/blocks/string/split|Split]] takes a line apart, and gives the numbers in it as a vector.

[[reference/blocks/string/text_test|Text Test]] looks for a word. It gives 1 or 0 in a signal flow, and chooses the way in a step flow.

> [!warning] Known fault
> Blocks whose input takes only text refuse a wire from a [[reference/blocks/base/text|Text]] block, a [[reference/blocks/base/variable|Variable]] block, or the `name` of a [[reference/blocks/board/choice|Choice]]. Put a [[reference/blocks/base/to_text|To Text]] block between them, or let a [[reference/blocks/string/format|Format]] block give the text.

## Blocks

### Put together

|  | Block | What it does |
| :---: | --- | --- |
| ![Format](format-light.svg) | [[reference/blocks/string/format\|Format]] | Fill values into a sentence. |
| ![Concat](concat-light.svg) | [[reference/blocks/string/concat\|Concat]] | Join values into one text. |

### Take apart

|  | Block | What it does |
| :---: | --- | --- |
| ![Split](split-light.svg) | [[reference/blocks/string/split\|Split]] | Take a text apart at a sign. |
| ![Substring](substring-light.svg) | [[reference/blocks/string/substring\|Substring]] | Take a piece out of a text. |
| ![Trim](trim-light.svg) | [[reference/blocks/string/trim\|Trim]] | Take the spaces off the ends of a text. |

### Search and change

|  | Block | What it does |
| :---: | --- | --- |
| ![Text Test](text_test-light.svg) | [[reference/blocks/string/text_test\|Text Test]] | Test whether a text contains another one. |
| ![Replace](replace-light.svg) | [[reference/blocks/string/replace\|Replace]] | Replace a word or a sign in a text. |
| ![Change Case](change_case-light.svg) | [[reference/blocks/string/change_case\|Change Case]] | Write a text in capital or small letters. |
| ![Length](length-light.svg) | [[reference/blocks/string/length\|Length]] | Count the letters of a text. |

## Related information

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/base/text|Text]], [[reference/blocks/base/to_number|To Number]], [[reference/blocks/base/to_text|To Text]], [[reference/blocks/step/say|Say]]

## Contents

### Put together

```toctree
[[reference/blocks/string/format]]
[[reference/blocks/string/concat]]
```

### Take apart

```toctree
[[reference/blocks/string/split]]
[[reference/blocks/string/substring]]
[[reference/blocks/string/trim]]
```

### Search and change

```toctree
[[reference/blocks/string/text_test]]
[[reference/blocks/string/replace]]
[[reference/blocks/string/change_case]]
[[reference/blocks/string/length]]
```
