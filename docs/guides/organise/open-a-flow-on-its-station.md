# Open a flow on its station

A flow knows the station it was made on: its name, its version and where it lies. When you open the flow, Simplicial finds that station and starts it, and you can run. This page is about the times when it asks you something first.

The examples use a hub, **Furuta Lab**, with two stations and their flows:

| Station | Flows made on it |
| --- | --- |
| `stations/cart-pole.pst` | `flows/balance.psf`, `flows/swing-up.psf` |
| `stations/tank.pst` | `flows/fill.psf` |

## The window has another station

`balance.psf` is open, and you open `fill.psf`. One window works on one station, so Simplicial asks under the title **Another station**:

*fill.psf is a flow on tank, and this window works on cart-pole. Switch it to tank, or open the flow on cart-pole.*

| Key | What happens |
| --- | --- |
| **Switch** | The window starts the tank and opens the flow |
| **Open on cart-pole** | The flow opens on the station that the window has, and is marked as changed. Save it to keep it on this station |
| **New window** | The window stays as it is, and the flow opens beside it with its own station |

A station that runs already, for another window for example, is used as it is, and no second one starts.

In a [[guides/share/work-in-a-shared-hub|shared hub]], a guest gets no **Open on** key, and neither does the host while somebody else has the flow open. It would change the station of a flow that others work on.

If both stations have the same name, the question gives their versions too, such as *tank 0.2.0* and *tank 0.1.0*. Two copies of one version are told apart by the places where they lie. Simplicial removes the folder that it unpacked from an older version of a `.pst` when you open a newer one, unless you changed something in it.

## The station has moved

Somebody has tidied up, and `cart-pole.pst` now lies in `models`. Simplicial looks in these places, one after the other:

1. The place that the flow names.
2. The folder or hub you work in, for a station of the same name.
3. The stations installed on your computer, and the examples.
4. The stations that are running.

If there are several of that name, it takes the version the flow was made on, or else the newest. So the flow opens, and a notification says what happened: *Found cart-pole at models/cart-pole.pst; the flow pointed to ../stations/cart-pole.pst.* Press **Save** on it, and the flow remembers the new place.

In a terminal, `paperboat run` and `paperboat open` look in the same places. For a flow that lies in no hub, the second place is the folder that the flow is in.

A station that you pack or export again, under the same name and in the same place, is still the station of its flows. They open on the new one without a question.

## The station can't be found

![A dialog that says Can't find cart-pole 0.2.0, with a list of four places and three buttons.](../../shots/simplicial-open-a-flow-on-its-station-not-found-light.webp)

*Simplicial says where it looked (1). Point to the station yourself (2), or look at the flow without it (3).*

This is what you see when somebody sent you a flow and forgot the station. Ask for the `.pst` file, put it into the folder or hub, and open the flow again. In a hub there is also **Find the station…**, for a station that has got another name since: pick its `.pst`, and confirm with **Use it**.

**Open without a station** shows the flow only to look at. Simplicial doesn't know its blocks then: they are drawn in red and marked *missing*, and nothing runs. The next flow that you open goes to its own station again.

## The station has changed

A station gets new versions. You open `swing-up.psf`, which was saved on version 0.2.0, and the package is now 0.3.0. The flow opens, with a warning:

*cart-pole is 0.3.0; swing-up was made on 0.2.0. 1 of its changes doesn't fit.*

In this flow the pole starts at 0.3 rad: somebody set the property `theta0` of the cart-pole. Version 0.3.0 calls this property `start_angle`, so the value has nowhere to go. **Review** lists what doesn't fit, each with the reason:

| Change | Why | Your choice |
| --- | --- | --- |
| `objects.cart-pole-1.theta0` | cart-pole-1 has no property theta0 | **Keep** or **Remove** |

What you keep stays in the file and does nothing, until a version has a place for it again. Then set the angle once more under its new name, [[guides/write/edit-station-objects|on the Station page]], run the flow, and save it.

The same warning, without a new version, says *cart-pole changed since swing-up was saved*. The files of the station were edited or built again. Run the flow and look whether the result is still what you expect.

If you close a notification too early, the bell at the top right still has it, with its buttons.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *This station waits for you to start it* | It is a Python or Julia station that you haven't started before. Press **Start station** if you trust it: [[concepts/trust-and-starting-stations\|Trust and starting stations]]. |
| The station doesn't start | The waiting page says why. **Show log** has the details, and **Retry** starts it again. |
| *Open balance on 02-cart-pole-cpp?* | The station calls itself something else than its package does. A C++ station has its name in `main.cpp` and in `station.toml`: make them equal. **Open on this station** works meanwhile. |
| *tank is an unpackaged station* | You are a guest in a shared hub, and the station is a folder there, which only its host can use. [[guides/share/work-in-a-shared-hub\|Work in a shared hub]] says what the host can do. |
| All blocks are red and marked *missing* | You opened the flow without its station. Open it again when the station is there, or choose one with {menu}`Run > Choose a station…`. |

## See also

- **Topics:** [[guides/organise/use-the-station-page|Use the station page]], [[guides/share/pack-a-station|Pack a station]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]], [[concepts/trust-and-starting-stations|Trust and starting stations]]
- **Reference:** [[reference/messages|Messages]]
