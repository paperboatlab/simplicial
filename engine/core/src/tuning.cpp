// tune.request: finds the loop around a PID in the flow, takes each of its blocks' linear model, and answers with the
// gains toolkit/pid_tuning.hpp finds for the plant and how the loop answers a step.

#include "pid_loop.hpp"
#include "paperboat/core/graph.hpp"
#include "paperboat/core/run.hpp"
#include "paperboat/core/station.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <paperboat/toolkit/descriptor.hpp>
#include <paperboat/toolkit/pid_tuning.hpp>
#include <paperboat/toolkit/plant_test.hpp>
#include <paperboat/toolkit/variables.hpp>

namespace paperboat::core {

using toolkit::LinearModel;
using toolkit::LoopError;
using Wires = std::map<PortRef, PortRef>;  // an input → the output feeding it

namespace {
std::string template_of(const Node& node) { return node.entry && node.entry->from ? node.entry->from->name : ""; }
}  // namespace

std::string name_of(const Node& node) { return node.def.label + " \"" + node.id + "\""; }

bool is_pid(const Node& node) { return template_of(node) == "continuous/pid"; }

std::set<std::string> reached(const Wires& wires, const std::vector<std::string>& from, const std::string& pid,
                              bool back) {
  std::set<std::string> seen;
  std::vector<std::string> next;
  const auto visit = [&](const std::string& id) {
    if (id != pid && seen.insert(id).second) next.push_back(id);
  };
  std::ranges::for_each(from, visit);
  while (!next.empty()) {
    const std::string at = next.back();
    next.pop_back();
    for (const auto& [to, source] : wires)
      if ((back ? to.first : source.first) == at) visit(back ? source.first : to.first);
  }
  return seen;
}

namespace {

std::vector<std::string> driven_by(const Wires& wires, const std::string& pid) {
  std::vector<std::string> out;
  for (const auto& [to, from] : wires)
    if (from.first == pid) out.push_back(to.first);
  return out;
}

// A block that gives its input back inside its limits: the loop is tuned as if it never got to them, as it is for the
// PID's own.
bool only_limits(const Node& node) {
  const std::string name = template_of(node);
  return name == "math/saturation" || name == "math/clamp" || name == "math/wrap_angle";
}

// A block without memory, by what it gives for some inputs; none when that isn't a constant plus a gain on each.
std::optional<LinearModel> by_steps(const Node& node, const std::vector<std::string>& inputs) {
  const toolkit::Context ctx{.t = 0, .dt = 0};
  const auto given = [&](const std::vector<double>& u) {
    toolkit::Values in;
    for (std::size_t i = 0; i < u.size(); ++i) in[inputs[i]] = u[i];
    return node.block->step(ctx, in);
  };
  const std::size_t m = inputs.size();
  const toolkit::Values rest = given(std::vector<double>(m, 0.0));
  LinearModel out{.inputs = inputs};
  for (const auto& port : node.def.outputs)
    if (const auto it = rest.find(port.id); it != rest.end()) {
      if (!std::holds_alternative<double>(it->second))
        throw LoopError(node.id, name_of(node) + " doesn't give a single number, and a loop is read number by number");
      out.outputs.push_back(port.id);
    }
  out.D.assign(out.outputs.size() * m, 0.0);
  const auto off = [&](const toolkit::Values& y, std::size_t i) {
    return toolkit::get_or(y, out.outputs[i]) - toolkit::get_or(rest, out.outputs[i]);
  };
  const auto linear = [&](const std::vector<double>& u) {
    const toolkit::Values y = given(u);
    for (std::size_t i = 0; i < out.outputs.size(); ++i) {
      double want = 0.0, size = std::abs(toolkit::get_or(rest, out.outputs[i]));
      for (std::size_t j = 0; j < m; ++j) want += out.D[i * m + j] * u[j], size += std::abs(out.D[i * m + j] * u[j]);
      if (!(std::abs(off(y, i) - want) <= 1e-9 * size)) return false;
    }
    return true;
  };
  for (std::size_t j = 0; j < m; ++j) {
    std::vector<double> u(m, 0.0);
    u[j] = 1.0;
    const toolkit::Values y = given(u);
    for (std::size_t i = 0; i < out.outputs.size(); ++i) out.D[i * m + j] = off(y, i);
  }
  for (const double size : {-1.0, 1e-3, 1e3})
    for (std::size_t j = 0; j <= m; ++j) {  // each alone, then all together
      std::vector<double> u(m, 0.0);
      for (std::size_t k = 0; k < m; ++k)
        if (k == j || j == m) u[k] = size * (1.0 + 0.37 * static_cast<double>(k));
      if (!linear(u)) return std::nullopt;
    }
  return out;
}

// A block's linear model, on its wired `inputs`; or why it has none, in words for the person who placed it.
toolkit::LoopBlock block_of(const Node& node, const std::vector<std::string>& inputs) {
  const auto no = [&](const std::string& why) { return LoopError(node.id, name_of(node) + " " + why); };
  if (node.object || (node.entry && node.entry->linked)) throw no("belongs to the station, which has no linear model");
  if (node.step) throw no("is a step of a Step flow, and a PID is tuned in a Signal flow");
  const auto through = [&](const std::string& from) {
    LinearModel m{.inputs = {from}};
    for (const auto& port : node.def.outputs) m.outputs.push_back(port.id);
    m.D.assign(m.outputs.size(), 1.0);
    return m;
  };
  if (node.commented) return {node.id, through(inputs.front())};
  if (!node.block) throw no("has no linear model, so the plant can't be read through it");
  if (node.lanes) throw no("works on several values at once, and a PID is tuned on one");
  if (only_limits(node)) return {node.id, through("u")};
  const std::string name = template_of(node);
  if (name == "continuous/transport_delay") {
    const double delay = toolkit::get_or(node.params, "delay");
    return {node.id, through("u"), std::max(delay, 0.0)};
  }
  const char* sampled = "is sampled, and the rest of the loop is continuous";
  for (const char* kind :
       {"discrete/zoh", "discrete/unit_delay", "discrete/discrete_integrator", "discrete/rate_transition"})
    if (name == kind) throw no(sampled);
  std::optional<LinearModel> model;
  try {
    model = node.block->linearize({});
    if (!model && node.block->stateless()) {
      model = by_steps(node, inputs);
      if (!model) throw no("is not linear: twice its input doesn't give twice its output");
    }
  } catch (const LoopError&) {
    throw;
  } catch (const std::exception& err) {
    throw no(std::string("can't be linearized: ") + err.what());
  }
  if (!model) throw no("has no linear model, so the plant can't be read through it");
  if (model->discrete) throw no(sampled);
  return {node.id, std::move(*model)};
}

// What a PID's loop is made of.
struct LoopFound {
  std::vector<toolkit::LoopBlock> blocks;
  Wires wires;                  // among them
  std::vector<PortRef> driven;  // their inputs that the PID feeds
};

std::vector<std::string> inputs_of(const Node& node, const std::set<PortRef>& wired) {
  std::vector<std::string> ports;
  for (const auto& port : node.def.inputs)
    if (wired.contains({node.id, port.id})) ports.push_back(port.id);
  return ports;
}

LoopError doesnt_close(const Node& pid) {
  return LoopError(pid.id, "What " + name_of(pid) + " drives doesn't come back to its error e");
}

LoopFound loop_around(const Graph& g, const std::set<PortRef>& wired, const Node& pid, const Comparison& compared) {
  LoopFound out;
  Wires wires = g.wires;
  for (const auto& input : compared.outer) wires.erase(input);  // an outer loop is open
  const auto after = reached(wires, driven_by(wires, pid.id), pid.id, false);
  const auto before = reached(wires, {compared.error.first}, pid.id, true);
  if (!after.contains(compared.error.first)) throw doesnt_close(pid);
  const auto inside = [&](const std::string& id) { return after.contains(id) && before.contains(id); };
  for (const auto& [to, from] : wires) {
    if (!inside(to.first)) continue;
    if (from.first == pid.id) out.driven.push_back(to);
    else if (inside(from.first)) out.wires.emplace(to, from);
  }
  // those with a memory first: one of them is the plant, and the better reason when several have no model
  for (const bool stateless : {false, true})
    for (const auto& [id, node] : g.nodes)
      if (inside(id) && (node.block && node.block->stateless()) == stateless)
        out.blocks.push_back(block_of(node, inputs_of(node, wired)));
  return out;
}

}  // namespace

// The comparison is the first block before e, going back, with more than one input. Of its inputs that the PID's output
// comes back to, those it adds are the set point an outer loop gives; those it takes away are measured.
Comparison comparison_of(const Graph& g, const std::set<PortRef>& wired, const Node& pid, bool closed) {
  const auto into = g.wires.find({pid.id, "e"});
  if (into == g.wires.end()) {
    if (wired.contains({pid.id, "e"})) throw doesnt_close(pid);
    throw LoopError(pid.id, "Nothing is wired into the error e of " + name_of(pid));
  }
  Comparison out{.error = into->second, .measured = into->second};
  const auto after = reached(g.wires, driven_by(g.wires, pid.id), pid.id, false);
  if (closed && !after.contains(out.error.first)) throw doesnt_close(pid);
  PortRef at = out.error;
  double so_far = 1.0;  // the gain from there to e
  for (std::set<std::string> been; been.insert(at.first).second;) {
    const Node& node = g.nodes.at(at.first);
    std::vector<std::string> ports = inputs_of(node, wired);
    if (only_limits(node)) std::erase_if(ports, [](const std::string& p) { return p != "u"; });
    if (ports.empty() || node.id == pid.id) break;
    std::vector<std::string> back;
    for (const auto& port : ports)
      if (const auto wire = g.wires.find({node.id, port}); wire != g.wires.end() && after.contains(wire->second.first))
        back.push_back(port);
    if (closed && back.empty()) break;
    const bool compares = ports.size() > 1;
    if (compares || (node.block && node.block->stateless())) {
      LinearModel m;
      try {
        m = block_of(node, ports).model;
      } catch (const LoopError&) {
        if (closed) throw;
        break;
      }
      const auto row = std::ranges::find(m.outputs, at.second) - m.outputs.begin();
      const auto gain = [&](const std::string& port) {
        const auto col = std::ranges::find(m.inputs, port) - m.inputs.begin();
        const auto k = static_cast<std::size_t>(row) * m.inputs.size() + static_cast<std::size_t>(col);
        return static_cast<std::size_t>(col) < m.inputs.size() && k < m.D.size() ? so_far * m.D[k] : 0.0;
      };
      const auto takes_away = [&](const std::string& port) { return gain(port) < 0; };
      if (compares) {
        // over a station's hardware no wire comes back: what is taken away is measured there
        const auto& among = back.empty() ? ports : back;
        const auto measured = std::ranges::find_if(among, takes_away);
        if (measured == among.end() && among.size() > 1) {
          if (!closed) break;
          throw LoopError(node.id, name_of(node) +
                                       " takes nothing away, so it doesn't say which of its inputs is measured "
                                       "and which is the set point: give the measured one the sign −");
        }
        const std::string from = measured == among.end() ? among.front() : *measured;
        const auto wire = g.wires.find({node.id, from});
        if (wire == g.wires.end()) break;
        out.measured = wire->second;
        if (gain(from) != 0.0) out.scale = std::abs(gain(from));
        for (const auto& port : ports) {
          const bool comes_back = std::ranges::find(back, port) != back.end();
          // whatever else is taken away over the hardware is part of what the PID sees of its plant
          if (port == from || (comes_back && !(gain(port) > 0)) ||
              (!closed && !comes_back && takes_away(port) && takes_away(from)))
            continue;
          out.set_points.push_back({{node.id, port}, gain(port)});
          if (comes_back) out.outer.push_back({node.id, port});
        }
        break;
      }
      if (gain(ports.front()) != 0.0) so_far = gain(ports.front());
    }
    const auto wire = g.wires.find({node.id, ports.front()});
    if (wire == g.wires.end()) break;
    at = wire->second;
  }
  return out;
}

namespace {

// The wires of a flow as it is saved.
Wires wires_of(const json& graph) {
  const auto end = [](const json& e, const char* at) {
    return PortRef{e.at(at).at(0).get<std::string>(), e.at(at).at(1).get<std::string>()};
  };
  Wires out;
  for (const auto& e : graph.value("edges", json::array())) out[end(e, "to")] = end(e, "from");
  return out;
}

// The blocks of `graph` that are `kept`, with the wires between them.
json part_of(const json& graph, const std::set<std::string>& kept) {
  json out = graph;
  out.erase("groups");  // a story runs its blocks at its time; their loop is the same
  out["nodes"] = json::array(), out["edges"] = json::array();
  for (const auto& n : graph.at("nodes"))
    if (kept.contains(n.at("id").get<std::string>())) out["nodes"].push_back(n);
  for (const auto& e : graph.value("edges", json::array()))
    if (kept.contains(e.at("to").at(0)) && kept.contains(e.at("from").at(0))) out["edges"].push_back(e);
  return out;
}

using Prepare = std::function<Graph(const json& part)>;

// Where the signal into an input goes, when only blocks without memory make it (a Constant, a Step, sums and gains of
// them): how far it jumps, or from 0 when it stays as it is, and where it ends. None for any other, a sine or a live
// input among them.
struct Comes {
  double jump = 0.0, to = 0.0;
};
std::optional<Comes> comes_to(const json& graph, const Wires& wires, const PortRef& input, const Prepare& prepare) {
  const auto wire = wires.find(input);
  if (wire == wires.end()) return std::nullopt;
  const auto before = reached(wires, {wire->second.first}, "", true);
  if (before.contains(input.first)) return std::nullopt;  // it comes from the loop
  try {
    const Graph g = prepare(part_of(graph, before));
    if (!g.loops.empty()) return std::nullopt;
    for (const auto& [id, node] : g.nodes)
      if (!node.block || !node.block->stateless() || node.object || node.lanes || node.commented) return std::nullopt;
    const auto value = [&](auto&& self, const PortRef& from, double t) -> double {
      const Node& node = g.nodes.at(from.first);
      toolkit::Values in;
      for (const auto& port : node.def.inputs)
        if (const auto it = g.wires.find({node.id, port.id}); it != g.wires.end())
          in[port.id] = self(self, it->second, t);
      return std::get<double>(node.block->step({.t = t, .dt = 0}, in).at(from.second));
    };
    const auto at = [&](double t) { return value(value, wire->second, t); };
    const double first = at(0), last = at(1e6);
    if (!std::isfinite(last) || last != at(1.7e7)) return std::nullopt;
    return Comes{.jump = last != first ? last - first : last, .to = last};
  } catch (const std::exception&) {  // a loop of its own, a text, a setting that is missing: the run says it
    return std::nullopt;
  }
}

// A curve that starts at `from`, to a millionth of how far it goes: a picture needs no more, and the message is a third as
// long.
json curve(const std::vector<double>& list, double scale = 1.0, double from = 0.0) {
  double most = 0.0;
  for (double v : list) most = std::max(most, std::abs(v / scale));
  const double digits = most > 0 ? std::floor(std::log10(most)) - 6.0 : 0.0, by = std::pow(10.0, std::abs(digits));
  json out = json::array();
  for (double v : list) {
    const double at = v / scale + from;
    out.push_back(most == 0 ? at : digits < 0 ? std::round(at * by) / by : std::round(at / by) * by);
  }
  return out;
}

// `scale`: the PID's error for one of what is measured. `rest`: what is measured, and what the PID gives, as it starts.
json loop_json(const toolkit::PidLoop& loop, double scale, const std::pair<double, double>& rest) {
  const auto number = [](double v) { return std::isfinite(v) ? json(v) : json(nullptr); };
  const toolkit::LoopNumbers& n = loop.numbers;
  return {{"gains", {{"kp", loop.gains.kp}, {"ki", loop.gains.ki}, {"kd", loop.gains.kd}}},
          {"stable", n.stable},
          {"crossover", number(n.crossover)},
          {"gain_margin", number(n.gain_margin)},
          {"phase_margin", number(n.phase_margin)},
          {"rise_time", number(n.rise_time)},
          {"overshoot", number(n.overshoot)},
          {"settling_time", number(n.settling_time)},
          {"drop", number(n.drop / scale)},
          {"y", curve(loop.y, scale, rest.first)},
          {"u", curve(loop.u, 1.0, rest.second)}};
}

}  // namespace

json tune(const json& msg, const Station& cfg, const json& station, const json& variables) {
  const std::string id = msg.value("pid", "");
  json out = {{"type", "tune.result"}, {"id", msg.value("id", "")}, {"pid", id}};
  bool measurable = false;  // what a run needs to measure the plant (Measuring): a PID in a Signal flow, e wired
  try {
    const auto& catalog = *cfg.catalog;
    json graph = msg.value("graph", json{{"nodes", json::array()}});
    const toolkit::Variables vars(msg.contains("variables") ? msg.at("variables") : variables);
    StationObjects objects;
    const auto make_objects = [&] {
      if (objects.empty()) objects = make_station(toolkit::resolve_station(station, catalog, vars), catalog);
    };
    // A loop may close through a station's pins: the wires of that are followed too.
    if (std::ranges::any_of(graph.at("nodes"), [&](const json& n) {
          const auto* entry = catalog.find(n.value("type", ""));
          return (entry && entry->linked) || pin_block_of(n, catalog).has_value();
        })) {
      make_objects();
      if (auto joined = with_pin_blocks(graph, catalog, objects)) graph = std::move(*joined);
    }
    const Prepare prepare = [&](const json& part) {
      const bool of_station = std::ranges::any_of(part.at("nodes"), [&](const json& n) {
        const auto* entry = catalog.find(n.value("type", ""));
        return entry && entry->linked;
      });
      if (of_station) make_objects();
      return prepare_graph(toolkit::resolve_graph(part, catalog, vars), catalog, objects, false);
    };

    // Its plant as it was measured (tune.measured), or as the wires have it: then only the blocks a loop around the PID
    // can be in are made. The way back of a measured one may be the station's hardware.
    const bool given = msg.contains("plant");
    const Wires wires = wires_of(graph);
    std::vector<std::string> into;
    std::set<PortRef> wired;
    for (const auto& [to, from] : wires) {
      wired.insert(to);
      if (to.first == id) into.push_back(from.first);
    }
    std::set<std::string> kept = reached(wires, into, id, true);
    if (!given)
      std::erase_if(kept, [after = reached(wires, driven_by(wires, id), id, false)](const std::string& node) {
        return !after.contains(node);
      });
    kept.insert(id);
    const Graph g = prepare(part_of(graph, kept));
    const auto found = g.nodes.find(id);
    if (found == g.nodes.end() || !is_pid(found->second))
      throw LoopError(id, "There is no PID \"" + id + "\" in this flow");
    const Node& pid = found->second;
    if (pid.commented) throw LoopError(id, name_of(pid) + " is commented out");
    if (pid.lanes) throw LoopError(id, name_of(pid) + " works on several errors at once, and a PID is tuned on one");
    measurable = wired.contains({id, "e"}) && graph.value("flow", "") != "step" && !g.has_steps &&
                 dynamic_cast<toolkit::HoldsOutput*>(pid.block.get());

    const Comparison compared = comparison_of(g, wired, pid, !given);
    const toolkit::LoopPlant plant = [&]() -> toolkit::LoopPlant {
      if (given) {
        const json& p = msg.at("plant");
        return toolkit::made_plant(p.at("num").get<std::vector<double>>(), p.at("den").get<std::vector<double>>(),
                                   p.value("delay", 0.0));
      }
      const LoopFound loop = loop_around(g, wired, pid, compared);
      try {
        return toolkit::loop_plant(loop.blocks, loop.wires, loop.driven, compared.error);
      } catch (const LoopError& err) {
        throw LoopError(err.block, name_of(g.nodes.at(err.block)) + ": " + err.what());
      }
    }();
    out["plant"] = {{"num", plant.num}, {"den", plant.den}, {"delay", plant.delay}};
    out["measured"] = {compared.measured.first, compared.measured.second};

    // the gains it has: its settings, or what a wire brings with external_gains, when that is one number
    std::optional<toolkit::PidGains> now = toolkit::PidGains{};
    for (const auto& [name, gain] : {std::pair{"kp", &toolkit::PidGains::kp}, std::pair{"ki", &toolkit::PidGains::ki},
                                     std::pair{"kd", &toolkit::PidGains::kd}}) {
      std::optional<double> value = toolkit::get_or(pid.params, name);
      if (wired.contains({id, name})) {
        const auto comes = comes_to(graph, wires, {id, name}, prepare);
        value = comes ? std::optional(comes->to) : std::nullopt;
      }
      if (now && value) (*now).*gain = *value;
      else now.reset();
    }
    const auto set = [&](const char* name) { return toolkit::get_or(pid.params, name); };
    toolkit::PidSettings settings{.n = set("n"), .u_min = set("u_min"), .u_max = set("u_max"), .kt = set("kt")};
    if (const auto it = pid.text.find("anti_windup"); it != pid.text.end()) settings.anti_windup = it->second;
    // a measured plant's answers start from where it stood, so the limits are as far away as they were there
    std::pair<double, double> rest{0.0, 0.0};
    if (given) rest = {msg.at("plant").value("around", 0.0), msg.at("plant").value("held", 0.0)};
    settings.u_min -= rest.second, settings.u_max -= rest.second;

    toolkit::PidAsk ask{.phase_margin = msg.value("phase_margin", 60.0)};
    const bool has_ki = !now || now->ki != 0, has_kd = now ? now->kd != 0 : wired.contains({id, "kd"});
    const std::string kind = msg.value("kind", !has_kd ? "PI" : has_ki ? "PID" : "PD");
    ask.kind = kind == "PID" ? toolkit::PidKind::PID : kind == "PD" ? toolkit::PidKind::PD : toolkit::PidKind::PI;
    if (msg.contains("crossover")) ask.crossover = msg.at("crossover").get<double>();
    if (given && msg.at("plant").contains("speed")) ask.otherwise = msg.at("plant").at("speed").get<double>();
    // The flow's own jump, from rest. Where a measured plant stood, that jump is over: a quarter of the way it had come,
    // as its model is known only near there.
    const bool from_rest = !given || !msg.at("plant").contains("held");
    if (from_rest && compared.outer.empty() && !compared.set_points.empty()) {
      ask.step = 0.0;
      for (const auto& [input, gain] : compared.set_points) {
        const auto comes = comes_to(graph, wires, input, prepare);
        if (!comes) {
          ask.step.reset();
          break;
        }
        *ask.step += gain * comes->jump;
      }
    }
    if (!from_rest) ask.about = std::abs(rest.first * compared.scale) / 4.0;
    out["kind"] = kind;
    const toolkit::PidTuning tuning = toolkit::tune_pid(plant, now, settings, ask);
    out["step"] = tuning.step / compared.scale, out["load"] = tuning.load, out["load_at"] = tuning.load_at;
    out["t"] = curve(tuning.t);
    if (tuning.now) out["now"] = loop_json(*tuning.now, compared.scale, rest);
    if (tuning.tuned) out["new"] = loop_json(*tuning.tuned, compared.scale, rest);
    else out["error"] = tuning.why;
  } catch (const LoopError& err) {
    out["error"] = err.what();
    out["block"] = err.block;
  } catch (const std::exception& err) {
    out["error"] = err.what();
  }
  if (measurable && !out.contains("plant")) out["measurable"] = true;
  return out;
}

}  // namespace paperboat::core
