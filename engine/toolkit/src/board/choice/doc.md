Pick one of several options by hand during a run.

## Description

The Choice block puts its options on the Board, and you click the one you want. `y` gives its place, counted from 0, and `name` its text.

You can choose during a run only. The run goes in real time. Before a run the Board marks the option at `initial`, which the run starts with. After the run it keeps the last one, until you change `initial` or `options`. An `initial` written as a formula is marked once a run has worked it out.

While the flow runs on a board you choose the same way, and `y` alone goes there: text stays on this computer. Before an Upload you confirm the option it keeps there, filled in with the last run's, or with `initial` before any run.

## Examples

### Change gears

The options are slow, normal and fast, and `initial` is 1, so the run starts at normal. The [[series]] holds the three speeds 10, 25 and 40 m/s, and the [[item]] takes the one at the place `y`. Click **fast** after about 1 s and **slow** after about 3 s.

![[choice-speed.psf]]

The speed goes from 25 to 40 and then to 10 m/s:

![[choice-speed.csv]]

## Outputs

- `y`: The place of the option, from 0.
- `name`: The text of the option.

## Parameters

- `initial`: The place of the first choice. It is held between 0 and the last option.
- `options`: The options, with commas, semicolons or new lines between them.

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[switch]], [[item]], [[signal_switch]], [[to_text]]
