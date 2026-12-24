# Make a station from a Modelica model

A plant whose equations you know needs no code. Write it in Modelica, and Articula, the app for Modelica models, makes the station. The inputs and outputs of the model become the ports of a block, and its parameters become properties that you change in Simplicial.

This is the tank that [[guides/stations/write-a-python-station|Write a station in Python]] builds in 70 lines:

```modelica
model Tank "A water tank with a hole in its floor"
  parameter Real area = 0.5 "Area of the floor in m2";
  parameter Real outlet = 0.01 "Area of the hole in m2";
  Modelica.Blocks.Interfaces.RealInput inflow "Water that comes in, in m3/s";
  Modelica.Blocks.Interfaces.RealOutput level(start = 0, fixed = true) "Level in m";
equation
  area * der(level) = inflow - outlet * sqrt(2 * 9.81 * max(level, 0));
end Tank;
```

The equation stands there as you would write it on paper, with `der(level)` for the rate of change of the level. A model can also be drawn from the parts of the Modelica library, such as motors, springs and electric circuits.

## Export the model

You need the app Articula, which you [add in the Launcher](pb:paperboat/guides/install/add-an-app), and Podman or Docker.

1. Open the model in Articula and press {kbd}`Ctrl E`.
2. Choose **Station** under **For Paperboat**.
3. Press **Export station**.

After a minute or two, the file `stations/tank.pst` is in your folder. [Export a station](pb:articula/guides/share/export-a-station) tells more about this side.

## Run it in Simplicial

1. Click `tank.pst` in **Files** and press **Open in Simplicial**.
2. Press **New blank flow**.

The flow is ready to run. It has a Step on the input `inflow`, the tank, and a Graph of its `level`. On the card of the Step, set **at** to `0` and **value** to `0.04`. Set the length of the run to 120 s and press {kbd}`Ctrl R`. The level ends at 0.81 m, as in the stations that are written by hand.

| In the model | In Simplicial |
| --- | --- |
| `RealInput inflow` | The input `inflow` of the block |
| `RealOutput level` | The output `level` |
| `parameter Real area` | A property of the tank, on the [[guides/write/edit-station-objects\|Station page]] |
| `level(start = 0, fixed = true)` | The property `level_start` |

The Station page shows the tank as a card with its properties. Only models of bodies in space, from the library's MultiBody, are drawn in 3D.

## Change the model

A property that you change in Simplicial counts for one flow. When the plant itself is different, change the model and export it to the same file again. Your flows go on working with it, as long as the inputs, the outputs and the parameters keep their names.

## Tips

- A station from Articula offers the blocks of signal, math, board, continuous and discrete. A Number isn't among them. A Step that starts **at** 0 does the same.
- To try a controller on the model that you designed it for, export a **Linear station** from the same dialog. It is the model close to one operating point.
- The package holds the Modelica text. If you have lost the model, `articula export --from-pst tank.pst` makes the station again from it.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *… can't be a station yet: …* | The model has a part that a station can't hold, such as a delay. The message names it, and [Station export](pb:articula/reference/export-station) says what to do instead |
| *tank (tank) has no input "inflow"* | You renamed the input since an earlier export. Delete its wire and draw it again |
| The Station page looks empty | Press **3D** and then **Graph**. The card comes to the middle |
| *It runs an FMU …* | Simplicial doesn't run FMUs. Export the model as a station, with the command in the message |

## See also

- **Topics:** [[guides/write/edit-station-objects|Change the station's objects]], [Export a station](pb:articula/guides/share/export-a-station)
- **Tutorials:** [Control a model in Simplicial](pb:articula/tutorials/station-for-simplicial), [Run a model from Articula in a flow](pb:paperboat/workflows/model-to-flow)
- **Reference:** [Station export](pb:articula/reference/export-station)
