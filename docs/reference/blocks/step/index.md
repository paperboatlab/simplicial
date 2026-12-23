# step

The path of a Step flow (`flows = ["step"]`): control passes along step wires from one block to the
next. Hats start a path: `start` once, `when` each time its signal `cond` rises. Then
`wait`, `repeat` (leaves by `loop` `times` times, then by `done`), `while`, `say`,
`join` and `stop`, which ends the whole run. To branch, use a [base](../base/index.md) logic
block in its step form. See [Flows](https://paperboatlab.org/apps/simplicial/user_manual.html#flow).

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Join](join-light.svg) | [[reference/blocks/step/join\|Join]] | Waits for paths to arrive, then goes on as one. |
| ![Repeat](repeat-light.svg) | [[reference/blocks/step/repeat\|Repeat]] | Leaves by loop a number of times, then by done; count is the lap. |
| ![Say](say-light.svg) | [[reference/blocks/step/say\|Say]] | Writes a line to the Console as the path passes. |
| ![Signal → Step](signal_step-light.svg) | [[reference/blocks/step/signal_step\|Signal → Step]] | Turns a 0/1 (boolean) signal into a step: starts a path when it rises (or falls). |
| ![Start](start-light.svg) | [[reference/blocks/step/start\|Start]] | Starts a path once, when the run begins. |
| ![Step → Signal](step_signal-light.svg) | [[reference/blocks/step/step_signal\|Step → Signal]] | Sets its signal y to value when a path passes, and holds it until one passes again. |
| ![Stop](stop-light.svg) | [[reference/blocks/step/stop\|Stop]] | Ends the whole run. |
| ![Wait](wait-light.svg) | [[reference/blocks/step/wait\|Wait]] | Holds the path for a while. |
| ![When](when-light.svg) | [[reference/blocks/step/when\|When]] | Starts a path each time its condition rises (or falls): a key, a threshold. |
| ![While](while-light.svg) | [[reference/blocks/step/while\|While]] | Leaves by loop while its condition holds. |

## Contents

### Blocks

```toctree
[[reference/blocks/step/join]]
[[reference/blocks/step/repeat]]
[[reference/blocks/step/say]]
[[reference/blocks/step/signal_step]]
[[reference/blocks/step/start]]
[[reference/blocks/step/step_signal]]
[[reference/blocks/step/stop]]
[[reference/blocks/step/wait]]
[[reference/blocks/step/when]]
[[reference/blocks/step/while]]
```
