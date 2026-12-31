# C++ API

A station in C++ includes one header, `<paperboat/sdk.hpp>`. Everything on this page is in it, in the namespace `paperboat`. To make a station from the first line to the run, follow [[guides/stations/write-a-cpp-station|Write a station in C++]].

Your blocks and objects derive from one of these classes:

| Class | What it is for | What you have to write |
| --- | --- | --- |
| [[#NumericBlock]] | A block whose ports all carry numbers | `step_into` |
| [[#Block]] | A block with vectors, tables or text at its ports | `step` |
| [[#Generator]] | A source that follows a formula of the time | `value` |
| [[#Step]] | A step of a step flow | `tick` |
| [[#Timed]] | A step that does its work over some seconds | `advance` |
| [[#StationObject]] | An object that the Station page draws | `read`, `step`, `entities` |
| [[#NumericModel]] | An object with equations | `derivatives_into`, `outputs_into`, `entities` |
| [[#DomainState]] | Something that all blocks of the station share | nothing |

The examples belong to one station called `water`. Three of its types, the float switch, the water meter and the two tanks, are also on the page [[reference/python-julia-api|Python and Julia API]], so you can compare the languages.

## The program

`main.cpp` registers the blocks and objects, reads the descriptor and starts the station:

```cpp
#include <paperboat/sdk.hpp>

#include "domain/blocks.hpp"

int main(int argc, char** argv) {
  static const paperboat::Registry registry = [] {
    paperboat::Registry r = paperboat::builtins();
    domain::add_blocks(r);
    return r;
  }();
  static const paperboat::Catalog catalog =
      paperboat::load_descriptor_file(PAPERBOAT_DESCRIPTOR, registry);
  return paperboat::main({
      .engine = "water",
      .catalog = &catalog,
      .state = [] { return std::make_unique<domain::Gate>(); },
      .view = {{"mode", "3d"},
               {"camera", {{"eye", {2.5, 2.2, 6.5}}, {"target", {2.5, 0.4, 0}}}}},
      .run = {.dt = 0.1, .duration = 120.0},
  }, argc, argv, 51312);
}
```

| Function | What it does |
| --- | --- |
| `builtins()` | Returns a `Registry` with the blocks that come with Simplicial. |
| `Registry::add(type)` | Adds a type: what [[#define_block and define_object\|define_block or define_object]] returns. A name that is there already throws `std::invalid_argument`. |
| `load_descriptor_file(path, registry)` | Reads `descriptor.toml` and returns a `Catalog`, which holds what the station offers. A mistake in the file throws a `DescriptorError`. `PAPERBOAT_DESCRIPTOR` is the path of the file. |
| `load_descriptor(text, registry)` | Does the same with the text of a descriptor. |
| `define_blocks(registry, domain, text)` | Adds [[reference/station-files#blocks-of-your-own-from-a-toolkit-blocks\|blocks written in TOML]], as `descriptor.toml` can hold them. |
| `main(station, argc, argv, port)` | Runs the station at this port of your computer, until it is stopped. |

The registry and the catalog are `static`, because they have to live as long as the station.

`paperboat run water` compiles the station and starts it, and `paperboat run water --run` runs its starting flow once. [[reference/commands#run-and-open|Commands]] has the options.

### Station

The first argument of `main` describes the station:

| Field | Default | What it holds |
| --- | --- | --- |
| `engine` | must be there | The name of the station. |
| `catalog` | must be there | The address of the catalog. |
| `state` | none | A function that makes the [[#DomainState]] of a run. |
| `view` | the camera at 2, 4, 8 | How the Station page looks at the scene. [[reference/station-files#the-camera-view\|The camera]] lists the entries. `mode` has to be among them. |
| `run` | see below | The station's own [[reference/run-settings\|run settings]]. |
| `executor` | none | A function that runs a flow in a way of its own. See [[#Executor]]. |

### RunSettings

| Field | Default | What it says |
| --- | --- | --- |
| `mode` | `Mode::Clock` | With `paperboat::RunSettings::Mode::Once` the flow is computed a single time, without a clock. |
| `dt` | 0.01 | The clock step in seconds. |
| `duration` | 10 | The length of a run in seconds. 0 stands for **∞**: a run goes on until somebody stops it. |
| `emit_every` | 4 | How many clock steps go by before the window gets the next picture of the scene and the next signals. |
| `speed` | 0 | 1 is real time, 0 as fast as possible. |
| `solver` | `"rk4"` | The [[reference/run-settings#solver\|solver]]. |
| `solver_options` | those of the solver | Its [[#Solvers\|options]]. |
| `refine`, `output_step` | 1, 0 | Which points a plot gets, as under [[reference/run-settings\|Run settings]]. |

## Definitions

### define_block and define_object

A type gets its name, ports and params when you register it:

```cpp
paperboat::define_block<Class>(domain, BlockDef{...})
paperboat::define_object<Class>(domain, ObjectDef{...})
```

`domain` is the name under `domain` in `descriptor.toml`. The class is made for each run with a constructor that takes the params, `Class(const paperboat::Values& params)`, or none. The function `add_blocks` of the station collects them:

```cpp
inline void add_blocks(paperboat::Registry& r) {
  r.add(paperboat::define_block<FloatSwitch>("water", {
      .type = "float_switch",
      .label = "Float switch",
      .inputs = {{"level", "signal", "m"}},
      .outputs = {{"pump"}},
      .params = {{.id = "low", .default_value = 0.3, .unit = "m"},
                 {.id = "high", .default_value = 0.5, .unit = "m"}},
      .description = "Turns a pump on below one level and off above another",
  }));
  r.add(paperboat::define_block<Previous>("water", {
      .type = "previous",
      .label = "Previous",
      .inputs = {{"u"}},
      .outputs = {{"y"}},
      .params = {{.id = "start"}},
      .feedthrough = false,
  }));
  r.add(paperboat::define_block<Sensor>("water", {
      .type = "sensor",
      .label = "Sensor",
      .inputs = {{"level", "signal", "m"}},
      .outputs = {{"reading", "signal", "m"}},
      .params = {{.id = "tau", .default_value = 2.0, .unit = "s"}},
      .feedthrough = false,
  }));
  r.add(paperboat::define_block<Highest>("water", {
      .type = "highest",
      .label = "Highest",
      .inputs = {paperboat::vector_port("levels")},
      .outputs = {{"level", "signal", "m"}, {"where", "text"}},
  }));
  r.add(paperboat::define_block<Gauge>("water", gauge_def()));
  r.add(paperboat::define_block<Rain>("water", paperboat::generator_def("rain", "Rain", {
      {.id = "peak", .default_value = 0.02, .unit = "m³/s"},
      {.id = "period", .default_value = 30.0, .unit = "s"},
  })));
  r.add(paperboat::define_block<Fill>("water", {
      .type = "fill",
      .label = "Fill",
      .inputs = {{"in", "step"}, {"level", "signal", "m"}},
      .outputs = {{"full", "step"}, {"pump"}},
      .params = {{.id = "target", .default_value = 0.4, .unit = "m"}},
  }));
  r.add(paperboat::define_block<Lift>("water", paperboat::timed_def("lift", "Lift the gate", {
      {.id = "to", .default_value = 0.5, .unit = "m"},
  })));
  r.add(paperboat::define_object<Meter>("water", {
      .type = "meter",
      .label = "Water meter",
      .block = paperboat::BlockDef{
          .type = "meter",
          .label = "Water meter",
          .inputs = {{"flow", "signal", "m³/s"}},
          .outputs = {{"total", "signal", "m³"}},
      },
  }));
  r.add(paperboat::define_object<TwoTanks>("water", {
      .type = "two_tanks",
      .label = "Two tanks",
      .props = {{.id = "area", .default_value = 0.5, .unit = "m²"},
                {.id = "outlet", .default_value = 0.01, .unit = "m²"}},
      .block = paperboat::BlockDef{
          .type = "two_tanks",
          .label = "Two tanks",
          .inputs = {{"inflow", "signal", "m³/s"}},
          .outputs = {{"upper", "signal", "m"}, {"lower", "signal", "m"}},
      },
  }));
  r.add(paperboat::define_object<Bucket>("water", {
      .type = "bucket",
      .label = "Tipping bucket",
      .props = {{.id = "volume", .default_value = 0.05, .unit = "m³"}},
      .block = paperboat::BlockDef{
          .type = "bucket",
          .label = "Tipping bucket",
          .inputs = {{"inflow", "signal", "m³/s"}},
          .outputs = {{"water", "signal", "m³"}, {"tips"}},
      },
  }));
}
```

### BlockDef

The compiler wants the fields in this order. Leave out those that you don't need.

| Field | Default | What it says |
| --- | --- | --- |
| `type` | must be there | The name in `descriptor.toml` and in flow files. |
| `label` | must be there | The name that people see. |
| `kind` | `Kind::Function` | What stands at the top right of the card: `Function`, `Source`, `Probe` or `Monitor`. A `Monitor` has an instrument on the Board. It shows the `value` that a [[#Block]] returns, with the unit of an output `value` if the definition has one. Without a `value` it shows what comes in at the input `in`, or at the first input when none has that name. |
| `inputs`, `outputs` | none | The ports, each a [[#PortDef]]. |
| `params` | none | The params, each a [[#ParamDef]]. |
| `instrument` | empty | A monitor's instrument: `"graph"`, `"display"`, or [[technical/toolkit-plugins#an-instrument-of-its-own\|one that your toolkit brings]]. |
| `whole_vector`, `sample_per_input` | false | For a monitor: a vector is one sample; each input is a signal of its own. |
| `ports_from`, `inputs_from`, `outputs_from` | empty | The `id` of a param that makes the ports: signs such as `"+-"` or names for inputs, a formula whose names are the inputs, or names for outputs. |
| `elementwise` | false | The block takes vectors as well: every element gets an instance of its own. |
| `feedthrough` | true | False when an output doesn't depend on what the inputs have at the same moment. |
| `description` | empty | The line that the block library shows. |
| `view` | a card | [[#The look of a block]]. |
| `cacheable` | from the class | In a run without a clock: whether the last result is used again while the inputs and params stay the same. |
| `flows` | all | `{"signal"}` or `{"step"}`: the kinds of flow in which it works. A `Step` has `{"step"}` on its own. |
| `interactive` | false | True for a block that somebody works during the run. The run then goes in real time. |
| `sample_time` | from the class | `"continuous"` for a formula of the time, computed in every step of the solver. `"constant"` for an output that never changes during a run. |

### PortDef

A port is written `{"flow", "signal", "m³/s"}`, with its name, type and unit. `{"pump"}` alone is a signal without a unit.

| Field | Default | What it says |
| --- | --- | --- |
| `id` | must be there | Its name. |
| `type` | `"signal"` | What it carries: `"signal"`, `"vector"`, `"numbers"`, `"points"`, `"text"`, `"any"`, `"step"`, or the kind of a [[#Values\|handle]] such as `"image"`. |
| `unit` | none | A wire between two ports with units needs the same unit at both ends. |
| `dimension` | any | How many elements a vector has, or coordinates a point. |
| `components` | none | Their names and units, each `{"left", "rad/s"}`. |
| `broadcast` | false | A signal that takes a vector as well. |
| `matrix` | false | A signal that carries a matrix. |
| `if_param` | none | The id of a boolean param. The block has the port only while that param is on. |
| `pin` | none | For a port of a station object's block that is a pin of its board, what the pin does: `"pwm_out"` or `"digital_out"` for an input, `"analog_in"`, `"digital_in"` or `"pullup_in"` for an output. The `id` is the pin, such as `D9`. [[reference/python-julia-api#objects\|Objects]] says which values go over it. |

Four functions write the longer ones:

```cpp
paperboat::vector_port("speeds", {{"left", "rad/s"}, {"right", "rad/s"}})
paperboat::toolkit::numbers_port("levels", "m")
paperboat::toolkit::points_port("outline", {{"x", "m"}, {"y", "m"}})
paperboat::toolkit::matrix_port("gain")
```

### ParamDef

| Field | Default | What it says |
| --- | --- | --- |
| `id` | must be there | Its name. |
| `default_value` | 0 | The value it starts with, for a number or a boolean. |
| `type` | `"number"` | `"number"`, `"boolean"`, `"text"`, `"enum"`, `"key"`, `"file"`, `"matrix"` or `"variable"`. |
| `default_text` | empty | The value it starts with, for all other types. |
| `options` | none | The choices of an enum. |
| `unit` | none | The unit of a number. |
| `if_param` | none | The id of a boolean param. The window shows this param only while that one is on. It keeps its value when it isn't shown. |

A number, and a boolean as 1 or 0, arrives in the constructor under its name in `params`. All other types arrive in a second argument, `const paperboat::Config& text`, when the constructor takes one: `text.at("mode")` reads such a param. A `"file"` arrives with its whole path. A `"matrix"` arrives as text such as `1 0; 0 1`, and `paperboat::toolkit::parse_matrix_rows(text)` makes a table of it.

### A block in several forms

One block can have several forms with ports of their own. [[reference/blocks/base/if|If]] has one for a signal flow and one for a step flow, and [[reference/blocks/base/constant|Constant]] has one for each type of value. This gauge gives a level as a percentage, or in words:

```cpp
struct Gauge final : paperboat::Block {
  static constexpr bool values_ports = true;

  Gauge(const paperboat::Values& params, const paperboat::Config& text)
      : words(text.at("form") == "words"),
        limit(paperboat::get_or(params, words ? "low" : "full")) {}

  paperboat::Values step(const paperboat::Context&, const paperboat::Values& in) override {
    const double level = paperboat::get_or(in, "level");
    if (words) return {{"reading", level < limit ? "low" : "fine"}};
    return {{"reading", 100 * level / limit}};
  }

  bool words;
  double limit;
};
```

`paperboat::toolkit::magic_def(type, label, forms, params = {})` writes the definition. It adds an enum param `form` with the names of the forms, and the first is the one that a new block has:

```cpp
inline paperboat::BlockDef gauge_def() {
  return paperboat::toolkit::magic_def("gauge", "Gauge", {
      {.name = "percent",
       .inputs = {{"level", "signal", "m"}},
       .outputs = {{"reading", "signal", "%"}},
       .params = {{.id = "full", .default_value = 0.6, .unit = "m"}}},
      {.name = "words",
       .inputs = {{"level", "signal", "m"}},
       .outputs = {{"reading", "text"}},
       .params = {{.id = "low", .default_value = 0.1, .unit = "m"}}},
  });
}
```

| Field of a form | Default | What it says |
| --- | --- | --- |
| `name` | must be there | The choice in the list `form`. The constructor reads it with `text.at("form")`. |
| `inputs`, `outputs` | none | The ports in this form. |
| `params` | none | Params that the block has only in this form. They come after its other ones. |
| `view` | that of the block | What looks different in this form. |

### ObjectDef

| Field | Default | What it says |
| --- | --- | --- |
| `type`, `label` | must be there | As for a block. |
| `role` | `"body"` | `"joint"` for an object that connects others. |
| `props` | none | Its properties, each a [[#ParamDef]]. All of them, texts too, arrive in the one argument of the constructor. |
| `links` | none | The places for the objects that it connects, such as `{"a", "b"}`. |
| `block` | none | The [[#BlockDef]] of the block that stands for it in a flow. |
| `description` | empty | What it is. |

### The look of a block

Without a `view`, a block is a card with all its params. `view` makes a small plate of it, like those of the built-in blocks:

```cpp
      .view = {.compact = true,
               .glyph = "≥1",
               .value = "{low}…{high}"},
```

| Field | What it says |
| --- | --- |
| `compact` | `true` draws the plate |
| `glyph` | What stands on the plate: up to about three characters |
| `value` | What stands beside the name under the plate. A name in braces shows that param |
| `icon` | A drawing in place of the glyph, as JSON |
| `shows` | The id of a param. The plate draws the value of this param in place of the glyph or the icon, as that of a [[reference/blocks/base/constant\|Constant]] does |

An `icon` is a drawing in a square from 0 to 100, with 0 at the top left. This one stands in the `block` of the two tanks, and is a tank with a wave in it:

```cpp
      .view = {.compact = true, .icon = {{"g", {
          {{"t", "poly"}, {"p", {{20, 15}, {20, 85}, {80, 85}, {80, 15}}}},
          {{"t", "line"}, {"p", {{25, 45}, {40, 35}, {60, 55}, {75, 45}}}, {"weight", "thin"}},
      }}}},
```

![Two square plates: the left one shows the sign ≥1 and says Float switch 0.3…0.5 below, the right one shows the outline of a tank with a wave in it and says Two tanks](../shots/simplicial-cpp-api-plates-light.webp)

*The two blocks in a flow: the `glyph` (1) and the `value` (2) of the float switch, and the `icon` (3) of the tanks.*

| Entry of the icon | What it says |
| --- | --- |
| `w`, `h` | How many plates wide and high it is: 1 or 2. Left out, 1 |
| `wide_if` | The id of a boolean param. The plate is 2 wide while that param is on, as room for the ports it adds |
| `g` | The shapes, drawn one over the other |
| `ports` | Where ports with a [[reference/station-files#ports-for-physical-connections-connectors\|physical connection]] sit |

Each shape has a kind `t` and these entries. Coordinates are multiples of 5.

| `t` | Its entries |
| --- | --- |
| `line`, `poly` | `p`, a list of points. A `poly` is closed |
| `rect` | `x`, `y`, `w`, `h`, and `corner`: `"0"`, `"sm"` or `"md"` |
| `ellipse` | `x`, `y`, `w`, `h` of the box around it |
| `arc` | The same, and the angles `a0` and `a1` in degrees |
| `text` | `x`, `y`, the text `s`, `font` `"sans"` or `"mono"`, and `size` 12, 12.5, 13, 15 or 30. A name in braces shows that param, and `{live}` the latest value of the block in a run |

| For every shape | What it says |
| --- | --- |
| `stroke` | The colour of the line: `ink`, `muted`, `signal`, or a physical domain: `electrical`, `translational`, `rotational`, `thermal`, `fluid`, `magnetic` |
| `weight`, `dash` | `thin`, `normal` or `wire`; `solid`, `axis`, `dash`, `dot` or `dashdot` |
| `fill` | `none`, `ink`, `raised`, `sunken`, `signal`, `screen` or a physical domain |
| `when` | `on` or `off`: the shape is only there while the latest value of the block is on, or off |

## Blocks

### NumericBlock

A block whose ports all carry numbers. This float switch turns a pump on when the water stands below `low`, and off when it stands above `high`:

```cpp
struct FloatSwitch final : paperboat::NumericBlock {
  explicit FloatSwitch(const paperboat::Values& params)
      : low(paperboat::get_or(params, "low")), high(paperboat::get_or(params, "high")) {}

  void step_into(const paperboat::Context&, paperboat::Ports ports) override {
    if (ports.in[0] < low) on = true;
    else if (ports.in[0] > high) on = false;
    ports.out[0] = on;
  }

  bool set_param(std::string_view id, double value) override {
    if (id == "low") low = value;
    else if (id == "high") high = value;
    else return false;
    return true;
  }

  double low, high;
  bool on = false;
};
```

| Function | What it does |
| --- | --- |
| `step_into(ctx, ports)` | Is called once in every clock step. `ports.in[0]` is the first input and `ports.out[0]` the first output, in the order of the definition. An input without a wire is 0, and `ports.wired(0)` says whether it has one. |
| `set_param(id, value)` | Takes a new value of a param during the run and returns true, when somebody moves a [[guides/write/use-variables\|tunable variable]]. Left out, the change counts from the next run. |
| `stateless()` | Returns true for a block whose outputs follow from its inputs and the time alone. Such a block is also computed between the clock steps, where the solver needs it, and is made anew when a param changes during the run. Left out, its outputs stay as they are until the next clock step. |
| `outputs_into(out)` | Writes the outputs of a block without feedthrough. See below. |
| `entities()` | Returns the [[#Shapes\|shapes]] that the block draws on the Station page. |

**Without feedthrough.** With `.feedthrough = false`, Simplicial takes the outputs with `outputs_into` at the beginning of a clock step, and passes the inputs to `step_into` at the end. A loop of wires can go through such a block. This one gives the value of the step before:

```cpp
struct Previous final : paperboat::NumericBlock {
  explicit Previous(const paperboat::Values& params)
      : value(paperboat::get_or(params, "start")) {}

  void outputs_into(std::span<double> out) const override { out[0] = value; }

  void step_into(const paperboat::Context&, paperboat::Ports ports) override {
    value = ports.in[0];
  }

  double value;
};
```

**With equations.** A block can also have a state that the solver of the run integrates. This sensor follows the level with a delay of `tau` seconds:

```cpp
struct Sensor final : paperboat::NumericBlock {
  explicit Sensor(const paperboat::Values& params) : tau(paperboat::get_or(params, "tau")) {}

  std::size_t states() const override { return 1; }
  std::vector<double> state() const override { return {x}; }
  void set_state(const std::vector<double>& now) override { x = now[0]; }
  void integrated() override { by_the_run = true; }

  void derivatives_into(const paperboat::Context&, std::span<const double> in,
                        std::span<double> dx) const override {
    dx[0] = (in[0] - x) / tau;
  }

  void outputs_into(std::span<double> out) const override { out[0] = x; }

  void step_into(const paperboat::Context& ctx, paperboat::Ports ports) override {
    if (!by_the_run) x += ctx.dt * (ports.in[0] - x) / tau;
  }

  double tau, x = 0.0;
  bool by_the_run = false;
};
```

| Function | What it does |
| --- | --- |
| `states()` | Says how many numbers the state has. |
| `state()`, `set_state(x)` | Give the state away and take it back. |
| `derivatives_into(ctx, in, dx)` | Writes how fast each number of the state changes. |
| `integrated()` | Is called once, before the first step, when the solver takes over the state. When it isn't called, as in a run without a clock, `step_into` has to move the state on its own. |

These functions help the solver and the analyses of a toolkit. Most blocks leave them out.

| Function | What it does |
| --- | --- |
| `outputs_for_into(ctx, ports)` | Writes what `step_into` would give, changes nothing, and returns true. It lets a block with a memory stand in an [[concepts/sample-times-and-solvers#jumps-and-loops\|algebraic loop]]. |
| `zero_crossing_count()`, `zero_crossings_into(ctx, in, g)` | Write numbers whose change of sign marks a corner or a jump of the output. The solver ends a step there. |
| `next_breakpoint(t)` | Returns the next time at which the output jumps on its own. |
| `feedthrough()` | Returns false for an instance without feedthrough, when others of the same type have it. |
| `feedthrough_from()` | Returns the ids of the only inputs that the outputs of the same moment depend on, such as a reset. A loop can then go through the others. It needs `outputs_for_into`. |
| `linearize(in)` | Returns the block as a linear model at these inputs, for the analyses of [[reference/blocks/index\|control]]. |
| `seed()` | Returns the seed of a random block, so that a results file can keep it. |

### Block

A block with vectors, tables or text at its ports. Its values come and go by name, as [[#Values]]. This one finds the highest of several levels:

```cpp
struct Highest final : paperboat::Block {
  static constexpr bool values_ports = true;

  paperboat::Values step(const paperboat::Context&, const paperboat::Values& in) override {
    const paperboat::Vector* levels = paperboat::get_vector(in, "levels");
    if (!levels || levels->empty()) return {{"level", 0.0}, {"where", "nowhere"}};
    const auto top = std::ranges::max_element(*levels);
    const auto place = std::to_string(top - levels->begin() + 1);
    return {{"level", *top}, {"where", "tank " + place}};
  }
};
```

`step(ctx, in)` returns a value for each output. An input without a wire isn't in `in`. The line with `values_ports` says that the block needs values other than numbers. Without it, the compiler tells you to take a `NumericBlock`, which is faster.

The other functions are those of `NumericBlock` with values in place of arrays: `outputs()`, `outputs_for(ctx, in)`, `derivatives(ctx, in)` and `zero_crossings(ctx, in)`.

To turn a `Block` whose ports carry numbers into a `NumericBlock`:

1. Derive from `paperboat::NumericBlock`, and rename `step` to `step_into`.
2. Read `ports.in[0]` in place of `get_or(in, "u")`, and `ports.wired(0)` in place of `in.contains("u")`. The number is the place of the input in the definition.
3. Write `ports.out[0]` in place of returning a value. Do the same in the other functions.

### Generator

A source that follows a formula of the time. You write the formula, and the class does the rest. This rain comes in showers:

```cpp
struct Rain final : paperboat::Generator {
  explicit Rain(const paperboat::Values& params)
      : peak(paperboat::get_or(params, "peak")), period(paperboat::get_or(params, "period")) {}

  double value(double t) const override {
    return peak * std::max(0.0, std::sin(2 * std::numbers::pi * t / period));
  }

  double peak, period;
};
```

`value(t)` returns the output at the time `t`. `generator_def(type, label, params, output = "y")` makes the definition. It gives the block an input `t` too: with a wire there, the formula follows that signal in place of the time.

## Steps of a step flow

### Step

In a [[guides/write/write-a-step-flow|step flow]], a path goes from step to step. This step runs a pump until a tank is full:

```cpp
struct Fill final : paperboat::Step {
  explicit Fill(const paperboat::Values& params)
      : target(paperboat::get_or(params, "target")) {}

  void enter(const paperboat::Context&, const paperboat::Values&) override { pump = 1.0; }

  std::string tick(const paperboat::Context&, const paperboat::Values& in) override {
    if (paperboat::get_or(in, "level") < target) return "";
    pump = 0.0;
    return "full";
  }

  paperboat::Values outputs() const override { return {{"pump", pump}}; }

  double target, pump = 0.0;
};
```

| Function | What it does |
| --- | --- |
| `enter(ctx, in)` | Is called when a path arrives. |
| `tick(ctx, in)` | Is called in every clock step, from the one in which the path arrived. It returns the name of the step output by which the path leaves, or `""` to stay. |
| `outputs()` | Returns the values of the other outputs. It is called after each `tick`. |
| `ends_run()` | Returns true to end the run when a path arrives, as [[reference/blocks/step/stop\|Stop]] does. |
| `shared()` | Returns true to let several paths in at once, as [[reference/blocks/step/join\|Join]] does. Otherwise a path waits until the one before has left. |
| `may_start()` | For a step without a step input, which starts paths as [[reference/blocks/step/start\|Start]] does: returns true as long as it can still start one. The run ends when no path is running and no step can start one. |
| `restarts()` | For such a step: returns true to begin the path anew when it starts one while the last is still running. |

### Timed

A step that does its work evenly over some seconds. You say what the work is at any point between 0 and 1. This one lifts a gate that belongs to the [[#DomainState|shared state]] of the station:

```cpp
struct Lift final : paperboat::Timed {
  explicit Lift(const paperboat::Values& params)
      : Timed(paperboat::get_or(params, "seconds")), to(paperboat::get_or(params, "to")) {}

  void begin(const paperboat::Context& ctx, const paperboat::Values&) override {
    from = gate(ctx).height;
  }

  void advance(const paperboat::Context& ctx, double, double progress) override {
    gate(ctx).height = from + (to - from) * progress;
  }

  static Gate& gate(const paperboat::Context& ctx) { return static_cast<Gate&>(*ctx.state); }

  double to, from = 0.0;
};
```

`begin(ctx, in)` is called when a path arrives, and `advance(ctx, from, to)` in every clock step, with how much of the work was done before and is done now.

`timed_def(type, label, params)` makes the definition. The step gets a param `seconds`, an output `progress` from 0 to 1, and an input `curve`. A wire from `progress` through a block such as [[reference/blocks/signal/ease|Ease]] back to `curve` makes the movement start and stop gently.

## Objects

### StationObject

A thing of the station with a state of its own. The block of its definition stands for it in the flow. Without that block the object runs all the same, and its inputs read 0. This water meter adds up what flows through it:

```cpp
struct Meter final : paperboat::StationObject {
  paperboat::Values read() const override { return {{"total", total}}; }

  void step(const paperboat::Context& ctx, const paperboat::Values& in) override {
    total += paperboat::get_or(in, "flow") * ctx.dt;
  }

  std::vector<paperboat::Entity> entities(const std::string& id, double z) const override {
    const double turn = 2 * std::numbers::pi * total;
    const double x = 1.5 + 0.2 * std::sin(turn), y = 0.5 + 0.2 * std::cos(turn);
    return {paperboat::scene::sphere(id + "/dial", {1.5, 0.5, z}, 0.2),
            paperboat::scene::line(id + "/hand", {1.5, 0.5, z + 0.2}, {x, y, z + 0.2})};
  }

  double total = 0.0;
};
```

| Function | What it does |
| --- | --- |
| `read()` | Returns the outputs of its block, at the beginning of a clock step. |
| `step(ctx, in)` | Gets the inputs of its block at the end of a clock step, and moves the object on by `ctx.dt`. |
| `entities(id, z)` | Returns the [[#Shapes\|shapes]] to draw. `id` is the name of the object, and `z` a depth of its own, so that objects don't stand inside each other. |
| `link(place, other)` | Gets, before the run, the object that is linked to this one. `place` is one of the names under `links`. |

### NumericModel

An object whose state follows from differential equations. You write how fast the state changes, and the solver of the run does the rest. These are two tanks, of which the upper one runs out into the lower one:

```cpp
struct TwoTanks final : paperboat::NumericModel {
  explicit TwoTanks(const paperboat::Values& props)
      : NumericModel({0.0, 0.0}),
        area(paperboat::get_or(props, "area")),
        outlet(paperboat::get_or(props, "outlet")) {}

  void derivatives_into(double, std::span<const double> x, std::span<const double> u,
                        std::span<double> dx) const override {
    const double between = outlet * std::sqrt(2 * 9.81 * std::max(x[0], 0.0));
    const double out = outlet * std::sqrt(2 * 9.81 * std::max(x[1], 0.0));
    dx[0] = (u[0] - between) / area;
    dx[1] = (between - out) / area;
  }

  void outputs_into(double, std::span<const double> x, std::span<const double>,
                    std::span<double> y) const override {
    y[0] = x[0];
    y[1] = x[1];
  }

  std::vector<paperboat::Entity> entities(const std::string& id, double z) const override {
    using paperboat::scene::box;
    const double side = std::sqrt(area);
    const double upper = std::max(x()[0], 0.001), lower = std::max(x()[1], 0.001);
    return {box(id + "/upper", {0, 1.2 + upper / 2, z}, {side, upper, side}, "#0ea5e9"),
            box(id + "/lower", {0, lower / 2, z}, {side, lower, side}, "#0ea5e9")};
  }

  double area, outlet;
};
```

| Function | What it does |
| --- | --- |
| `NumericModel(initial)`, `NumericModel(initial, "discrete")` | The constructor takes the state at the beginning. The solver of the run integrates the object. With `"discrete"` it works in steps: once each clock step, `derivatives_into` gives the next state. |
| `derivatives_into(t, x, u, dx)` | Writes the rate of change of each number of the state `x`. `u` are the inputs of its block. |
| `outputs_into(t, x, u, y)` | Writes the outputs of its block. `u` is 0 there, unless `feedthrough()` returns true. |
| `feedthrough()` | Returns true when an output depends on the inputs of the same moment. Left out, it doesn't. |
| `x()` | Returns the state now, for `entities`. |
| `states()` | Returns a name and a unit for each number of the state. |
| `linear()` | Returns the matrices of a linear model, for the analyses of a toolkit. |

**Events.** Some things happen at a moment that the equations decide, not the clock. This bucket tips over when it is full, as in a rain gauge, and counts how often:

```cpp
struct Bucket final : paperboat::NumericModel {
  explicit Bucket(const paperboat::Values& props)
      : NumericModel({0.0}), volume(paperboat::get_or(props, "volume")) {
    discrete() = {0.0};
  }

  void derivatives_into(double, std::span<const double>, std::span<const double> u,
                        std::span<double> dx) const override {
    dx[0] = u[0];
  }

  void outputs_into(double, std::span<const double> x, std::span<const double>,
                    std::span<double> y) const override {
    y[0] = x[0];
    y[1] = d()[0];
  }

  std::size_t event_count() const override { return 1; }

  void events_into(double, std::span<const double> x, std::span<const double>,
                   std::span<double> g) const override {
    g[0] = x[0] - volume;
  }

  void take_event(std::size_t, double, std::span<double> x, std::span<const double>) override {
    x[0] = 0.0;
    discrete()[0] += 1.0;
  }

  std::vector<paperboat::Entity> entities(const std::string& id, double z) const override {
    const double side = 0.5, level = std::max(x()[0] / (side * side), 0.001);
    return {paperboat::scene::box(id + "/water", {3, level / 2, z}, {side, level, side},
                                  "#0ea5e9")};
  }

  double volume;
};
```

| Function | What it does |
| --- | --- |
| `event_count()` | Says how many kinds of events there are. |
| `events_into(t, x, u, g)` | Writes one number for each kind. The event happens when the number changes its sign, and the solver ends a step at that moment. |
| `take_event(which, t, x, u)` | Changes the state as the event wants it. |
| `discrete()`, `d()` | Numbers that change in events alone, such as a count. Set them in the constructor and in `take_event`, and read them with `d()`. |

### DomainState

What all blocks of the station share, such as a machine that several blocks move. A run makes one with the function under `state` in [[#Station]], and every block reaches it as `ctx.state`. This is the gate that `Lift` moves:

```cpp
struct Gate final : paperboat::DomainState {
  std::vector<paperboat::Entity> entities() const override {
    return {paperboat::scene::box("gate", {4, 0.5 + height, 0}, {0.1, 1, 1}, "#64748b")};
  }

  std::optional<std::string> summary() const override {
    return "the gate is open by " + std::to_string(height) + " m";
  }

  double height = 0.0;
};
```

| Function | What it does |
| --- | --- |
| `entities()` | Returns the [[#Shapes\|shapes]] to draw. |
| `patch()` | Returns those that have changed. Left out, all of them are sent. |
| `step(ctx)` | Moves the state on, after all blocks of a clock step. Text that it returns ends the run and goes to the Console. |
| `summary()` | Returns a line for the Console at the end of a run. |

### Shapes

`entities` returns a list of `Entity`. The functions in `paperboat::scene` make them. x points to the right, y up and z towards you, and a colour is a text such as `"#0ea5e9"`.

| Function | What it draws |
| --- | --- |
| `box(id, pos, size, color, rot)` | A box around `pos`, turned by three angles in radians |
| `sphere(id, pos, radius, color)` | A ball |
| `line(id, from, to, color)` | A thin line |
| `rod(id, a, b, thickness, color)` | A square bar between two points |
| `spring(id, a, b, coils, width, color)` | A spring between two points. It returns a list of lines |
| `rect(id, x, y, width, height, color, angle, z)` | A flat rectangle in the plane of x and y |
| `circle(id, x, y, radius, color, z)` | A disc in the plane of x and y |
| `image(id, pos, width, height, src)` | A picture that faces you: its address, or the picture itself as a `data:` address |
| `mesh(id, vertices, indices, color, pos, values, range)` | Triangles: x, y and z of every corner, and three corners for each triangle. `values` gives each corner a colour between the two numbers of `range` |
| `mesh_file(id, file, pos, scale, rot, color)` | A part from an STL, OBJ, PLY, GLB or glTF file in the station's folder. `scale` is 0.001 for a file in millimetres. Without a `color` it has the colours of its file. See [[guides/stations/draw-a-cad-part\|Draw a CAD part]] |

Each `id` stands for one shape of the scene. Begin it with the name of the object, as in `id + "/water"`. A cylinder and a cone have no function: write `paperboat::Entity{.id = id + "/pipe", .shape = "cylinder", .pos = {0, 1, z}, .size = {0.1, 2, 0}}`, with the radius and the height in `size`.

## Context

`ctx` tells a block about the run, and takes what it has to say.

| Member | What it is |
| --- | --- |
| `t`, `dt` | The time in the run and the length of the clock step, in seconds |
| `node` | The name of the block in the flow |
| `state` | The [[#DomainState]] of the run, or null |
| `keys_down` | The keys that are held down. `ctx.keys_down && ctx.keys_down->contains("KeyW")` asks for one |
| `variable(name)` | The value of a variable of the flow, or null when there is none with this name |
| `set_variable(name, value)` | Sets a tunable variable at the end of the clock step, as an automatic tuner does. It returns false when the variable can't take the value |
| `log(text, level)` | Writes a line to the Console. `level` is `"info"`, `"warn"` or `"error"` |
| `stop_requested()` | True when somebody has cancelled the run. A block that computes for a long time asks now and then, and returns |
| `minor` | True while the solver tries a point between two clock steps |

`metric(series, x, y, unit)` and `monitor_state(state, value)` send a point of a curve and the state of a lamp along with the run. They reach a run on the command line and the instruments of a toolkit. The window has no place of its own for them.

An exception stops the run, and its text goes to the Console with the name of the block.

## Values

A `Value` is what a wire carries: a `double`, a `Vector`, a `Table`, a `std::string` or a `Handle`. `Values` is a list of them by name.

| Function | What it returns |
| --- | --- |
| `get_or(values, name, fallback = 0.0)` | The number under this name, or `fallback` when it isn't there or isn't a number |
| `get_text(values, name, fallback)` | The text |
| `get_vector(values, name)` | The address of the vector, or null |
| `get_if<paperboat::Table>(values, name)` | The address of a value of this type, or null |
| `make_handle(kind, thing)` | A handle with the thing in it: anything of yours that only your own blocks understand. The ports have `kind` as their type |
| `get_handle<T>(values, name, kind)` | The address of the thing in a handle, or null. `T` has to be the type of the thing that went in, because nothing checks it |

A misspelt name isn't an error: `get_or(params, "hihg")` gives 0.

`Vector` is a `std::vector<double>`, and `Table` a list of rows, each a `Vector`.

## Expression

A formula in the language of the [[reference/blocks/signal/function|f(t)]] block, so that people can type one into a text param:

```cpp
const paperboat::Expression f("a * sin(t) + b", {"t", "a", "b"});
const double y = f(std::array{0.5, 2.0, 1.0});  // t = 0.5, a = 2, b = 1
```

| Member | What it does |
| --- | --- |
| `Expression(text, names)` | Reads the formula. A mistake throws an `ExpressionError` that says where it is. For `t * frequncy` that is *at 5: unknown name "frequncy" (known: t, a, b, pi, e)*. |
| `f(values)` | Computes it. The values stand in the order of the names. |
| `Expression::free_names(text)` | Returns the names in a formula that aren't functions or constants. |

## Solvers

A block or an object can solve equations of its own with the [[concepts/sample-times-and-solvers|solvers]] of Simplicial:

```cpp
auto rk4 = paperboat::solve::make("rk4");
paperboat::solve::State x = {1.0, 0.0};
rk4->step(x, ctx.t, ctx.dt, [](double, const paperboat::solve::State& s) {
  return paperboat::solve::State{s[1], -4.0 * s[0]};
});
```

| Function | What it does |
| --- | --- |
| `solve::make(name, options)` | Makes a solver: `"rk4"`, `"rk45"`, `"rk2"`, `"euler"`, `"discrete"`, `"cvode"` or `"ida"`. `"auto"` is the one of the run. |
| `Solver::step(x, t, dt, f)` | Moves the state `x` on by `dt`. `f(t, x)` returns its rate of change. |
| `Solver::restart()` | Forgets the steps before, as after a jump of the state. |
| `solve::step(name, x, t, dt, f)` | Does one step without a solver to keep. |
| `solve::names()` | Returns the names of the solvers that there are. |
| `solve::integrating()` | Returns those that integrate, which are all but `"discrete"`. |

`solve::Options` has the fields `rtol`, `atol`, `min_step`, `max_step`, `max_steps` and `sub_steps`. [[reference/run-settings#options-of-the-solver|Run settings]] explains them.

## Executor

A run follows the clock, is computed once, or goes from step to step. A station that needs a fourth way sets `.executor` to a function that gets the flow and the run settings, and returns a `std::unique_ptr<paperboat::Executor>`. Its one function, `execute(Run& run)`, takes the run from its beginning to its end and returns `"done"`, or `"cancelled"` once `run.cancelled()` is true.

`clock_executor()`, `once_executor()` and `step_executor()` return the three that exist, and `default_executor(graph, settings)` chooses among them as Simplicial does.

## Compile without Paperboat

`paperboat run` compiles a station in a container, so your computer needs no compiler. The folder of the station is also a CMake project. With CMake and a compiler for C++20 you can compile it yourself, for example to follow the code with a debugger. In the folder of the station:

```sh
cmake -B build -DCMAKE_PREFIX_PATH=$HOME/.local/share/paperboat/apps/simplicial
cmake --build build
build/paperboat-water
```

The program is the station. It runs until you press {kbd}`Ctrl C`, and Simplicial lists it under [[reference/interface#open-a-flow-or-a-station|Open a flow or a station]]. These options go with it:

| Option | What it does |
| --- | --- |
| `--run` | Runs the starting flow once, as fast as possible, prints its messages and ends. It exits with 1 when the run failed |
| `--psf file.psf` | With `--run`: takes this flow in place of the starting flow |
| `--duration 20` | With `--run`: sets the length of the run in seconds. Without `--run` the program says so and doesn't start |
| `--var opening=0.4` | With `--run`: sets a variable. It can stand there several times |
| `--catalog` | Prints the types of the station and ends |
| `--port 51310` | Takes another port. Simplicial looks for stations from 51301 to 51312 |

`paperboat new` writes the `CMakeLists.txt`. It asks for the major version of the Paperboat that made the station, so the station builds with every later release of that major version. A station made with a 0.x release asks for:

```cmake
find_package(Paperboat 0.0 CONFIG REQUIRED)
```

## See also

- **Topics:** [[guides/stations/write-a-cpp-station|Write a station in C++]], [[guides/stations/draw-a-cad-part|Draw a CAD part]], [[guides/stations/check-a-station|Check a station]], [[guides/share/pack-a-station|Pack a station]]
- **Concepts:** [[concepts/sample-times-and-solvers|Sample times and solvers]], [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Reference:** [[reference/station-files|Station files]], [[reference/python-julia-api|Python and Julia API]]
