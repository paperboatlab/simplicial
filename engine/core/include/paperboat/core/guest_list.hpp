#pragma once

// What a guest of a shared hub may be told its host has. Paperboat decides it (`paperboat list --guest <hub folder>`):
// what ships with Paperboat or is in Paperboat's own index, and what the hub's own packages bring. One that doesn't know
// the option, before 0.16, tells nothing apart, and nothing but the runtimes it ships with is taken for Paperboat's. What
// a file of the hub asks for is told as well, whoever's it is.

#include <filesystem>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

namespace paperboat::core {

class GuestList {
 public:
  // `rows`: what the command printed, anything else for none.
  explicit GuestList(const nlohmann::json& rows);
  // Asks `cli`, 10 s at most.
  static GuestList ask(const std::string& cli, const std::filesystem::path& hub);

  bool told() const { return told_; }  // there was a list
  // An example by its id, a package or its toolkit by its name, a runtime ("julia", or a version of it, "julia@1.11.9").
  // Installed or not: what Paperboat's index has says nothing of the host.
  bool example(const std::string& id) const { return examples_.contains(id); }
  bool package(const std::string& name) const { return packages_.contains(name); }
  // With no list: the runtimes that ship with Paperboat, by their names.
  bool runtime(const std::string& id) const;

 private:
  bool told_ = false;
  std::set<std::string> examples_, packages_, runtimes_;
};

// The packages the hub's own files ask for: hub.toml's [packages], and the toolkits its .pss files were saved with.
std::set<std::string> packages_asked_for(const std::filesystem::path& hub);

}  // namespace paperboat::core
