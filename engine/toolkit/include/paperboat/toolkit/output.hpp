#pragma once

// Where a block may write a file: it asks the station (output_file), and a host says with a rule on a run's thread.

#include <filesystem>
#include <functional>

namespace paperboat::toolkit {

// The name a block writes `file` under. A block that writes a file asks right before it does, with the final name (its
// extension added), once for each file: `file` itself where the station may write it, else a throw that says what to
// do. A station that isn't shared may write anywhere; a shared hub's only where the hub's people may save.
std::filesystem::path output_file(const std::filesystem::path& file);

// While one lives on this thread, output_file asks `rule`, which throws where the station may not write.
class OutputRule {
 public:
  using Rule = std::function<void(const std::filesystem::path& file)>;
  explicit OutputRule(Rule rule);
  ~OutputRule();
  OutputRule(const OutputRule&) = delete;
  OutputRule& operator=(const OutputRule&) = delete;

 private:
  friend std::filesystem::path output_file(const std::filesystem::path& file);
  Rule rule_;
  const OutputRule* outer_;
};

}  // namespace paperboat::toolkit
