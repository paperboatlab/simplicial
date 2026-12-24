#pragma once

// What a guest of a shared hub may be told its host has: what is Paperboat's (it ships with Paperboat or is in
// Paperboat's own index) and what is the hub's own. Anything else is the host's and isn't named, unless a file of the
// hub asks for it. Paperboat says where each thing is from (`paperboat list --json`); one without that list, before
// 0.16, tells nothing apart, and nothing is taken for Paperboat's. The share decides its own answers by the same rule
// (paperboat's apps/share/src/guest.ts).

#include <filesystem>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

namespace paperboat::core {

class GuestList {
 public:
  // `rows`: what `paperboat list --json` printed, anything else for none.
  GuestList(const nlohmann::json& rows, const std::filesystem::path& hub);
  // Asks `cli`, 10 s at most.
  static GuestList ask(const std::string& cli, const std::filesystem::path& hub);

  bool told() const { return told_; }  // there was a list
  // An example by its id, a package or its toolkit by its name, a runtime ("julia", or a version of it, "julia@1.11.9").
  // Installed or not: what Paperboat's index has says nothing of the host.
  bool example(const std::string& id) const { return examples_.contains(id); }
  bool package(const std::string& name) const { return packages_.contains(name); }
  bool runtime(const std::string& id) const { return runtimes_.contains(id.substr(0, id.find('@'))); }

 private:
  bool told_ = false;
  std::set<std::string> examples_, packages_, runtimes_;
};

// The packages the hub's own files ask for: hub.toml's [packages], and the toolkits its .pss files were saved with.
std::set<std::string> packages_asked_for(const std::filesystem::path& hub);

}  // namespace paperboat::core
