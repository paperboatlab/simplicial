#pragma once

// A flow written as a program: plain C++11 with no standard library, so that a board's compiler takes it. Each block
// writes its own lines (toolkit/code.hpp), and they stand in the order a run of the flow evaluates the blocks, taken
// from a Run made as for a run and never stepped. The program calls the board's library, "simplicial.h" (which whoever
// builds it brings), and Simplicial's "simplicial_math.h" (engine/codegen/program):
//
//   timer.every(DT), timer.due(), timer.seconds()   the steps: the due one's time is its number times DT
//   computer.begin(PROGRAM, VALUES, n, SIGNALS, m)  what the computer watches and changes: the library sends SIGNALS
//                                                   after each step and writes into *VALUES[i] between two
//
// A port marked stand_in (toolkit/block.hpp) counts only in a simulation, and a block with one is a block for
// hardware. The program has no wire into a stand-in input, and none of the blocks that only feed one: the blocks for
// hardware, the monitors and the blocks with no wire from their outputs stay, as does a block with a wire, not into a
// stand-in input, to one that stays; of the others, those that lead to a stand-in input are left out.
//
// With a block for hardware in the flow (a station's pins bring theirs, core/graph.hpp), the station's objects are
// behind the pins: the board hasn't them. What they give on an output that is no pin, and all that is computed from it,
// is only the model's: it is left out, and a pin that would be written with it is refused by the output's name ("speed
// is not on a pin"). A monitor loses such a wire, and is left out when it has no other. What only feeds them is left out
// too.

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "paperboat/core/run.hpp"
#include "paperboat/toolkit/target.hpp"

namespace paperboat::core {

// What a person changes while the program runs: what a block gives from the app's keys and the Board's controls.
struct ProgramInput {
  std::string node, port;  // what it gives
  std::size_t value = 0;   // its place in VALUES
  // The block, made as the flow has it and stepped once, with nothing held: what a person does is its to take.
  std::shared_ptr<toolkit::Block> block;
};

// A value that travels over the line when a model is behind the pins: the pin a block reads or writes, and the block's
// port whose value it is.
struct ProgramPin {
  std::string node, port, pin;
};

struct Program {
  std::string sketch;  // setup(), loop() and what they call
  std::vector<std::pair<std::string, std::string>> signals;  // SIGNALS[i]: what this monitor's input shows (node, port)
  // VALUES[i]: this block's number setting (node, setting). A Variable's is (node, "name"): the variable of that name.
  std::vector<std::pair<std::string, std::string>> values;
  std::vector<float> starts;  // VALUES[i] when the program starts
  std::vector<ProgramInput> inputs;  // those of `values` that a person changes
  // For a model behind the pins (ProgramBoard::model): what the computer gives each step and what it is told after
  // it, each in the order the program names their pins.
  std::vector<ProgramPin> reads, writes;
  std::vector<std::string> blocks;  // for a model behind the pins too: the flow's blocks that are in the program
  std::uint32_t id = 0;  // PROGRAM, which the board says: the same whatever the values are

  bool input(std::size_t value) const {
    for (const ProgramInput& in : inputs)
      if (in.value == value) return true;
    return false;
  }
};

// Why a flow is no program. what() names the block when it is about one (`node`).
struct ProgramError : std::runtime_error {
  ProgramError(std::string about, const std::string& why) : std::runtime_error(why), node(std::move(about)) {}
  std::string node;  // empty: the flow as a whole
};

// The board a program is for. What it can't take is refused here, before anything is built: a clock step it doesn't
// have, a pin it doesn't have or can't give, one pin used twice, and more signals than it sends.
struct ProgramBoard {
  const toolkit::Target& target;
  bool upload = false;  // it runs alone: it waits for no computer, and its step may be longer than a run's
  // An upload's: the value of each of the flow's controls as the person confirmed it, {block: number}. Each is written
  // as a constant; a control with none, at its start. A name that is no control of the flow is refused.
  json confirmed = nullptr;
  // A run with a model behind the pins: the program names the pins it reads and writes, for the file that takes the
  // place of the board's pins (boards/program/simplicial_pins_line.cpp).
  bool model = false;
};

// The program of `graph`, a flow as graph.run takes it, with `station`'s scene and the flow's `variables`, stepped as
// `settings` say (dt, solver, sub-steps, what a late step does). `name` is what the program says it was made from.
// Throws ProgramError.
Program write_program(const Station& spec, const json& graph, const RunSettings& settings,
                      const json& station = nullptr, const json& variables = nullptr, std::string_view name = {},
                      const ProgramBoard* board = nullptr);

// The flow as the computer runs it for a program written with ProgramBoard::model: the blocks of `graph` that the
// program leaves to the computer, the program's pin blocks as they stand in a simulation, and between what these read
// and what they write one block for the board (core/board_step.hpp). A monitor with a wire that only the model has
// stands here, on the board too when it has another, and so does a block whose value one of the computer's takes.
json model_side(const json& graph, const Program& program);

extern const char* const kSimplicialMath;  // program/simplicial_math.h, to be written beside a program

}  // namespace paperboat::core
