# string

Text on the wires: formatting, joining, splitting, searching and changing case. `format` makes
its inputs from the placeholders in its template (`"{first} {last}"`), `concat` joins any
values as text, and `text_test` is a magic block: a 1 or 0 in its signal form, a `yes`/`no`
branch in its step form.

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Change Case](change_case-light.svg) | [[reference/blocks/string/change_case\|Change Case]] | Converts text to upper, lower, or title case. |
| ![Concat](concat-light.svg) | [[reference/blocks/string/concat\|Concat]] | Concatenates its inputs formatted as text. |
| ![Format](format-light.svg) | [[reference/blocks/string/format\|Format]] | Fills template string with values from dynamic input sockets. |
| ![Length](length-light.svg) | [[reference/blocks/string/length\|Length]] | Returns the character count of text. |
| ![Replace](replace-light.svg) | [[reference/blocks/string/replace\|Replace]] | Replaces occurrences of find with replace in text. |
| ![Split](split-light.svg) | [[reference/blocks/string/split\|Split]] | Splits text by delimiter into tokens, a numeric vector, and count. |
| ![Substring](substring-light.svg) | [[reference/blocks/string/substring\|Substring]] | Extracts a substring from text. |
| ![Text Test](text_test-light.svg) | [[reference/blocks/string/text_test\|Text Test]] | Tests if text contains, starts with, or ends with a query string. |
| ![Trim](trim-light.svg) | [[reference/blocks/string/trim\|Trim]] | Trims leading and/or trailing whitespace from text. |

## Contents

### Blocks

```toctree
[[reference/blocks/string/change_case]]
[[reference/blocks/string/concat]]
[[reference/blocks/string/format]]
[[reference/blocks/string/length]]
[[reference/blocks/string/replace]]
[[reference/blocks/string/split]]
[[reference/blocks/string/substring]]
[[reference/blocks/string/text_test]]
[[reference/blocks/string/trim]]
```
