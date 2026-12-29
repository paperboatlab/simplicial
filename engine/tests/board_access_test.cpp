// What this computer puts between a person and their board, read from a made-up /proc and /sys.
#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "paperboat/boards/board_access.hpp"
#include "paperboat/toolkit/platform.hpp"

#ifdef __linux__
#include <pwd.h>
#include <unistd.h>

namespace {

namespace fs = std::filesystem;
namespace core = paperboat::core;

struct Computer {
  fs::path root = paperboat::platform::new_temp_dir("pb-board-access-");
  core::ComputerPlaces at{root / "proc", root / "usb", root / "seat0", root / "rules", root / "own-rules"};
  core::FoundBoard board{(root / "ttyUSB0").string(), "1a86:7523", "USB serial (CH340)"};

  Computer() {
    for (const fs::path& folder : {at.proc, at.usb, at.rules, at.own_rules}) fs::create_directories(folder);
    put(board.path, "");
  }
  ~Computer() { fs::remove_all(root); }
  static void put(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file) << text;
  }
  void program(const std::string& pid, const std::string& name, const std::string& open = {}) const {
    put(at.proc / pid / "comm", name + "\n");
    if (open.empty()) return;
    fs::create_directories(at.proc / pid / "fd");
    fs::create_symlink(open, at.proc / pid / "fd" / "3");
  }
  void plug(const std::string& usb, const char* vendor, const char* product) const {
    put(at.usb / usb / "idVendor", std::string(vendor) + "\n");
    put(at.usb / usb / "idProduct", std::string(product) + "\n");
  }
};

// The line of Ubuntu 22.04's brltty that takes a CH340.
const std::string kTakes =
    "ENV{PRODUCT}==\"1a86/7523/*\", ENV{BRLTTY_BRAILLE_DRIVER}=\"bm\", GOTO=\"brltty_usb_run\"\n";

}  // namespace

TEST_CASE("The program that has a port open is named") {
  Computer pc;
  CHECK(core::port_holder(pc.board.path, pc.at).empty());
  pc.program("80", "bash", "/dev/null");
  pc.program(std::to_string(::getpid()), "simplicial", pc.board.path);  // our own run isn't in our way
  CHECK(core::port_holder(pc.board.path, pc.at).empty());
  pc.program("4321", "serial-monitor", pc.board.path);
  CHECK(core::port_holder(pc.board.path, pc.at) == "serial-monitor");
}

TEST_CASE("A port without a right to it comes with the command for this computer") {
  if (::geteuid() == 0) SKIP("root may use every port");
  Computer pc;
  CHECK_FALSE(core::in_the_way(pc.board, pc.at));
  fs::permissions(pc.board.path, fs::perms::none);
  const std::string which = "ATTRS{idVendor}==\"1a86\", ATTRS{idProduct}==\"7523\", ";
  const auto rule = [&](const std::string& file, const std::string& gets) {
    return "printf '%s\\n' '" + which + "ENV{ID_MM_DEVICE_IGNORE}=\"1\"' 'SUBSYSTEM==\"tty\", " + which + gets +
           "' | sudo tee /etc/udev/rules.d/" + file +
           ".rules >/dev/null && sudo udevadm control --reload && sudo udevadm trigger --action=add --name-match=" +
           pc.board.path;
  };
  // over ssh: the account gets a right of its own in its own file, which works without signing in again
  const std::string uid = std::to_string(::getuid()), tool = (pc.root / "setfacl").string();
  Computer::put(tool, "");
  fs::permissions(tool, fs::perms::owner_all);
  pc.at.setfacl = {pc.root / "not-here", tool};
  const auto away = core::in_the_way(pc.board, pc.at);
  REQUIRE(away);
  CHECK(away->why == "rights");
  CHECK(away->text == "Your account may not use " + pc.board.path + "; run this once in a terminal");
  const std::string run = "ACTION!=\"remove\", RUN+=\"" + tool + " -m u:" + uid + ":rw $devnode\"";
  CHECK(away->command == rule("74-board-1a86-7523-" + uid, run));
  // without setfacl: it is named as the port's owner
  pc.at.setfacl = {pc.root / "not-here"};
  const auto without = core::in_the_way(pc.board, pc.at);
  REQUIRE(without);
  CHECK(without->command ==
        rule("70-board-1a86-7523", "OWNER=\"" + std::string(::getpwuid(::getuid())->pw_name) + "\""));
  // in front of the computer: whoever sits there
  Computer::put(pc.at.seat, "IS_SEAT0=1\nACTIVE_UID=" + std::to_string(::getuid()) + "\n");
  const auto here = core::in_the_way(pc.board, pc.at);
  REQUIRE(here);
  CHECK(here->command == rule("70-board-1a86-7523", "TAG+=\"uaccess\""));
}

TEST_CASE("A chip the braille program took, so that it has no port, is said with the command that leaves it alone") {
  Computer pc;
  pc.plug("1-2", "1a86", "7523");
  pc.plug("1-3", "046d", "c52b");  // something else
  CHECK_FALSE(core::without_port({}, pc.at));  // no braille program here
  Computer::put(pc.at.rules / "85-brltty.rules", kTakes);
  CHECK_FALSE(core::without_port({}, pc.at));  // nor running
  pc.program("99", "brltty");
  CHECK_FALSE(core::without_port({pc.board}, pc.at));  // it has its port
  const auto taken = core::without_port({}, pc.at);
  REQUIRE(taken);
  CHECK(taken->why == "unplugged");
  CHECK(
      taken->text ==
      "The braille program brltty has taken the USB serial chip 1a86:7523; run this once in a terminal, then pull the "
      "cable out and plug it in again");
  const std::string packaged = (pc.at.rules / "85-brltty.rules").string();
  const std::string own = (pc.at.own_rules / "85-brltty.rules").string();
  const std::string leave = "'\\|^ENV{PRODUCT}==\"1a86/7523/|s|^|#|' ";
  CHECK(taken->command ==
        "sed " + leave + packaged + " | sudo tee " + own +
            " >/dev/null && sudo udevadm control --reload && sudo systemctl stop brltty-udev.service");

  // the person's own copy of the rules counts, and is changed where it stands
  Computer::put(own, "#" + kTakes);
  CHECK_FALSE(core::without_port({}, pc.at));
  Computer::put(own, kTakes);
  CHECK(core::without_port({}, pc.at)->command.starts_with("sudo sed -i " + leave + own));
}

TEST_CASE("The braille line's command leaves every other line of the rules as it was") {
  Computer pc;
  const fs::path rules = pc.at.rules / "85-brltty.rules";
  const std::string other = "ENV{PRODUCT}==\"403/de58/*\", ENV{BRLTTY_BRAILLE_DRIVER}=\"hd\"\n";
  Computer::put(rules, other + kTakes);
  pc.plug("1-2", "1a86", "7523");
  pc.program("99", "brltty");
  const std::string command = core::without_port({}, pc.at)->command;
  // the part of it that needs no root, with its writing turned to a file of the test's
  const fs::path made = pc.root / "made";
  const std::string sed = command.substr(0, command.find(" | sudo tee "));
  REQUIRE(std::system((sed + " > " + made.string()).c_str()) == 0);
  std::ifstream in(made);
  CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == other + "#" + kTakes);
}
#endif

#ifdef __APPLE__
#include <unistd.h>

TEST_CASE("On a Mac a port without a right to it has its sentence and no command") {
  namespace fs = std::filesystem;
  namespace core = paperboat::core;
  const fs::path folder = paperboat::platform::new_temp_dir("pb-board-access-");
  const core::FoundBoard board{(folder / "cu.usbmodem1").string(), "1a86:7523", "USB serial (CH340)"};
  std::ofstream(board.path) << "";
  CHECK_FALSE(core::in_the_way(board));
  if (::geteuid() != 0) {
    fs::permissions(board.path, fs::perms::none);
    const auto found = core::in_the_way(board);
    REQUIRE(found);
    CHECK(found->why == "rights");
    CHECK(found->text == "Your account may not use " + board.path);
    CHECK(found->command.empty());
  }
  fs::remove_all(folder);
}
#endif
