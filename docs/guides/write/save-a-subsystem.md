# Reuse a subsystem

Save a subsystem as a file, and you can place it in any flow, as often as you like. Each copy has its own values, and all of them follow the file when you improve it.

![A Step feeds two blocks called Speed controller, left and right, each with three values, each in front of its own motor.](../../shots/simplicial-save-a-subsystem-two-motors-light.webp)

*One controller, used twice. The left motor (1) turns at 20 rad/s for each volt, the right one (2) at 15, so their gains differ.*

The two motors of this flow need different gains, but the controller is the same. It comes from the subsystem *Speed controller* that [[guides/write/group-blocks|Group blocks]] makes.

## Choose its parameters

A subsystem hides the params of its blocks. Decide which of them its user should see:

1. Press **params** on the subsystem.
2. At the left, tick **kp**, **ki** and **u_max** of the PID.
3. In the table at the right, give each a label, and a unit where it has one.

![A dialog with a list of params at the left and a table of three parameters at the right.](../../shots/simplicial-save-a-subsystem-parameters-light.webp)

*Tick a param inside the subsystem (1) to make it one of its parameters (2), then save the subsystem to a file (3).*

The ticked params now stand on the block itself, with their labels. Inside, the PID reads its gains from there.

| Column | Meaning |
| --- | --- |
| **Name** | The name to use inside, in params and formulas |
| **Label** | What the block shows. Without a label, the name |
| **Default** | The value of a new copy |
| **Unit**, **Min**, **Max** | Shown beside the field. The block warns when a value is out of range |
| **Heading** | A title above the first parameter of a group |

A param inside can compute with these names. In the example the PID's lower limit is `-u_max`, so one parameter sets both limits.

## Save it as a file

At the foot of the same dialog, type a name, `speed-controller.pss`, and press **Save as .pss** at the top of the dialog. The file is written beside the flow, so save the flow first.

From now on the subsystem on the canvas is *linked* to this file. You can look inside, but not change it there. Its values stay your own.

## Place it in a flow

Choose {menu}`Edit > Place a subsystem file…` and pick the file. Or press **Add block**: the files of the hub or folder you work in stand under **Subsystems**, and the search finds them. The block appears with its default values. Wire it, and set the values this copy needs.

The right motor in the picture is weaker. With a gain of 0.16 instead of 0.12, it reaches 100 rad/s in the same time as the left one.

## Change it for all flows

A linked subsystem is read from its file whenever a flow is opened. To improve the controller everywhere, change it once:

1. Press **unlink** on one copy. It becomes an ordinary subsystem again, and you can edit its inside.
2. Change it, and test it in this flow.
3. Press **params**, save it under the same file name and choose **Replace**.

Flows that link to the file have the new version the next time you open them. An unlinked copy stays as it is.

## Share it

To use a subsystem in other hubs, or to give it to others, put its file in a package: [[guides/share/make-a-package|Make a package]]. The subsystems of installed packages stand in the Block library under **Subsystems**, on a shelf with the package's name. Placed from there, a subsystem is a copy, and a later version of the package doesn't change it.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *Can't save: it uses what comes from outside it* | A block inside uses a variable of the flow, or is linked to an object of the station. The file has to work in any flow. For each case listed, press **Expose** to make it a parameter, or **Use its value**. |
| The block says its file is missing | The file was moved or renamed. Press **locate** and pick it, or **unlink** to go on without it. |

## See also

- **Topics:** [[guides/write/group-blocks|Group blocks]], [[guides/share/make-a-package|Make a package]], [[guides/write/use-variables|Use variables]]
- **Reference:** [[reference/formats|File formats]]
