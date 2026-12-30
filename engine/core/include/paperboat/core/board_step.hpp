#pragma once

#include <functional>
#include <span>
#include <stdexcept>
#include <string_view>

#include "paperboat/toolkit/block.hpp"

namespace paperboat::core {

// The board in a run of a flow with a model behind its pins: one block that stands for every block of its program. Its
// inputs are what the program reads from its pins and its outputs what it writes on them, both in the program's order
// (params `names` and `gives` list their ids). It is in no catalog: joined_entry() knows it.
inline constexpr std::string_view kBoardType = "~board";

class BoardStep final : public toolkit::NumericBlock {
 public:
  // A step of the board at time t, from what the program reads to what it writes. Throws to end the run.
  using Exchange = std::function<void(double t, std::span<const double> reads, std::span<double> writes)>;
  Exchange exchange;

  void step_into(const toolkit::Context& ctx, toolkit::Ports ports) override {
    if (!exchange) throw std::runtime_error("this run has no board");
    exchange(ctx.t, ports.in, ports.out);
  }
};

}  // namespace paperboat::core
