// What stands between a person and their board (board_access.hpp). Every command is made of numbers this computer read
// from the board and of the names of its own ports, so nothing from a flow or a package gets into one.
#include "paperboat/boards/board_access.hpp"

#ifndef _WIN32

#include <pwd.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <map>

namespace paperboat::core {

namespace fs = std::filesystem;

namespace {

std::string first_line(const fs::path& file) {
  std::ifstream in(file);
  std::string line;
  std::getline(in, line);
  return line;
}

bool running(const std::string& program, const fs::path& proc) {
  std::error_code ec;
  for (fs::directory_iterator it(proc, ec), end; !ec && it != end; it.increment(ec))
    if (first_line(it->path() / "comm") == program) return true;
  return false;
}

#ifndef __APPLE__
// Who sits at this computer may be given a board, as its screen and sound: that is the account in front of seat0. Over
// ssh, or on a computer without logind, there is none.
bool at_this_computer(const fs::path& seat) {
  std::ifstream in(seat);
  const std::string mine = "ACTIVE_UID=" + std::to_string(::getuid());
  for (std::string line; std::getline(in, line);)
    if (line == mine) return true;
  return false;
}

// The station's account, when a udev rule and a shell take it as it is; else empty.
std::string account() {
  const struct passwd* who = ::getpwuid(::getuid());
  const std::string name = who ? who->pw_name : "";
  const bool plain =
      std::ranges::all_of(name, [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-' || c == '.'; });
  return plain ? name : std::string();
}

// The first of `paths` that is a program here; else empty.
std::string program_among(const std::vector<fs::path>& paths) {
  const auto found = std::ranges::find_if(paths, [](const fs::path& one) { return ::access(one.c_str(), X_OK) == 0; });
  return found == paths.end() ? std::string() : found->string();
}
#endif

// The command that lets this account use the board: a rule for exactly its numbers, which udev applies at once and
// again whenever the board is plugged in. Who sits at the computer gets it as such. Over ssh, or without logind, the
// account gets a right of its own, in a file of its own, so that no other account's takes its place; where there is no
// setfacl it is named as the port's owner.
Hindrance no_right(const FoundBoard& board, [[maybe_unused]] const ComputerPlaces& at) {
  Hindrance out{"rights", "Your account may not use " + board.path, {}};
#ifndef __APPLE__
  const std::string vendor = board.usb.substr(0, 4), product = board.usb.substr(5);
  const std::string which = "ATTRS{idVendor}==\"" + vendor + "\", ATTRS{idProduct}==\"" + product + "\", ";
  std::string file = "70-board-" + vendor + "-" + product, gets;
  if (at_this_computer(at.seat)) {
    gets = "TAG+=\"uaccess\"";
  } else if (const std::string tool = program_among(at.setfacl); !tool.empty()) {
    // numbered after 73-seat-late.rules: its uaccess takes every other account's right to a port away. Not as the port
    // goes, when there is nothing left to set a right on and udev would log a failure
    const std::string uid = std::to_string(::getuid());
    file = "74-board-" + vendor + "-" + product + "-" + uid;
    gets = "ACTION!=\"remove\", RUN+=\"" + tool + " -m u:" + uid + ":rw $devnode\"";
  } else if (const std::string name = account(); !name.empty()) {
    gets = "OWNER=\"" + name + "\"";
  } else {
    return out;
  }
  out.command =
      "printf '%s\\n' '" + which + "ENV{ID_MM_DEVICE_IGNORE}=\"1\"' 'SUBSYSTEM==\"tty\", " + which + gets +
      "' | sudo tee /etc/udev/rules.d/" + file +
      ".rules >/dev/null && sudo udevadm control --reload && sudo udevadm trigger --action=add --name-match=" +
      board.path;
  out.text += "; run this once in a terminal";
#endif
  return out;
}

}  // namespace

std::optional<Hindrance> in_the_way(const FoundBoard& board, const ComputerPlaces& at) {
  if (::access(board.path.c_str(), R_OK | W_OK) != 0 && errno == EACCES) return no_right(board, at);
  return std::nullopt;
}

std::string port_holder(const std::string& path, const ComputerPlaces& at) {
  const std::string own = std::to_string(::getpid());
  std::error_code ec;
  for (fs::directory_iterator it(at.proc, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string pid = it->path().filename().string();
    if (pid == own || pid.find_first_not_of("0123456789") != std::string::npos) continue;
    std::error_code gone;  // another account's, or a program that just ended
    for (fs::directory_iterator fd(it->path() / "fd", gone); !gone && fd != end; fd.increment(gone)) {
      std::error_code unread;
      if (fs::read_symlink(fd->path(), unread) == path) return first_line(it->path() / "comm");
    }
  }
  return {};
}

std::optional<Hindrance> without_port(const std::vector<FoundBoard>& boards, const ComputerPlaces& at) {
  std::error_code ec;
  std::map<std::string, int> plugged;  // by "vendor:product", those that are known
  for (fs::directory_iterator it(at.usb, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string vendor = first_line(it->path() / "idVendor"), product = first_line(it->path() / "idProduct");
    unsigned v = 0, p = 0;
    if (std::sscanf(vendor.c_str(), "%x", &v) != 1 || std::sscanf(product.c_str(), "%x", &p) != 1) continue;
    if (!serial_chip(static_cast<std::uint16_t>(v), static_cast<std::uint16_t>(p)).empty())
      ++plugged[vendor + ":" + product];
  }
  for (const auto& [usb, count] : plugged) {
    if (std::ranges::count(boards, usb, &FoundBoard::usb) >= count) continue;
    unsigned v = 0, p = 0;
    std::sscanf(usb.c_str(), "%x:%x", &v, &p);
    char product[32];  // as udev writes a product's numbers, without the zeros before them
    std::snprintf(product, sizeof product, "%x/%x/", v, p);
    const std::string starts = std::string("ENV{PRODUCT}==\"") + product + "*\", ENV{BRLTTY_BRAILLE_DRIVER}";
    const fs::path own = at.own_rules / "85-brltty.rules";
    const bool changed = fs::exists(own, ec);
    const fs::path rules = changed ? own : at.rules / "85-brltty.rules";
    std::ifstream in(rules);
    bool taken = false;
    for (std::string line; !taken && std::getline(in, line);) taken = line.starts_with(starts);
    if (!taken || !running("brltty", at.proc)) continue;
    // only this chip's line: the person's braille display, if they have one, stays theirs
    const std::string leave = std::string("'\\|^ENV{PRODUCT}==\"") + product + "|s|^|#|' ";
    std::string command = changed ? "sudo sed -i " + leave + own.string()
                                  : "sed " + leave + rules.string() + " | sudo tee " + own.string() + " >/dev/null";
    command += " && sudo udevadm control --reload && sudo systemctl stop brltty-udev.service";
    return Hindrance{"unplugged",
                     "The braille program brltty has taken the USB serial chip " + usb +
                         "; run this once in a terminal, then pull the cable out and plug it in again",
                     command};
  }
  return std::nullopt;
}

}  // namespace paperboat::core

#else

namespace paperboat::core {

std::optional<Hindrance> in_the_way(const FoundBoard&, const ComputerPlaces&) { return std::nullopt; }
std::string port_holder(const std::string&, const ComputerPlaces&) { return {}; }
std::optional<Hindrance> without_port(const std::vector<FoundBoard>&, const ComputerPlaces&) {
  return Hindrance{"unplugged", "Simplicial reaches no board on Windows yet", {}};
}

}  // namespace paperboat::core

#endif
