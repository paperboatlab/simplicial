// A station whose object writes to stdout by itself while it runs, as an FMU's runtime does
// (#254): `--run` must still print only the protocol's JSON lines (station_test.cpp).
#include <cstdio>
#include <iostream>

#include <paperboat/sdk.hpp>

#if !defined(_WIN32)
#include <unistd.h>
#endif

namespace tk = paperboat::toolkit;

namespace {

struct Chatty final : tk::StationObject {
  explicit Chatty(const tk::Values&) { std::printf("LOG_SOLVER | info | made\n"); }
  tk::Values read() const override { return {{"t", t}}; }
  void step(const tk::Context& ctx, const tk::Values&) override {
    t = ctx.t + ctx.dt;
    std::printf("LOG_SOLVER | info | CVODE at t = %g\n", t);  // C's stdout
    std::cout << "a C++ library's line" << std::endl;          // C++'s
#if !defined(_WIN32)
    const char raw[] = "a raw write to descriptor 1\n";  // no stream at all
    if (::write(1, raw, sizeof raw - 1) < 0) std::perror("write");
#endif
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
  double t = 0;
};

}  // namespace

int main(int argc, char** argv) {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    r.add(tk::define_object<Chatty>("chatty", {.type = "chatty", .label = "Chatty", .role = "body", .props = {}, .links = {},
                                               .block = tk::BlockDef{.type = "chatty", .label = "Chatty", .kind = tk::Kind::Source, .outputs = {{"t"}}}}));
    return r;
  }();
  static const paperboat::Catalog catalog = paperboat::load_descriptor(R"(domain = "chatty"
import = ["base", "board"]
[station]
objects = [{ id = "chatty-1", type = "chatty" }]
[graph]
nodes = [{ id = "chatty-1", type = "chatty", pos = [0, 0] }, { id = "show", type = "display", pos = [300, 0] }]
edges = [{ from = ["chatty-1", "t"], to = ["show", "in"] }]
)", registry);
  return paperboat::main({.engine = "chatty-station", .catalog = &catalog, .run = {.dt = 0.01, .duration = 0.05}}, argc, argv, 8783);
}
