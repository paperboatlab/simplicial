#pragma once

// A flow written as a program: plain C++11 with no standard library, so that a board's compiler takes it. Each block
// writes its own lines (toolkit/code.hpp), and they stand in the order a run of the flow evaluates the blocks, taken
// from a Run made as for a run and never stepped. The program calls the board's library, "simplicial.h" (which whoever
// builds it brings), and Simplicial's "simplicial_math.h" (engine/core/program):
//
//   timer.every(DT), timer.due(), timer.seconds()   the steps: the due one's time is its number times DT
//   computer.begin(PROGRAM, VALUES, n, SIGNALS, m)  what the computer watches and changes: the library sends SIGNALS
//                                                   after each step and writes into *VALUES[i] between two

#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "paperboat/core/run.hpp"

namespace paperboat::core {

struct Program {
  std::string sketch;  // setup(), loop() and what they call
  std::vector<std::pair<std::string, std::string>> signals;  // SIGNALS[i]: what this monitor's input shows (node, port)
  // VALUES[i]: this block's number setting (node, setting). A Variable's is (node, "name"): the variable of that name.
  std::vector<std::pair<std::string, std::string>> values;
};

// Why a flow is no program. what() names the block when it is about one (`node`).
struct ProgramError : std::runtime_error {
  ProgramError(std::string about, const std::string& why) : std::runtime_error(why), node(std::move(about)) {}
  std::string node;  // empty: the flow as a whole
};

// The program of `graph`, a flow as graph.run takes it, with `station`'s scene and the flow's `variables`, stepped as
// `settings` say (dt, solver, sub-steps). `name` is what the program says it was made from. Throws ProgramError.
Program write_program(const Station& spec, const json& graph, const RunSettings& settings,
                      const json& station = nullptr, const json& variables = nullptr, std::string_view name = {});

}  // namespace paperboat::core
