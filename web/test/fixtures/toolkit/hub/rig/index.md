# rig

A fixture toolkit: a water rig's pump, tank and valves, for the toolkits' docs generator's test.
Its texts are what a toolkit in a repository of its own has: `pump` a text with sections, `start`
and `valves` reStructuredText, `tank_level` none.

## Water

A flow of `1` is one litre a second.

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Pump](blocks/pump-light.svg) | [[rig/blocks/pump\|Pump]] | Moves water into the tank at the rate you ask for. |
| ![Tank level \| gauge](blocks/tank_level-light.svg) | [[rig/blocks/tank_level\|Tank level \| gauge]] | The level of a \<tank\>, from its \*inflow\* and outflow. |
| ![Valves](blocks/valves-light.svg) | [[rig/blocks/valves\|Valves]] | One output per valve named. |
| ![Start](blocks/start-light.svg) | [[rig/blocks/start\|Start]] | Where a run begins. |

```toctree
[[rig/blocks/index]]
```
