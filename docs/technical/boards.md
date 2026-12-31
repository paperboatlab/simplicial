# Add a board

A flow runs on a board when an installed package describes that board and brings the C++ that a written program calls. Simplicial knows no board by name. Its pin blocks (PWM output, Analog input, Digital input, Digital output, Encoder, Servo and Distance sensor) take their pins from the board of the flow. In a simulation they need no board at all.

This page makes such a package. The example is the Rover Mk2, a board that does not exist. It is in [engine/tests/boards/rover](https://github.com/paperboatlab/simplicial/tree/main/engine/tests/boards/rover), and Simplicial's tests build every pin block for it. Copy that folder and change it: its files may be copied, changed and passed on under any terms.

## What the package holds

A board's package is a toolkit without blocks. Write its parts in this order:

| Part | What it says |
| --- | --- |
| `toolkit.toml` | The `name` and `version` of the toolkit |
| `targets/<name>.toml` | The board: its pins, its picture, its memory, and how a program is built and sent |
| `lib/` | The C++ that a written program calls |
| `paperboat-package.toml` | For Paperboat: the toolkit and the tools, so that people can install them |

It needs no TypeScript and no `CMakeLists.txt`: Simplicial compiles nothing when it installs the package.

## The board's file

A flow names a board as `<toolkit>/<file>`, so the Rover's `targets/mk2.toml` is `rover/mk2`. This is its part about pins:

```toml
[pins]  # the names the library's header gives them
analog = ["IN1", "IN2", "IN3"]
digital = ["D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8", "D9", "D10", "D11", "D12"]
pwm = ["D2", "D3", "D5", "D9"]
interrupt = ["D7", "D8"]  # where an encoder's `a` can be

[[pins.taken]]
pins = ["D3", "D5"]
of = "pwm"
by = "servo"
why = "A Servo takes the timer that gives D3 and D5 their PWM"
```

A pin block offers the pins of one list, and a program gets a pin's name only if that list has it. Write each name as your library defines it: letters, digits and `_`.

| List | Offered by |
| --- | --- |
| `analog` | Analog input |
| `digital` | Digital input, Digital output, Servo, the two pins of Distance sensor, and `b` of Encoder |
| `pwm` | PWM output |
| `interrupt` | `a` of Encoder |

A `[[pins.taken]]` table takes pins away and says why. With `of`, only that list loses them. With `by`, only a flow that has a block of that type does.

Articula makes the board's model from this file: a part with a connector for each pin, which a model wires to a motor or a sensor. It reads `name` and `short`, the lists under `[pins]`, the whole of `[picture]`, which its diagram draws, and four keys that Simplicial only checks:

```toml
volts = 3.3   # of a pin that is on
bits = 12     # of an analog reading
amps = 0.008  # that a pin can give
pwm_hz = { D3 = 490.2, D5 = 976.6 }  # optional: how many times a second a PWM pin switches on
```

A board without `volts`, `bits` and `amps` has no model in Articula.

The other entries of the file give the board's name, its USB numbers, its memory, the clock steps it can do and the commands that build and send a program. [target.hpp](https://github.com/paperboatlab/simplicial/blob/main/engine/toolkit/include/paperboat/toolkit/target.hpp) lists them all. `notice` is a line that every written program carries in its head, for example about a trademark.

## The board's picture

The **Board picture** block draws the board on the Board, with each block's name at its pin. The drawing comes from the board's file too, so it needs no code. A file without `[picture]` shows only how full the board is.

This is a part of the Rover's:

```toml
[picture]
size = [300, 200]    # the drawing's width and height
light = [40, 170]    # optional: the board's own light, lit while the board is plugged in
shapes = [           # drawn in this order
  { rect = [262, 68, 58, 44], round = 3, look = "metal" },  # x, y, width, height
  { text = "Rover Mk2", at = [150, 70], look = "name", align = "middle" },
]
pins = [             # the middle of each pin's pad
  { pin = "D1", at = [40, 8] },
  { pin = "IN1", at = [8, 60] },
]
```

All numbers are in one unit of your own, with x to the right and y down from the board's top left corner. Five units to a millimetre keep the words readable.

| Entry of `shapes` | Fields | `look` |
| --- | --- | --- |
| A rectangle | `rect`, and `round` for its corners | `board`, `metal`, `dark`, `chip` or `header` |
| A path | `path`, with the commands and numbers of an SVG path | The same as a rectangle's |
| A text | `text`, `at`, and `align` as `middle` or `end` | `name`, `part` or `small` |

The colours are the page's own, in the light theme and in the dark one.

`pins` needs a place for every pin of every list under `[pins]`. It may name more, such as `GND` or `5V`, and a name may stand in several places. Where the board prints something else at a pad than the pin's name, give it as `text`, as in `{ pin = "D2", text = "2", at = [40, 14] }`. A block's name is written beside the edge that its pin is nearest to, so keep the pins near an edge. Where the names along the top or the bottom don't fit level over their pins, that side's names are written upwards.

## The library

A written program includes `simplicial.h` from the folder that `[library]` names, and calls only what is in the two tables below. Simplicial adds the headers of the program itself, so your library needs none of Simplicial's.

The library has two halves, and each stays in files of its own: the clock, the steps and the line to the computer; and what touches the pins. `simplicial.h` declares both. What one half needs from the other goes in a header that no program includes, such as the call that switches every output off when the steps stop. The Rover's halves are `simplicial_core.cpp` and `simplicial_pins.cpp`, and they share `simplicial_board.h`.

### The clock, the steps and the line

| What | Meaning |
| --- | --- |
| `timer.every(dt)`, `timer.every(dt, STOP_WHEN_LATE)` | A step every `dt` seconds. With `STOP_WHEN_LATE` the board stops when a step starts late |
| `timer.due()` | `true` once for each step that is due |
| `timer.seconds()` | The number of the due step times `dt`, a `float`. It only goes back when your count of milliseconds, in 32 bits, starts again at 0 |
| `computer.begin(program, values, value_count, signals, signal_count)` | Tells the computer what runs. A sixth argument, `ALONE`, says that the program runs without it |

### The pins

| What | Meaning |
| --- | --- |
| `inputPin(pin, pullup)`, `outputPin(pin)`, `pwmPin(pin)` | Set a pin up, in `setup()` |
| `analogIn(pin)` | 0 to 1 |
| `digitalIn(pin)`, `digitalOut(pin, on)` | `true` is high |
| `pwmOut(pin, duty)` | 0 is off, 1 is full |
| `Encoder(a, b, pulses)` | `begin()`; `angle()` in rad from the start; `speed(dt)` in rad/s since the call before, once a step |
| `Servo(pin)` | `begin()`; `write(degrees)`, 0 to 180 |
| `Distance(trigger, echo)` | `begin()`; `metres()`, the last echo, 0 before the first |

No call in a step waits for a bus. It gives the last reading and starts the next one, as `metres()` gives the last echo.

A program gives no block the names that the library itself defines. List yours under `reserved` in `[library]`. `main` there names a file that only Simplicial's build needs, such as the one with `main()`.

## The line to the computer

While a flow runs on the board, the two talk over its serial port. `simplicial_protocol.h` lists every message and its fields, and has the code that writes and reads them. Simplicial puts this file beside your library in every build, so include it and keep no copy. `sbp::BAUD` and `sbp::MAX_SIGNALS` there are what the board's file says: `baud`, the speed of the serial port, 500000 unless the file gives another standard speed, and `signals`, how many signals the library can send to the computer, at most 255.

| When | The board |
| --- | --- |
| It starts | Has every output off. A program with `ALONE` starts its steps by itself. Without it, the board says `HELLO` again and again until `GO` comes |
| `ASK` | Says `HELLO` |
| `GO` | Starts its steps, and sends `SIGNALS` of every so many steps as the message says |
| `SET` | Writes the number into `values`, between two steps, and answers `ACK` |
| `STOP` | Switches every output off and says `STOPPED` |
| A run hears nothing for `LOST_MS` | The same |
| A step starts late, and the program said `STOP_WHEN_LATE` | The same |

`HELLO` carries the version of the line that your library was written for. Keep that number as a constant of your own and don't send `sbp::VERSION`: Simplicial writes `simplicial_protocol.h` anew in every build, so its `VERSION` is Simplicial's. Simplicial refuses a run with a library of another version.

The Rover's `computer.begin` does nothing, because no board is there to talk to.

## A model behind the pins

The written program can run on the board with a model of what is wired to it: what the program reads comes from the computer, what it writes goes there, and no pin is set up. For this, name the files of your library that touch the pins:

```toml
[library]
folder = "lib"
pins = ["simplicial_pins.cpp"]  # files of `folder`
```

Simplicial then leaves these files out of the build and puts `simplicial_pins_line.cpp`, a file of its own, in their place. It defines every function and class of [[#The pins]], so declare them in `simplicial.h` as that file defines them. A board whose file has no `pins` refuses such a run.

The other half of the library has to do its part:

- Give whatever it calls in the files under `pins` an empty weak form, as the Rover's `simplicial_core.cpp` does for `outputs_off`.
- Take the pins' values from the line and send back what the program writes. `simplicial_protocol.h` has the messages, and four functions that only a build with a model defines: `sbp::pinsByte`, `sbp::pinsClockless`, `sbp::pinsUsed` and `sbp::pinsWritten`. Ask `if (sbp::pinsByte)` before you call one.
- Where an analog reading takes time, say how long in `simplicial.h`, as in `#define SIMPLICIAL_ANALOG_IN_US 112`, and define `sbp::waitMicroseconds`. The step then takes as long as with the real pins.

### An emulator of the chip

With a model behind the pins, the program can also run on an emulator of your chip, on the computer, with no board plugged in. Name the emulator under `[commands]`, from one of the tools:

```toml
[commands]
emulate = ["{rover-emu}/bin/rover-emu", "{image}", "{line}"]
```

`{image}` is what `image` made. `{line}` is a terminal that stands for the board's serial port: the emulator runs the program with it as that port, and ends when it hangs up. What it prints when it quits goes to the Console. It keeps the chip to the computer's clock, as a board keeps its own: **Run settings** say that the emulated board runs in real time.

**Runs on** then lists your board a second time, under it, with **Emulated** before its `short` name. In a flow's run settings that is `on`, the board, and `emulated`, `true`. Nothing is sent to a board, and there are no real pins. With no model behind the pins, a run says once in the Console which blocks read 0, and with nothing plugged in, **Run** names the emulated board beside plugging yours in.

## Test it

Simplicial's tests build each pin block, and flows that use several, for the board that you give them. Build Simplicial with its tests ([[technical/development|Work on the code]]), then:

```sh
PAPERBOAT_TEST_BOARD=path/to/your/toolkit PAPERBOAT_TEST_TOOLS=path/to/tools \
  engine/build/tests/paperboat_pins_tests
```

`PAPERBOAT_TEST_BOARD` is the folder with `toolkit.toml`. `PAPERBOAT_TEST_TOOLS` holds each tool in a folder of its own name, as Paperboat installs them. A function that your library lacks shows as a build that fails and names it. With `PAPERBOAT_TEST_PROGRAMS` set to a folder, the programs are written there, to try on the board or in an emulator. Where those programs must use certain pins, name them in `PAPERBOAT_TEST_PINS`, as in `knob=IN1 lamp=D8`: `knob`, `turn`, `dim`, `button`, `lamp`, `trigger`, `echo`, `arm`, the encoder's `a` and `b`, and the motor's `drive`. A test of your own can talk to your library with the computer's end of the line that Simplicial uses, `paperboat::board_line`: it needs only the standard library, and `add_subdirectory` of `engine/boards/line` in a Simplicial checkout builds it.

Then install the toolkit from its folder, as [[technical/toolkit-plugins#install-a-toolkit-from-its-folder|any other]], open a flow with a pin block and pick your board under **Runs on**.

## The package

Paperboat installs the toolkit and its tools from one manifest at the root of your repository:

```toml
[[addon]]
kind = "toolkit"
name = "rover"
source = { path = "engine/toolkit/rover" }

[[addon]]
kind = "tool"
name = "rover-gcc"
source = [
  { url = "https://example.org/rover-gcc-linux-x86_64.tar.gz", sha256 = "…", platforms = ["linux-x86_64"] },
]
```

A tool lands in `tools/<name>/` of Paperboat's folder, where the commands of the board's file find it as `{rover-gcc}`. What else the manifest says is in [the package index](pb:paperboat/develop/package-index).

## See also

- **Topics:** [[technical/toolkit-plugins|Toolkit plugins]], [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]]
- **Reference:** [[reference/blocks/pins/index|Pins blocks]]
