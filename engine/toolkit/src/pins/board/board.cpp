// Board picture: the flow's board on the Board, with no ports, as the 3D view. The board's target file gives its drawing
// and where its pins are, and web/ draws it with which block has which pin; this is its definition.

#include <memory>

#include <nlohmann/json.hpp>

#include <paperboat/toolkit/registry.hpp>

namespace paperboat::toolkit::pins {
namespace {

// A monitor the run has nothing to do for, as the 3D view's.
class Picture final : public Block {
 public:
  Values step(const Context&, const Values&) override { return {}; }
  bool stateless() const override { return true; }
};

}  // namespace

void add_board(Registry& registry) {
  Template t;
  t.name = "pins/board";
  t.def = {
      .type = "board",
      .label = "Board picture",
      .kind = Kind::Monitor,
      .instrument = "board_picture",
      .description = "The board with its pins on the Board: which wire goes where, and how full it is.",
      // a board from above: its connector, its chip and a row of pins
      .view =
          {.compact = true,
           .icon = nlohmann::json::parse(
               R"({"w":1,"h":1,"g":[{"t":"rect","x":15,"y":20,"w":75,"h":60,"corner":"sm","stroke":"ink"},{"t":"rect","x":5,"y":30,"w":20,"h":15,"stroke":"ink","fill":"raised"},{"t":"rect","x":45,"y":55,"w":35,"h":10,"stroke":"ink","fill":"ink"},{"t":"line","p":[[40,25],[40,35]],"stroke":"signal"},{"t":"line","p":[[50,25],[50,35]],"stroke":"signal"},{"t":"line","p":[[60,25],[60,35]],"stroke":"signal"},{"t":"line","p":[[70,25],[70,35]],"stroke":"signal"},{"t":"line","p":[[80,25],[80,35]],"stroke":"signal"}]})")},
  };
  t.make = [](const Values&, const Config&) { return std::make_unique<Picture>(); };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::pins
