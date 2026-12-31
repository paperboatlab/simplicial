# Take a screenshot

Take a picture of a flow, the Board or a scene on the Station page, for a report or a question to a colleague. You can put numbers and arrows on it. For a plot alone, the Scope writes a picture of its own, which stays sharp at every size when you choose SVG.

## Take a flow for a report

The controller of `motor-speed.psf` should stand in a report, with a number on each block that the text explains.

1. Set the window up as the picture should show it. Choose **Navigator** to give the flow the whole window, and press the last key at the bottom left to fit the flow in.
2. Choose {menu}`View > Screenshot and annotate…`.
3. Next to **What**, choose **A panel** and click the Flow panel. Press **Capture**. In a browser tab, the browser asks first whether the page may see itself.
4. Press {kbd}`N` and click the Sum, the PID and the Transfer function. They get the numbers 1, 2 and 3.
5. Press **Copy** to paste the picture into your report, or **Save…** to keep it in the hub.

**Save…** writes the picture into the folder `screenshots`, and beside it a small file that remembers your numbers. When you have tuned the gains, {menu}`View > Retake the last screenshot` takes the panel again and puts the numbers back in their places.

{menu}`View > Screenshot the window to the clipboard` copies the whole window at once, without questions and marks.

All apps have this tool. Its choices, marks and keys are in the Paperboat guide: [Take a screenshot](pb:paperboat/guides/organise/screenshot).

## Take a plot

Press **More** below a [[guides/see-results/plot-with-the-scope|Scope]]. Under **Export**, **Picture, PNG** and **Picture, SVG** save the plot, and **Copy picture** ({kbd}`Ctrl Shift C`) puts it on the clipboard. This picture has the curves, axes and names, and nothing of the window round it.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| **Save…** is grey | No folder or hub is open, or the flow is an example. **Copy** works in both cases. |

## See also

- **Topics:** [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]], [[guides/see-results/save-results|Save results to a file]] for the numbers
- **Paperboat:** [Take a screenshot](pb:paperboat/guides/organise/screenshot), [Screenshots](pb:paperboat/reference/screenshots)
