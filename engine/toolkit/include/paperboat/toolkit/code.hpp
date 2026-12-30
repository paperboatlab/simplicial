#pragma once

// How a block becomes C++: a flow is written as a program (paperboat/codegen/codegen.hpp) from what its blocks write
// here.
// A block type gets its code by setting Template::code, beside `make`. It is called once for each block of that type in
// a flow, with the block's Code, and writes that block's lines through it. A definition in TOML on a C++ parent (a Step
// on signal/generator) has its parent's. A block type without code is not in programs.
//
//     t.code = [](Code& c) { c.out("y", c.value("k") + " * " + c.in("u")); };
//
// A block with a sample time of its own is written as any other: the program runs what it writes with out() and after()
// at its hits only, and holds its outputs between them. Its step is then that sample time, not DT.
//
// What a flow file says never goes into the program as it is (a file may come from someone else, and the program is
// built on the reader's computer). A block writes its own C++ and what Code gives it, never the text of a setting: a
// number goes in through value() or literal(), a choice as the block's own C++ for each choice it declares, a pin
// through pin().

#include <cstddef>
#include <string>
#include <string_view>

#include "paperboat/toolkit/block.hpp"

namespace paperboat::toolkit {

// One block of a flow, for its type's code. A refusal is a std::exception saying why: "has no form for a text".
class Code {
 public:
  virtual ~Code() = default;

  // The block as the flow has it, variables resolved: its numbers, and its other settings' texts, to read and never to
  // copy into the program.
  virtual const Values& params() const = 0;
  virtual const Config& config() const = 0;
  // How many numbers of it the run's solver integrates (Block::states).
  virtual std::size_t states() const = 0;
  // Its ports and settings, as it has them.
  virtual const BlockDef& def() const = 0;
  // Whether the program integrates: the solver then asks some lines between two steps (sampling()).
  virtual bool integrates() const = 0;

  // What feeds input `port`, as C++: a name, or 0.0f when nothing does.
  virtual std::string in(std::string_view port) const = 0;
  virtual bool wired(std::string_view port) const = 0;
  // Number setting `param` as a value of the program, which can be changed while it runs: its name.
  virtual std::string value(std::string_view param) = 0;
  // What the block gives at `port` is its setting `param` itself: a value of the program under the block's own name.
  virtual void value_out(std::string_view port, std::string_view param) = 0;
  // What the block gives at `port` is the variable its text setting `param` names: its number, 1 or 0 for a boolean, as
  // a value of the program under the block's own name. Refused when there is none, or it is neither.
  virtual void variable_out(std::string_view port, std::string_view param) = 0;
  // What the block gives at `port` is what a person does in the app (a Board control, a key): a value of the program
  // under the block's own name. It starts at what the block gives first with nothing held, and while the program runs
  // the computer gives what the person does to the block's own step and sets the value to what it answers. An Upload,
  // which leaves no computer, writes it as a constant: the start, or, where `confirmed`, what the person confirmed, as
  // the block takes it in its setting `initial`. Its name.
  virtual std::string input_out(std::string_view port, bool confirmed) = 0;
  // Which of the choices the block declares for `param` the flow has: its place among them. Refused when it is none
  // of them, so a block's C++ for a choice is its own.
  virtual std::size_t choice(std::string_view param) const = 0;
  // The pin the setting `param` names (ParamDef::pins), for the program to write as it is: the board's target lists it
  // for that setting. Refused otherwise, so nothing else of a flow's file reaches the program this way.
  virtual std::string pin(std::string_view param) const = 0;

  // What the block gives at `port`, as a line in its place in the step: the name it has there, which an after() line
  // may read.
  virtual std::string out(std::string_view port, const std::string& expression) = 0;
  // An object the block keeps, named after it, declared at the top as `type name(arguments);`: its name.
  virtual std::string object(std::string_view type, const std::string& arguments) = 0;
  // The i-th number the solver integrates for this block, and how fast it moves: "x[2]", "dx[2]". Both are zero at
  // the start.
  virtual std::string state(std::size_t i) const = 0;
  virtual std::string derivative(std::size_t i) const = 0;
  // What it is at the start, where that isn't zero: C++ that reads values and nothing the program works out.
  virtual void state_starts(std::size_t i, const std::string& expression) = 0;
  // A flag an `after` line sets to true when it changed a state where a step starts: the blocks are then asked once
  // more, so that what the solver takes first is read from the state as it now is.
  virtual std::string again() = 0;
  // For the PID, when nothing but samples feeds it and nothing integrated follows it: the call that gives its output
  // and moves its two numbers over the step by the run's solver, its inputs held. `arguments` are the object that
  // keeps them (simplicial_math.h's Pid) and the inputs. Empty when the PID is among what the solver integrates.
  virtual std::string by_samples(const std::string& arguments) = 0;
  // A line after every block's output: what moves the states, which may read blocks that come later. It may be several
  // lines of C++, each after the first indented by its own two spaces or more.
  virtual void after(const std::string& line) = 0;
  // A line at the start of every step, before any block's line: what moves on an object that counts the steps.
  virtual void each_step(const std::string& line) = 0;
  // A line of setup(), before the computer is met and the first step is timed: what a pin or a sensor needs once.
  virtual void setup(const std::string& line) = 0;

  // The time at the step's start: what a jump reads, which holds through the step.
  virtual std::string step_time() = 0;
  // The time where the solver asks, between two steps too: what a wave reads.
  virtual std::string time() = 0;
  // How far into the step the solver asks, s: 0.0f in a program that integrates nothing. It stays fine however long
  // the run, as a time in a float does not.
  virtual std::string into() = 0;
  // The flag that is true once a step and false where the solver asks in between, for a block that samples: it moves
  // on only then. Empty in a program that integrates nothing, where every line runs once a step.
  virtual std::string sampling() = 0;
  // A block for hardware says what travels over the line when a model is behind the pins: its value at `port` is what
  // the program reads or writes on the pin that setting `param` names. One that says nothing can't run with a model.
  virtual void over_line(std::string_view param, std::string_view port) = 0;
};

// `x` as a float literal of C++: 1.0f, 1e-07f, INFINITY.
std::string literal(double x);

}  // namespace paperboat::toolkit
