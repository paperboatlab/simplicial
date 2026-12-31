// What this computer puts between a person and their board, and the command that clears it where one does. Nothing is
// opened: opening a board's port starts its program again.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "paperboat/boards/board_link.hpp"

namespace paperboat::core {

struct Hindrance {
  std::string why;      // target.state's refused.why: "rights" or "unplugged"
  std::string text;     // one sentence, with what to do
  std::string command;  // what the person types on this computer; empty: there is nothing to type
};

// Where this computer says it (Linux). Tests give their own.
struct ComputerPlaces {
  std::filesystem::path proc = "/proc";
  std::filesystem::path usb = "/sys/bus/usb/devices";
  std::filesystem::path seat = "/run/systemd/seats/seat0";
  std::filesystem::path rules = "/usr/lib/udev/rules.d";  // the packages'
  std::filesystem::path own_rules = "/etc/udev/rules.d";  // the person's, which count over the packages'
  std::vector<std::filesystem::path> setfacl = {"/usr/bin/setfacl", "/bin/setfacl"};  // where the tool may be
};

// A board that is plugged in and that this account has no right to.
std::optional<Hindrance> in_the_way(const FoundBoard& board, const ComputerPlaces& at = {});

// The name of the program that has `path` open, among those this account may look into; empty: none it can see. It is
// for a job that meets a port in use: a system doesn't always keep a second program out.
std::string port_holder(const std::string& path, const ComputerPlaces& at = {});

// A USB serial chip that is plugged in and has no port, because the braille program took it. `boards`: those with one.
std::optional<Hindrance> without_port(const std::vector<FoundBoard>& boards, const ComputerPlaces& at = {});

}  // namespace paperboat::core
