# The pictures of the Simplicial guide

`take.sh [<name>...]` takes the scenes beside it into `../docs/shots/`, in a shell that sourced a test copy's `env.sh`
(see `PICTURES.md` of the picture tools). Taken with Simplicial 0.18.0. The block pages have their own pictures, not
made here.

Lines `take.sh` reads in a scene: `# corners <radius>` (a window cut at its border: clear what is outside),
`# chop-bottom <pixels>` (rows where what lies behind shows).

## What the stations need

A scene folder's `shots-setup.sh` starts its station from `$PBD/ex/<id>`: copies of the examples
(`paperboat example copy simplicial/<id> --to "$PBD/ex"`), the C++ ones built with `paperboat module build`;
`water-cpp` is a copy of the station of that name among the picture worker's start files.

The Python scenes (port 51350) need the station started outside the scene, and `SHOTS_OWN_NET=0`, one at a time:

```sh
inhome simplicial run "$PBD/ex/<id>" --port 51350 &     # wait for "simplicial station" in its output
SHOTS_OWN_NET=0 shots/take.sh <names>
inhome simplicial stop 51350
```

`<id>` by scene: the example the scene's address names, except:

- `examples-pendulum`: the packed station of `ctl-05-pendulum`, `pendulum.pst`; its flow is not run before the picture.
- `examples-airfoil`: a copy of `07-airfoil-cfd-python` with `alpha`'s `value` set to 14.0 in `descriptor.toml`, and
  numpy added (`paperboat package add python numpy`).
- `python-julia-api-card`: the water station in Python from the start files.
- `python-julia-api-shapes`: the same, its `station.py` replaced by the code of the page's section *Shapes*.
- `stations-tank`: the station of the page *Write a Python station*, run 120 s, view camera.
- `python-tank-station-flow`: the finished station of the tutorial (`level.psf` lies in the scene's folder).
- `create-a-station-first-run`: a fresh `paperboat new demo --python`, `visible = false` under `[station]` of its `descriptor.toml`.

`interface-window`, `manage-files-tree` and the other scenes of `Furuta Lab` that open its cart-pole need a station
package with a module of today's build image, or the window tries to build one inside the scene and fails. For the run,
put in its place a copy unpacked, built (`paperboat module build`) and packed again (`simplicial pack`).

The pictures of a flow on a board (`run-on-a-board-*`, `behind-the-pins-choice`) are no scenes: they are taken from the
released app with an emulated Uno as the only serial port there is, never with a real board in reach. Their flows are
`pins/blink.psf` (the example `arduino/blink`), `pins/pins.psf` and `bench/` (the example `arduino/motor-rig-station`,
its flow as `speed.psf`), and they need the package `arduino`.

`install-toolkits-window` needs the toolkit `optimization` installed in the copy, and no other toolkit.

The scenes in `ctl/`, `tune-motor` and `tune-tank` copy their flows from the control examples, `$PBD/ex/ctl-…`, and need
the toolkit `control`. All but the pendulum's run on the scratchpad, without a station of their own.

## Scenes

The names are without `simplicial-`. Folders are beside this file; the pages are under `docs/`.

| Scene | Folder | Pages | How |
| --- | --- | --- | --- |
| add-and-wire-blocks-library | `openloop` | guides/write/add-and-wire-blocks.md, reference/interface.md |  |
| add-and-wire-blocks-wire | `wire` | guides/write/add-and-wire-blocks.md |  |
| change-run-settings-dialog | `flows` | guides/run/change-run-settings.md, reference/interface.md |  |
| closed-loop-control-board-plain | `tuned` | index.md, tutorials/index.md |  |
| closed-loop-control-board | `tuned` | tutorials/closed-loop-control.md |  |
| cpp-api-plates | `water` | reference/cpp-api.md |  |
| create-a-station-first-run | `demow` | guides/stations/create-a-station.md | station by hand (below) |
| edit-station-objects-properties | `cartcopy/flows` | guides/write/edit-station-objects.md |  |
| examples-air-hockey | `hockey/flows` | tutorials/index.md |  |
| examples-airfoil | `py/flows` | tutorials/index.md | station by hand (below) |
| examples-cart-pole | `cart/flows` | tutorials/index.md |  |
| examples-cocktail-barista | `py/flows` | tutorials/index.md | station by hand (below) |
| examples-heater-dead-time | `ctl/heater-dead-time` | tutorials/index.md |  |
| examples-low-poly-island | `py/flows` | tutorials/index.md | station by hand (below) |
| examples-motor-position | `ctl/motor-position` | tutorials/index.md |  |
| examples-motor-speed | `ctl/motor-speed` | tutorials/index.md |  |
| examples-pantograph | `panto/flows` | tutorials/index.md |  |
| examples-pendulum | `ctl/pendulum` | tutorials/index.md | station by hand (below) |
| examples-robot | `py/flows` | tutorials/index.md | station by hand (below) |
| examples-rover-lander | `py/flows` | tutorials/index.md | station by hand (below) |
| examples-smart-thermostat | `py/flows` | tutorials/index.md | station by hand (below) |
| examples-synth | `synth/flows` | tutorials/index.md |  |
| examples-tank-level | `ctl/tank-level` | tutorials/index.md |  |
| filling-sequence-result-plain | `bottle` | index.md, tutorials/index.md |  |
| filling-sequence-result | `bottle` | tutorials/filling-sequence.md |  |
| getting-started-window | `motor` | getting-started.md |  |
| group-blocks-open | `subsystem` | guides/write/group-blocks.md |  |
| install-toolkits-window | `motor` | guides/run/install-toolkits.md, reference/interface.md |  |
| interface-block-card | `vars` | reference/interface.md |  |
| interface-window | `Furuta Lab` | reference/interface.md |  |
| make-a-package-dialog | `pkg/Furuta Lab` | guides/share/make-a-package.md, reference/interface.md |  |
| manage-files-tree | `Furuta Lab` | guides/organise/manage-files.md, reference/interface.md |  |
| open-a-flow-on-its-station-not-found | `notfound/Furuta Lab` | guides/organise/open-a-flow-on-its-station.md, reference/interface.md |  |
| open-an-example-banner | `cart/flows` | guides/write/open-an-example.md |  |
| organise-open | `Furuta Lab` | guides/organise/index.md, guides/organise/work-in-a-hub.md |  |
| overview-window | `cart/flows` | index.md |  |
| plot-with-the-scope-cursors | `scope` | guides/see-results/plot-with-the-scope.md |  |
| plot-with-the-scope-xy | `pendulum` | guides/see-results/plot-with-the-scope.md |  |
| python-julia-api-card | `card` | reference/python-julia-api.md | station by hand (below) |
| python-julia-api-shapes | `shapes` | reference/python-julia-api.md | station by hand (below) |
| python-tank-station-flow-plain | `tank` | index.md, tutorials/index.md | station by hand (below) |
| python-tank-station-flow | `tank` | tutorials/python-tank-station.md | station by hand (below) |
| record-and-play-signals-card | `play` | guides/see-results/record-and-play-signals.md |  |
| run-and-replay-controls | `flows` | guides/run/run-and-replay.md, reference/interface.md |  |
| run-running | `long` | guides/run/index.md |  |
| sample-times-and-solvers-colours | `digital` | concepts/sample-times-and-solvers.md |  |
| save-a-subsystem-parameters | `params` | guides/write/save-a-subsystem.md, reference/interface.md |  |
| save-a-subsystem-two-motors | `two-motors` | guides/write/save-a-subsystem.md |  |
| save-results | `flows` | guides/see-results/save-results.md, reference/interface.md |  |
| see-results-board | `panto/flows` | guides/see-results/index.md |  |
| select-and-arrange-bar | `flows` | guides/write/select-and-arrange.md |  |
| select-and-arrange-loop | `arranged` | guides/write/select-and-arrange.md |  |
| stations-tank | `tankw` | guides/stations/index.md, guides/stations/write-a-python-station.md | station by hand (below) |
| trust-and-starting-stations-wait | `trust` | concepts/trust-and-starting-stations.md |  |
| tune-a-pid-measure | `tune-tank` | guides/run/tune-a-pid.md | about 2 min: waits for the third period |
| tune-a-pid-window | `tune-motor` | guides/run/tune-a-pid.md |  |
| use-the-board-arrange | `heater-short` | guides/see-results/use-the-board.md, reference/interface.md |  |
| use-the-board-controls | `controls` | guides/see-results/use-the-board.md |  |
| use-the-board-run | `heater` | guides/see-results/use-the-board.md |  |
| use-the-station-page-page | `Furuta Lab` | guides/organise/use-the-station-page.md, reference/interface.md |  |
| use-variables-card | `varsu` | guides/write/use-variables.md, reference/interface.md |  |
| watch-the-station-3d | `cart/flows` | guides/see-results/watch-the-station.md, reference/interface.md |  |
| write-a-step-flow-running | `step` | guides/write/write-a-step-flow.md |  |
| write-flow | `unfolded` | guides/write/index.md |  |
| share-together | none | guides/share/edit-a-flow-together.md, guides/share/index.md | `shared-hub.mjs` |
| work-in-a-shared-hub-run | none | guides/share/work-in-a-shared-hub.md | `shared-hub.mjs` |
| with-other-apps-from-julix | none | with-other-apps.md | `with-other-apps-from-julix.mjs` |
