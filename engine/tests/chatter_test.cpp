// What chatters and what doesn't (#114): a periodic event goes on however late in a run and however fast; a ball coming
// to rest and a state held on a switching surface are still taken at each step's end.
#include <cmath>
#include <limits>
#include <span>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "paperboat/core/run.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;

namespace {

// Each model below is at rest until the time `at`, as one that has run that long: its first event starts it.
// Periodic: `count` events, one every `period` s. It gives how many it took.
struct Periodic final : tk::NumericModel {
  explicit Periodic(const tk::Values& p)
      : NumericModel({0.0}, ""),
        at(tk::get_or(p, "at", 0)),
        period(tk::get_or(p, "period", 1)),
        count(tk::get_or(p, "count", 0)) {
    discrete() = {0.0, at};  // events taken, the next one's time
  }
  void derivatives_into(double, std::span<const double>, std::span<const double>, std::span<double> dx) const override {
    dx[0] = 0;
  }
  std::size_t event_count() const override { return 1; }
  void events_into(double t, std::span<const double>, std::span<const double>, std::span<double> g) const override {
    g[0] = d()[0] < count ? t - d()[1] : -1.0;
  }
  void take_event(std::size_t, double, std::span<double>, std::span<const double>) override {
    discrete()[0] += 1;
    discrete()[1] = at + discrete()[0] * period;
  }
  void outputs_into(double, std::span<const double>, std::span<const double>, std::span<double> y) const override {
    y[0] = d()[0];
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
  double at, period, count;
};

// A ball that starts to fall from 1 mm at `at` and keeps half its speed at each bounce: it comes to rest 43 ms on.
struct Ball final : tk::NumericModel {
  explicit Ball(const tk::Values& p) : NumericModel({1e-3, 0.0}, ""), at(tk::get_or(p, "at", 0)) {
    discrete() = {0.0};  // whether it falls
  }
  void derivatives_into(double, std::span<const double> x, std::span<const double>,
                        std::span<double> dx) const override {
    dx[0] = d()[0] > 0 ? x[1] : 0;
    dx[1] = d()[0] > 0 ? -9.81 : 0;
  }
  std::size_t event_count() const override { return 2; }
  void events_into(double t, std::span<const double> x, std::span<const double>, std::span<double> g) const override {
    g[0] = d()[0] > 0 ? 1.0 : t - at;
    g[1] = x[0];
  }
  void take_event(std::size_t which, double, std::span<double> x, std::span<const double>) override {
    if (which == 0) {
      discrete()[0] = 1;
    } else if (x[1] < 0) {
      x[0] = 0;
      x[1] *= -0.5;
    }
  }
  void outputs_into(double, std::span<const double> x, std::span<const double>, std::span<double> y) const override {
    y[0] = x[0];
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
  double at;
};

// From `at`, x' = −1 above zero and +0.7 below it, from 1 ms: it reaches zero and is held there.
struct Sliding final : tk::NumericModel {
  explicit Sliding(const tk::Values& p) : NumericModel({1e-3}, ""), at(tk::get_or(p, "at", 0)) {
    discrete() = {0.0};  // 0: at rest; else the side it takes itself to be on
  }
  void derivatives_into(double, std::span<const double>, std::span<const double>, std::span<double> dx) const override {
    dx[0] = d()[0] > 0 ? -1.0 : d()[0] < 0 ? 0.7 : 0.0;
  }
  std::size_t event_count() const override { return 2; }
  void events_into(double t, std::span<const double> x, std::span<const double>, std::span<double> g) const override {
    g[0] = d()[0] != 0 ? 1.0 : t - at;
    g[1] = x[0];
  }
  void take_event(std::size_t which, double, std::span<double>, std::span<const double>) override {
    discrete()[0] = which == 0 ? 1.0 : -d()[0];
  }
  void outputs_into(double, std::span<const double> x, std::span<const double>, std::span<double> y) const override {
    y[0] = x[0];
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
  double at;
};

template <class M>
void add(tk::Registry& r, const std::string& type) {
  r.add(tk::define_object<M>(
      "rig", {.type = type,
              .label = type,
              .props = {{.id = "at", .default_value = 0},
                        {.id = "period", .default_value = 1},
                        {.id = "count", .default_value = 0}},
              .block = tk::BlockDef{.type = type, .label = type, .kind = tk::Kind::Source, .outputs = {{"y"}}}}));
}

const tk::Catalog& catalog() {
  static const tk::Registry registry = [] {
    tk::Registry r = rig::registry();
    add<Periodic>(r, "periodic");
    add<Ball>(r, "falling");
    add<Sliding>(r, "sliding");
    return r;
  }();
  static const tk::Catalog c =
      tk::load_descriptor("domain = \"rig\"\nimport = [\"base\", \"math\", \"signal\", \"board\"]\n", registry);
  return c;
}

struct Ran {
  double last = std::numeric_limits<double>::quiet_NaN();  // the object's output at the end
  std::vector<std::string> chattered;  // the run's warnings of it
};

// A run of the object for a tenth past `at`, its clock stepping a tenth of `at`: the eleventh step holds its events.
Ran run(const std::string& type, const json& props) {
  const double at = props.value("at", 0.0);
  const core::Station spec{
      .engine = "test", .catalog = &catalog(), .run = {.dt = at / 10, .duration = at * 1.1, .real_time = false}};
  const json station = {{"objects", {{{"id", "o"}, {"type", type}, {"props", props}}}}};
  const json graph = {{"nodes", {{{"id", "o"}, {"type", type}}, {{"id", "g"}, {"type", "graph"}}}},
                      {"edges", {{{"from", {"o", "y"}}, {"to", {"g", "in"}}}}}};
  Ran out;
  REQUIRE(core::run("r", graph, station, spec,
                    [&](const json& m) {
                      if (m["type"] == "signal") out.last = m["v"].get<double>();
                      const auto text = m.value("text", "");
                      if (m["type"] == "log" && text.find("chatters at") != std::string::npos)
                        out.chattered.push_back(text);
                    },
                    nullptr, {}, {{"solver", "rk4"}}) == "done");
  return out;
}

}  // namespace

TEST_CASE("chatter: a periodic event goes on, however late in a run and however fast (#114)") {
  for (const double at : {1e3, 1e5, 1e6})
    for (const double hz : {490.0, 980.0, 20000.0}) {
      INFO(hz << " Hz from t = " << at << " s");
      const auto ran = run("periodic", {{"at", at}, {"period", 1 / hz}, {"count", 200}});
      CHECK(ran.last == 200);
      CHECK(ran.chattered.empty());
    }
}

TEST_CASE("chatter: a ball coming to rest and a state held on its switching surface, late in a run too (#114)") {
  for (const double at : {1.0, 1e3, 1e6})
    for (const std::string type : {"falling", "sliding"}) {
      INFO(type << " from t = " << at << " s");
      const auto ran = run(type, {{"at", at}});
      REQUIRE(!ran.chattered.empty());
      // where it comes to rest, or is first held: within 0.1 s of its start
      const auto when = ran.chattered.front();
      const double t = std::stod(when.substr(when.find("chatters at ") + 12));
      CHECK(t >= at);
      CHECK(t <= at + 0.1);
    }
}
