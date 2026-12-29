// continuous/state_space: x' = A x + B u, y = C x + D u (s) or
// x[k+1] = A x + B u, y = C x + D u (z).

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "common.hpp"
#include "continuous/compact.hpp"
#include "continuous/lti.hpp"
#include "continuous/matrix.hpp"
#include "paperboat/toolkit/code.hpp"
#include "paperboat/toolkit/solve.hpp"
#include "paperboat/toolkit/number.hpp"

namespace paperboat::toolkit::continuous {
namespace {

class StateSpaceBlock : public Block {
 public:
  StateSpaceBlock(StateSpace model, Vector x0, std::string domain)
      : model_(std::move(model)), domain_(std::move(domain)), x_(std::move(x0)) {
    if (domain_ == "s") solver_ = solve::make();
  }

  // Continuous form (#108, #126): in s, x is the run's to integrate, at its solver's minor steps;
  // step() then gives y and x at it. Without feedthrough (D = 0) a loop may pass through it.
  std::size_t states() const override { return domain_ == "s" ? model_.n : 0; }
  void integrated() override { integrated_ = true; }
  std::vector<double> state() const override { return x_; }
  void set_state(const std::vector<double>& x) override { x_ = x; }
  std::vector<double> derivatives(const Context&, const Values& in) const override { return rate(x_, input(in)); }
  bool feedthrough() const override {
    return std::ranges::any_of(model_.D.values, [](double d) { return d != 0; });
  }
  Values outputs() const override { return {{"y", y(x_, Vector(model_.m, 0.0))}, {"x", x_}}; }

  Values step(const Context& ctx, const Values& in) override {
    const Vector u = input(in);
    Values out = {{"y", y(x_, u)}, {"x", x_}};  // at this step's time, before x is advanced
    if (integrated_ || model_.n == 0) return out;
    if (domain_ == "z") {
      x_ = rate(x_, u);
    } else {  // nothing integrates it (a host that steps it itself): the run's solver, over the step, its input held
      if (u != held_) solver_->restart();  // what it carries is for the input it had
      held_ = u;
      solve::State state = x_;
      solver_->step(state, ctx.t, ctx.dt, [&](double, const solve::State& x) { return rate(x, u); });
      x_ = std::move(state);
    }
    return out;
  }

  // Vector ports as channels: u#0…, y#0… then x#0… (x as itself).
  std::optional<LinearModel> linearize(const Values&) const override {
    const std::size_t n = model_.n, m = model_.m, p = model_.p;
    LinearModel out{.states = n, .A = model_.A.values, .B = model_.B.values};
    for (std::size_t k = 0; k < m; ++k) out.inputs.push_back("u#" + integer_text(k));
    for (std::size_t k = 0; k < p; ++k) out.outputs.push_back("y#" + integer_text(k));
    for (std::size_t k = 0; k < n; ++k) out.outputs.push_back("x#" + integer_text(k));
    out.C = model_.C.values;
    out.D = model_.D.values;
    for (std::size_t k = 0; k < n; ++k) {
      for (std::size_t c = 0; c < n; ++c) out.C.push_back(c == k ? 1.0 : 0.0);
      for (std::size_t c = 0; c < m; ++c) out.D.push_back(0.0);
    }
    out.discrete = domain_ == "z";
    return out;
  }

 private:
  Vector input(const Values& in) const {
    Vector u = as_vector(in, "u");
    if (u.empty()) u.assign(model_.m, 0.0);  // an unconnected input reads as zeros
    if (u.size() != model_.m)
      throw std::invalid_argument("u: expected " + integer_text(model_.m) + " values, got " + integer_text(u.size()));
    return u;
  }

  solve::State rate(const solve::State& x, const Vector& u) const {  // A x + B u: x' in s, the next x in z
    solve::State dx(model_.n, 0.0);
    for (std::size_t r = 0; r < model_.n; ++r) {
      for (std::size_t c = 0; c < model_.n; ++c) dx[r] += model_.A(r, c) * x[c];
      for (std::size_t c = 0; c < model_.m; ++c) dx[r] += model_.B(r, c) * u[c];
    }
    return dx;
  }

  // a number where there is one output, else a list (rows_from)
  Value y(const Vector& x, const Vector& u) const {
    Vector all = output(x, u);
    if (all.size() == 1) return all.front();
    return all;
  }

  Vector output(const Vector& x, const Vector& u) const {
    Vector y(model_.p, 0.0);
    for (std::size_t r = 0; r < model_.p; ++r) {
      for (std::size_t c = 0; c < model_.n; ++c) y[r] += model_.C(r, c) * x[c];
      for (std::size_t c = 0; c < model_.m; ++c) y[r] += model_.D(r, c) * u[c];
    }
    return y;
  }

  StateSpace model_;
  std::string domain_;
  solve::State x_;
  std::unique_ptr<solve::Solver> solver_;
  Vector held_;  // the input it last held
  bool integrated_ = false;  // the run integrates x (integrated())
};

// In z in the program, as step() has it: y = C x + D u, then the next x = A x + B u. A state is written where it stands
// unless a later row reads what it was.
void z_state_code(Code& c, const StateSpace& model, const Vector& x0) {
  const std::size_t n = model.n;
  std::vector<std::string> x;
  for (std::size_t i = 0; i < n; ++i) x.push_back(c.object("float", literal(x0[i])));
  const std::string u = c.in("u");
  std::string y;
  for (std::size_t i = 0; i < n; ++i) add_term(y, model.C(0, i), x[i]);
  add_term(y, model.D(0, 0), u);
  c.out("y", y.empty() ? "0.0f" : y);
  std::vector<std::string> moves, kept_aside;
  for (std::size_t i = 0; i < n; ++i) {
    std::string next;
    add_term(next, model.B(i, 0), u);
    for (std::size_t j = 0; j < n; ++j) add_term(next, model.A(i, j), x[j]);
    if (next.empty()) next = "0.0f";
    if (next == x[i]) continue;  // it stays as it is
    bool read_later = false;
    for (std::size_t r = i + 1; r < n; ++r) read_later = read_later || model.A(r, i) != 0;
    if (!read_later) {
      moves.push_back(x[i] + " = " + next + ";");
    } else {  // no name of the flow's ends in _
      moves.push_back("const float " + x[i] + "_next_ = " + next + ";");
      kept_aside.push_back(x[i] + " = " + x[i] + "_next_;");
    }
  }
  moves.insert(moves.end(), kept_aside.begin(), kept_aside.end());
  after_moves(c, moves, !kept_aside.empty());
}

}  // namespace

void add_state_space(Registry& registry) {
  auto state_space = make_template(
      "continuous", "state_space", "State space", {"u"}, {"y", "x"},
      {{.id = "A", .type = "matrix", .default_text = "0"},
       {.id = "B", .type = "matrix", .default_text = "1"},
       {.id = "C", .type = "matrix", .default_text = "1"},
       {.id = "D", .type = "matrix", .default_text = "0"},
       {.id = "x0", .type = "matrix", .default_text = ""},
       {.id = "domain", .type = "enum", .default_text = "s", .options = {"s", "z"}}},
      [](const Values& p, const Config& c) {
        StateSpace model = parse_state_space(p, c);
        Vector x0 = parse_initial_state(p, c, model.n);
        return std::make_unique<StateSpaceBlock>(std::move(model), std::move(x0),
                                                 enum_text(p, c, "domain", {"s", "z"}, "s"));
      },
      "A state-space model: x' = A x + B u and y = C x + D u for s, or x[k+1] = A x + B u and "
      "y = C x + D u for z. A is n x n, B n x m, C p x n, D p x m, and x0 is the initial state.");
  state_space.def.inputs = {{.id = "u", .type = "signal", .broadcast = true}};  // a list, or a number for one input
  state_space.def.outputs = {{.id = "y", .type = "signal", .broadcast = true}, numbers_port("x")};
  state_space.def.rows_from = "C";  // y is a number with one output, else a list
  state_space.def.flows = {"signal"};
  state_space.def.elementwise = false;
  state_space.def.feedthrough = true;
  state_space.def.gone_params = {"solver"};  // up to 0.15, a solver of its own
  state_space.code = [](Code& c) {
    const bool z = c.choice("domain") != 0;
    const StateSpace model = parse_state_space(c.params(), c.config());
    if (model.m != 1 || model.p != 1)
      throw std::invalid_argument("takes more than one input or gives more than one output, which a program can't yet");
    const Vector x0 = parse_initial_state(c.params(), c.config(), model.n);
    if (z) return z_state_code(c, model, x0);
    std::vector<std::string> x;
    for (std::size_t i = 0; i < model.n; ++i) {
      x.push_back(c.state(i));
      if (x0[i] != 0) c.state_starts(i, literal(x0[i]));
    }
    linear_code(c, model.A.values, model.B.values, model.C.values, model.D.values[0], x);
  };
  apply_compact_view(state_space);
  registry.add(std::move(state_space));
}

}  // namespace paperboat::toolkit::continuous
