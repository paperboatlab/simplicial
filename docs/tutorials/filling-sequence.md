# Run a filling sequence

A machine fills bottles. It opens a valve for half a second, lets the foam settle, and does so again until the bottle is full. You build its sequence as a step flow, a flow that does one thing after another, and end with a button that fills one bottle for each press. It takes about 25 minutes.

> [!note] Picture: simplicial-filling-sequence-result
> **Shows:** the finished sequence while it fills its second bottle.
> **State:** `bottle.psf` (beside this page) open in the view Commander; started with Ctrl R; **HOLD** on the Board pressed once, then again as soon as the lamp was lit; taken about 2.2 s after the second press, while Pour has the path. The flow fitted into its panel, the pointer outside the Board.
> **Labels:** 1 the button, 2 the block that has the path, 3 the volume, 4 the lamp
> **Place:** here. Also in `tutorials/index.md`, table *Tutorials*, column 3, and in `index.md`, table *Featured examples*, column 3.
> **Crop:** the Flow and Board panels, 16:10.
> **Alt:** A step flow with the block Pour outlined, and a Board with a button, a lamp and a plot that climbs in steps.
> **Caption:** The sequence at the end of this page. A press of the button (1) sends a path through the blocks (2); the volume (3) climbs portion by portion until the lamp (4) lights.

You need only the built-in blocks. If you have never built a flow, begin with [[getting-started|Getting started with Simplicial]].

## Open the valve

Start with a valve that stays open:

1. Choose {menu}`File > New flow`. Click the canvas, press {kbd}`Ctrl A` and {kbd}`Delete` to empty it.
2. Add a **Number**, an **Integrator** and a **Scope** from left to right, and wire them in this order.
3. Double-click the Number and set its `value` to `0.2`. The valve lets 0.2 litres through each second.
4. Choose **Commander** at the top right and press {kbd}`Ctrl R`.

The Integrator adds up what flows. After ten seconds, two litres have gone into a bottle that holds half a litre.

## Make it one step

The valve should open for half a second and close. In a step flow, a *path* goes from block to block, and a block does its work while the path is in it. Signal blocks become such a block when you group them as a *story*.

1. Add a **Start** at the left and a **Stop** at the right.
2. Hold {kbd}`Ctrl` and drag a box round the Number and the Integrator. In the bar above them, open **Group** and choose **Story**.
3. Set `seconds` of the story to `0.5`.
4. Wire `next` of the Start to `in` of the story, and `next` of the story to `in` of the Stop.
5. Press **open** on the story. Click its name at the top left and type `Pour`. Double-click the pill **Out 1** and name it `Volume`. {kbd}`Alt ↑` takes you back.

Run it. The run ends after half a second, with a tenth of a litre in the bottle. The Scope says 0.098, because the output of a story is one clock step, 0.01 s, behind.

## Pour five times

Five portions fill the bottle, and after each one the foam needs half a second.

1. Add a **Repeat** with `times` `5`, a **Wait** with `seconds` `0.5`, and a **Say** with the `text` `The bottle is full`. It doesn't matter where you put them.
2. Wire the path:

| From | To |
| --- | --- |
| Start, `next` | Repeat, `in` |
| Repeat, `loop` | Pour, `in` |
| Pour, `next` | Wait, `in` |
| Wait, `next` | Repeat, `in` |
| Repeat, `done` | Say, `in` |
| Say, `next` | Stop, `in` |

A path goes to one block at a time. So a new wire from `next` takes the place of the one that was there. Press **Arrange** when you are done, and the blocks stand in the order of the path.

![[bottle-counted.psf]]

*The sequence that counts. The path goes round five times, then on to the Say and the Stop.*

Run it, and open the Console with {kbd}`` Ctrl ` ``.

![[bottle-counted.csv]]

*The volume in litres: five portions, with a rest after each.*

Each time the path comes back to Pour, the volume goes on from where it was. That is what **fresh** decides on the story: switch it on, and every portion would start from zero. After five seconds the Console shows *The bottle is full*.

## Stop at the mark

Now the valve gets clogged. Open Pour, set the Number to `0.15` and run again. The Console still says *The bottle is full*, with only 0.37 litres in it. The machine has to look instead of counting:

1. Click the Repeat and press {kbd}`Delete`.
2. Add a **Compare**. Double-click it, set `form` to **step** and `op` to **>=**. It asks a question, and the path leaves by `yes` or by `no`.
3. Add a **Number** with the value `0.49`. This is the mark, a little below half a litre.
4. Wire them:

| From | To | Why |
| --- | --- | --- |
| Start, `next` | Pour, `in` | A new bottle is empty: pour first |
| Wait, `next` | Compare, `in` | Then look |
| Pour, `Volume` | Compare, `a` | What is in the bottle |
| Number | Compare, `b` | The mark |
| Compare, `no` | Pour, `in` | Below the mark: another portion |
| Compare, `yes` | Say, `in` | At the mark: done |

Press **Arrange** and run it.

![[bottle-mark.csv]]

*The volume in litres with the clogged valve: after five portions, and poured up to the mark.*

The machine pours seven portions this time, and the bottle holds 0.52 litres.

## Fill a bottle at the press of a button

So far, one run fills one bottle. A real machine waits for the next one:

1. Delete the Start and the Stop. Add a **When**, which starts a path each time its input rises above 0, and wire its `next` to `in` of Pour. Set its `running` to **restart**: a press in the middle of a bottle then begins a new one.
2. Add a **Switch**. Set its `mode` to **momentary** and switch `initial` off, and it works like a push button. Wire it to `cond` of the When.
3. Drag a second wire from the Switch over Pour. A dashed **+** appears at its left edge: drop the wire there, and Pour has an input **In 1**.
4. Press **open** on Pour, and wire **In 1** to `reset` of the Integrator, its lower input. A press then sets the volume back to 0 for the new bottle.
5. Go back, add a **Lamp** with `threshold` `0.49` and `label` `Full`, and wire `Volume` to it.
6. Choose {menu}`Run > Run settings…` and set **Length** to `0`. The run goes on until you stop it.

![[bottle.psf]]

*The finished sequence. The blocks have names here that say what they do.*

Press {kbd}`Ctrl R`, and then **HOLD** on the Board. A flow with a button runs in real time, so you can follow the path: the block that has it gets an outline and the word *running*. The volume climbs portion by portion, and after about seven seconds the lamp lights. Press the button again for the next bottle, and {kbd}`Esc` when you have enough.

Save the flow with {kbd}`Ctrl S`.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[guides/write/group-blocks|Group blocks]], [[guides/see-results/use-the-board|Arrange the Board]] (to put the button, the lamp and the plot where you want them)
- **Blocks:** [[reference/blocks/step/repeat|Repeat]], [[reference/blocks/step/wait|Wait]], [[reference/blocks/base/compare|Compare]], [[reference/blocks/step/when|When]], [[reference/blocks/board/switch|Switch]], [[reference/blocks/continuous/integrator|Integrator]]
- **Tutorials:** [[tutorials/closed-loop-control|Tune a motor controller]], [[tutorials/python-tank-station|Make a tank station in Python]]
