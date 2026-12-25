#include "paperboat/toolkit/output.hpp"

#include <utility>

namespace paperboat::toolkit {

namespace {
// one per process, so that a plugin's block and its host see the same: plugins link this library (plugin.hpp)
thread_local const OutputRule* g_rule = nullptr;
}  // namespace

OutputRule::OutputRule(Rule rule) : rule_(std::move(rule)), outer_(g_rule) { g_rule = this; }
OutputRule::~OutputRule() { g_rule = outer_; }

std::filesystem::path output_file(const std::filesystem::path& file) {
  if (g_rule) g_rule->rule_(file);
  return file;
}

}  // namespace paperboat::toolkit
