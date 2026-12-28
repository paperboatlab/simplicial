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

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "paperboat/core/run.hpp"
#include "paperboat/toolkit/target.hpp"

namespace paperboat::core {

struct Program {
  std::string sketch;  // setup(), loop() and what they call
  std::vector<std::pair<std::string, std::string>> signals;  // SIGNALS[i]: what this monitor's input shows (node, port)
  // VALUES[i]: this block's number setting (node, setting). A Variable's is (node, "name"): the variable of that name.
  std::vector<std::pair<std::string, std::string>> values;
  std::vector<float> starts;  // VALUES[i] when the program starts
  std::uint32_t id = 0;  // PROGRAM, which the board says: the same whatever the values are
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
};

// The program of `graph`, a flow as graph.run takes it, with `station`'s scene and the flow's `variables`, stepped as
// `settings` say (dt, solver, sub-steps, what a late step does). `name` is what the program says it was made from.
// Throws ProgramError.
Program write_program(const Station& spec, const json& graph, const RunSettings& settings,
                      const json& station = nullptr, const json& variables = nullptr, std::string_view name = {},
                      const ProgramBoard* board = nullptr);

extern const char* const kSimplicialMath;  // program/simplicial_math.h, to be written beside a program

}  // namespace paperboat::core
