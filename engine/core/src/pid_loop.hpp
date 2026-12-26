#pragma once

// A PID in its flow: what it compares with what. Its tuning (tuning.cpp) and the measuring of its plant (measuring.cpp)
// both start from here.

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "paperboat/core/graph.hpp"

namespace paperboat::core {

std::string name_of(const Node& node);
bool is_pid(const Node& node);

struct Comparison {
  PortRef error;       // the output that goes into the PID's e
  PortRef measured;    // the output compared with the set point; `error` when no comparison is found
  double scale = 1.0;  // e's units in one of what is measured
  // The comparison's inputs that are the set point, by their gains on e; those of them that an outer loop gives.
  std::vector<std::pair<PortRef, double>> set_points = {};
  std::vector<PortRef> outer = {};
};

// `wired`: every input with a wire, those from outside `g` too. Throws toolkit::LoopError. With `closed` the loop must come
// back to the PID over the flow's wires, and the comparison must be plain. Without, the way back may be a station's
// hardware, and where the comparison isn't linear what goes into e is taken as it is.
Comparison comparison_of(const Graph& g, const std::set<PortRef>& wired, const Node& pid, bool closed);

// The blocks reached from `from`, along the wires or `back` against them, without going through `pid`.
std::set<std::string> reached(const std::map<PortRef, PortRef>& wires, const std::vector<std::string>& from,
                              const std::string& pid, bool back);

}  // namespace paperboat::core
