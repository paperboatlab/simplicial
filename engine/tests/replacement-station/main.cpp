// The desktop package-replacement e2e's station (web/e2e/desktopPackageReplacement.test.ts): x' = u − k·x, with k from
// the descriptor's object props, the one thing a re-export of the package changes. A .pst of a C++ station starts in
// Paperboat's station host as `host --module <module> --descriptor <descriptor> --port N`; this program takes that same
// command line, so the e2e runs the real start (unpack, digest, record) with a station built from source here.
// A `mesh` among the props is a file beside the descriptor, a metre in 1000 of its numbers (web/e2e/meshFiles.test.ts).
// A descriptor of the domain "rigs" may have the object "motor_rig", the rig of engine/tests/motor_rig.hpp, which
// web/e2e/flowOnStation.test.ts uses (a check before the start takes a type quoted in the sources as the station's own).
#include <paperboat/sdk.hpp>

#include "../motor_rig.hpp"

#include <span>
#include <string>
#include <vector>

namespace {

class Tiny final : public paperboat::NumericModel {
 public:
  explicit Tiny(const paperboat::Values& props)
      : NumericModel({0.0}), k_(paperboat::get_or(props, "k", 1.0)), mesh_(paperboat::get_text(props, "mesh")) {}

  void derivatives_into(double, std::span<const double> x, std::span<const double> u,
                        std::span<double> dx) const override {
    dx[0] = u[0] - k_ * x[0];
  }
  void outputs_into(double, std::span<const double> x, std::span<const double>, std::span<double> y) const override {
    y[0] = x[0];
  }
  std::vector<paperboat::toolkit::StateDef> states() const override { return {{.id = "y"}}; }
  std::vector<paperboat::Entity> entities(const std::string& id, double z) const override {
    if (mesh_.empty()) return {};
    return {paperboat::toolkit::scene::mesh_file(id + "/mesh", mesh_, {0, 0, z}, 0.001)};
  }

 private:
  double k_;
  std::string mesh_;
};

void add_tiny(paperboat::Registry& registry) {
  registry.add(paperboat::define_object<Tiny>(
      "tiny",
      {.type = "tiny",
       .label = "Tiny",
       .props = {{.id = "k", .default_value = 1.0}, {.id = "mesh", .type = "text"}, {.id = "held", .type = "boolean"}},
       .block = paperboat::BlockDef{.type = "tiny",
                                    .label = "Tiny",
                                    .kind = paperboat::Kind::Source,
                                    .inputs = {{.id = "u"}},
                                    .outputs = {{.id = "y"}}}}));
}

}  // namespace

int main(int argc, char** argv) {
  // The host's own options: the module is not read (this program is the station), the descriptor is the package's.
  std::string descriptor = PAPERBOAT_DESCRIPTOR;
  std::vector<char*> rest = {argv[0]};
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--module" && i + 1 < argc) ++i;
    else if (arg == "--descriptor" && i + 1 < argc) descriptor = argv[++i];
    else rest.push_back(argv[i]);
  }
  static const paperboat::Registry registry = [] {
    paperboat::Registry r = paperboat::builtins();
    add_tiny(r);
    motor_rig::add(r);
    return r;
  }();
  const paperboat::Catalog catalog = paperboat::load_descriptor_file(descriptor, registry);
  return paperboat::main({.engine = "tiny", .catalog = &catalog, .run = {.dt = 0.01, .duration = 1.0}},
                         static_cast<int>(rest.size()), rest.data(), 8791);
}
