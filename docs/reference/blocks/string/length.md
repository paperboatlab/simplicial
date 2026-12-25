---
help: ["simplicial.block.length"]
---

# Length

Count the letters of a text.

![The Length block](length-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `length`

## Description

The Length block gives the number of letters in its text. Spaces, digits and signs count too, and so do letters outside English: `Grüße` has 5. An empty text has 0.

## Examples

### Check a serial number

The serial numbers of a device have 7 letters. A [[reference/blocks/string/format|Format]] block gives `SN-2041`.

![[reference/blocks/string/length-serial.psf]]

The display shows 7. A [[reference/blocks/base/compare|Compare]] behind it can tell a number that is too short.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `text` | text | The text. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The number of letters. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## Tips

- An accent can be stored as a character of its own, as in some files from a Mac. Then é counts as two letters.

## See also

- **Blocks:** [[reference/blocks/string/substring|Substring]], [[reference/blocks/string/text_test|Text Test]], [[reference/blocks/list/list_length|List Length]], [[reference/blocks/base/compare|Compare]]
