#pragma once

// A board a flow can run on: a package's targets/<name>.toml, named "<package>/<name>" by a flow's run.on. Another board
// is another file. The engine reads it and tells the page of it (catalog.targets).
//
//   name = "Rover Mk2"
//   short = "Mk2"
//   usb = ["1209:0001"]           # a board with one of these numbers is this target, so it is found without asking
//   flash = 32256                 # bytes a program may take
//   ram = 2048                    # bytes of memory
//   mhz = 16                      # optional: its clock rate, which the page says
//   signals = 28                  # signals a running program can send to the computer, at most 255
//   baud = 115200                 # optional: the speed of the line, one that Linux and a Mac can open; else 500000
//   tools = ["rover-gcc"]         # the package's parts of kind "tool", each in <Paperboat's folder>/tools/<name>/
//   volts = 3.3                   # optional, as the two below and pwm_hz: for the model of the board that Articula
//   bits = 12                     # makes, only checked here. volts of a pin that is on, bits of an analog reading
//   amps = 0.008                  # that a pin can give
//   pwm_hz = { D3 = 490.2 }       # how many times a second a pin of pins.pwm switches on
//
//   [step]                        # seconds: the clock step a program may have, a whole number of `unit`
//   min = 0.001
//   max = 60.0
//   unit = 0.001
//   run_max = 0.5                 # optional: in a Run (not an Upload) a step is shorter than this
//
//   [pins]                        # optional: what a pin block may be put on
//   analog = ["A0"]
//   digital = ["2", "3", "9"]
//   pwm = ["3", "9"]
//   interrupt = ["2", "3"]
//
//   [[pins.taken]]                # pins that can't be had, and why, as the UI says it
//   pins = ["9"]
//   why = "A Servo takes their timer"
//   of = "pwm"                    # optional: only that list loses them
//   by = "servo"                  # optional: only while the flow has a block of that type
//
//   [library]                     # the board's C++, which the written program calls (simplicial.h)
//   folder = "lib"                # its headers and sources, inside the package
//   main = "simplicial_main.cpp"  # optional: a source only this build needs, not a kept sketch
//   reserved = ["millis"]         # optional: names the library and what it includes define, which no block is given
//   pins = ["pins.cpp"]           # optional: the sources that touch the pins. A model can then be behind the pins:
//                                 # Simplicial builds its own file in their place (boards/program)
//
//   [picture]                     # optional: the board as the page draws it, in the page's own colours. Five units
//   size = [343, 266.5]           # to a millimetre keep its words readable; x to the right and y down, from the
//   light = [305, 87.5]           # board's top left corner. light (optional): lit while the board is plugged in
//   shapes = [                    # drawn in this order
//     { path = "M0 0H343V266.5H0Z", look = "board" },          # path commands and numbers only
//     { rect = [-30, 47.5, 74, 60], round = 3, look = "metal" },  # x, y, width, height
//     { text = "Mk2", at = [170, 122.5], look = "name" },      # starts at `at`; align = "middle" or "end"
//   ]                             # a path or a rect looks board, metal, dark, chip or header; a text name, part
//   pins = [                      # or small. pins: the middle of each pin's pad, every pin of the lists and whatever
//     { pin = "D2", at = [315, 7.5] },  # else the board prints (GND, 5V). Names go beside the edge a pin is nearest
//     { pin = "D3", text = "3", at = [302, 7.5] },  # text: what the board prints there, where it isn't the name
//   ]
//
//   [send_progress]               # optional: how far a send is, read from the bars the sender draws as it goes
//   bars = ["Writing |"]          # what each bar's line begins with, in the order they are drawn
//   mark = "#"
//   full = 50                     # the marks of a full bar
//
//   [commands]                    # how a program is built and sent, each a program of one of the tools and its
//   compile = [...]               # arguments: {source} {object} {library}
//   archive = [...]               # {archive} {objects}: the library's objects
//   link = [...]                  # {objects} {archive} {elf}
//   image = [...]                 # {elf} {image}: what is sent
//   size = [...]                  # {elf}: it prints GNU size's "text data bss" table
//   send = [...]                  # {image} {port}
//   emulate = [...]               # {image} {line}: optional; an emulator of the chip, which runs the program with the
//                                 # terminal at {line} as its serial port and ends when that hangs up
//
// "{rover-gcc}" in a command is that tool's folder. "{objects}" stands alone and becomes one argument for each file.

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace paperboat::toolkit {

struct Target {
  std::string id;          // "<package>/<name>"
  std::string name;        // "Rover Mk2"
  std::string short_name;  // "Mk2"
  std::vector<std::string> usb;  // "1209:0001", in small letters
  std::size_t flash = 0, ram = 0, signals = 0;
  std::optional<std::uint32_t> baud;  // the line's speed; none: the line's own (sbp::BAUD)
  double mhz = 0;  // its clock rate; 0: the file says none
  struct Step {
    double min = 0, max = 0, unit = 0, run_max = 0;
  } step;
  struct Taken {
    std::vector<std::string> pins = {};
    std::string why = {}, of = {}, by = {};  // of: "" every list; by: "" always
  };
  struct Pins {
    std::vector<std::string> analog = {}, digital = {}, pwm = {}, interrupt = {};
    std::vector<Taken> taken = {};
    // The list a setting's `pins` names; null for a name that is none of the four.
    const std::vector<std::string>* of(std::string_view list) const {
      return list == "analog"      ? &analog
             : list == "digital"   ? &digital
             : list == "pwm"       ? &pwm
             : list == "interrupt" ? &interrupt
                                   : nullptr;
    }
  } pins;
  std::vector<std::string> tools;
  struct Library {
    std::string folder = {}, main = {};
    std::vector<std::string> reserved = {};  // names the board's C++ defines, which no block of a program is given
    std::vector<std::string> pins = {};      // the sources that touch the pins; none: no model can be behind them
  } library;
  struct Commands {
    std::vector<std::string> compile = {}, archive = {}, link = {}, image = {}, size = {}, send = {};
    std::vector<std::string> emulate = {};  // none: the board has no emulator
  } commands;
  // What {optimize} in the compile and link commands stands for, to build small or fast; empty: the file says neither.
  struct Optimize {
    std::string small = {}, fast = {};
  } optimize;
  // How far a send is, read from the bars the sender draws; no bars: the file says nothing of it.
  struct SendProgress {
    std::vector<std::string> bars = {};
    std::string mark = {};
    std::size_t full = 0;
  } send_progress;
  // The board as a page draws it, [picture]; none: the file has no picture.
  struct Picture {
    struct Shape {
      std::string path = {}, text = {};  // a path or a text; else it is the rectangle
      std::array<double, 4> rect = {};   // x, y, width, height
      std::array<double, 2> at = {};     // where a text is
      double round = 0;                  // a rectangle's corners
      std::string look = {}, align = {};
    };
    struct Pin {
      std::string pin;
      std::array<double, 2> at = {};
      std::string text = {};  // what the board prints at the pad, where that isn't the pin's name
    };
    std::array<double, 2> size = {};
    std::optional<std::array<double, 2>> light;
    std::vector<Shape> shapes;
    std::vector<Pin> pins;
  };
  std::optional<Picture> picture;
  std::string notice;         // the line a written program says in its head; empty: the file says none
  std::filesystem::path dir;  // the package's folder
};

struct TargetError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// The target `name` of `package`, whose folder is `dir`, from its file's text. Throws TargetError, saying what is wrong.
Target read_target(std::string_view toml_text, const std::string& package, const std::string& name,
                   const std::filesystem::path& dir = {});

// What the page is told of it (the protocol's TargetDef).
nlohmann::json target_json(const Target& target);

// Whether `id` can name a target: "<package>/<name>", each of letters, digits, _ and -.
bool is_target_id(std::string_view id);

}  // namespace paperboat::toolkit
