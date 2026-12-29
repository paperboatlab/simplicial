#include <paperboat/board_run/board_session.hpp>
#include <paperboat/sdk.hpp>

#include "scratchpad.hpp"

int main(int argc, char** argv) {
  paperboat::core::use_boards();  // its flows can run on a board plugged into this computer
  // 51301 is the engine's default station port, so the web app's default URL points here.
  return paperboat::core::main(paperboat::scratchpad::station(), argc, argv, 51301);
}
