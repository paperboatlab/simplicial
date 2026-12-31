#include "paperboat/core/graph.hpp"

#include <algorithm>
#include <filesystem>
#include <set>
#include <paperboat/toolkit/model.hpp>
#include <paperboat/toolkit/number.hpp>

namespace paperboat::core {

namespace {
std::vector<std::string> ids_of(const std::vector<toolkit::PortDef>& ports) {
  std::vector<std::string> out;
  out.reserve(ports.size());
  for (const auto& p : ports) out.push_back(p.id);
  return out;
}

// A numeric Model's inputs or outputs: its linked block's ports, then those its object declares and the block doesn't
// have (the block is in a form with fewer). Such an input reads 0, and such an output goes nowhere.
std::vector<std::string> ids_of(const std::vector<toolkit::PortDef>& ports,
                                const std::vector<toolkit::PortDef>& declared) {
  auto out = ids_of(ports);
  for (const auto& p : declared)
    if (std::ranges::find(out, p.id) == out.end()) out.push_back(p.id);
  return out;
}

// A numeric block's ports as the node's BlockDef has them (a Sum's as its signs make them); others as they are.
std::unique_ptr<toolkit::Block> with_ports(std::unique_ptr<toolkit::Block> block, const toolkit::BlockDef& def) {
  if (auto* numeric = dynamic_cast<toolkit::NumericBlock*>(block.get()))
    numeric->set_ports(ids_of(def.inputs), ids_of(def.outputs));
  return block;
}
}  // namespace

namespace {

const toolkit::PortDef& port_def(const Node& node, const std::string& port, bool output) {
  const auto& ports = output ? node.def.outputs : node.def.inputs;
  auto it = std::ranges::find(ports, port, &toolkit::PortDef::id);
  if (it == ports.end())
    throw GraphError(
        node.id, node.id + " (" + node.def.type + ") has no " + (output ? "output" : "input") + " \"" + port + "\"");
  return *it;
}

}  // namespace

namespace {

// Sort `ids` so each comes after the ones it depends on. Blocks that wait for each other (an
// algebraic loop: a cycle of wires through blocks with feedthrough) run together, as a Loop
// of `g`: when no block is ready, the lowest such cycle is torn open at a block (its inputs
// from the cycle become unknowns the run solves for) until its blocks have an order.
std::vector<std::string> sorted(const std::vector<std::string>& ids,
                                std::map<std::string, std::vector<std::string>>& deps, Graph& g) {
  std::vector<std::string> order;
  std::set<std::string> done;
  // ponytail: O(n^3) cycle search, fine for hand-drawn graphs; Tarjan if graphs get large.
  const auto reach = [&](const std::string& from) {  // the blocks not done that `from` waits for
    std::set<std::string> seen;
    std::vector<std::string> todo{from};
    while (!todo.empty()) {
      const auto id = todo.back();
      todo.pop_back();
      for (const auto& d : deps[id])
        if (!done.contains(d) && seen.insert(d).second) todo.push_back(d);
    }
    return seen;
  };
  while (order.size() < ids.size()) {
    std::vector<std::string> ready;
    for (const auto& id : ids) {
      if (done.contains(id)) continue;
      if (std::ranges::all_of(deps[id], [&](const std::string& d) { return done.contains(d); })) ready.push_back(id);
    }
    if (ready.empty()) {
      // Each block left waits for a cycle. Go down to a cycle that waits for no other.
      std::string v = *std::ranges::find_if(ids, [&](const std::string& id) { return !done.contains(id); });
      auto cycle = reach(v);
      for (auto lower = cycle.begin(); lower != cycle.end();) {
        if (reach(*lower).contains(v)) {
          ++lower;
        } else {
          v = *lower;
          cycle = reach(v);
          lower = cycle.begin();
        }
      }
      Loop loop;
      for (std::size_t left = cycle.size(); left > 0;) {
        auto next = std::ranges::find_if(ids, [&](const std::string& id) {
          return cycle.contains(id) && !done.contains(id) &&
                 std::ranges::all_of(deps[id], [&](const std::string& d) { return done.contains(d); });
        });
        if (next == ids.end()) {  // tear the first block left: what feeds it from the cycle is unknown
          next = std::ranges::find_if(ids,
                                      [&](const std::string& id) { return cycle.contains(id) && !done.contains(id); });
          for (const auto& [to, from] : g.wires)
            if (to.first == *next && cycle.contains(from.first) && !done.contains(from.first) &&
                std::ranges::find(loop.torn, from) == loop.torn.end())
              loop.torn.push_back(from);
        }
        done.insert(*next);
        order.push_back(*next);
        loop.blocks.push_back(*next);
        g.nodes.at(*next).in_loop = true;
        --left;
      }
      g.loops[loop.blocks.front()] = std::move(loop);
      continue;
    }
    for (const auto& id : ready) {
      done.insert(id);
      order.push_back(id);
    }
  }
  return order;
}

// What an output carries, for an elementwise block it feeds: a vector or numbers.
struct Shape {
  bool vector = false;
  std::size_t n = 0;  // 0: a length known only at run time
  std::vector<toolkit::VectorComponent> components = {};
  std::string port = {};  // the input it came in by ("" for a block's own outputs)
};

// Elementwise blocks fed a vector (#164), straight or through other elementwise blocks, run
// as lanes: how many, from the wires alone, so a block without feedthrough (an integrator)
// in a loop knows its length before its first step. Lengths only grow from "numbers" to a
// vector of N, so this ends. Two vectors of different lengths into one block fail here.
void lift_elementwise(Graph& g, const json& edges) {
  std::map<std::string, Shape> shapes;
  for (const auto& [id, node] : g.nodes)
    if (node.def.elementwise && node.block) shapes[id] = {};
  if (shapes.empty()) return;
  const auto source = [&](const std::string& node, const std::string& port) -> Shape {
    if (auto it = shapes.find(node); it != shapes.end()) return it->second;
    const auto& p = port_def(g.nodes.at(node), port, true);
    if (!toolkit::is_vector_type(p.type)) return {};
    return {.vector = true, .n = toolkit::vector_dimension(p).value_or(0), .components = p.components};
  };
  for (bool changed = true; changed;) {
    changed = false;
    for (const auto& e : edges) {
      const std::string from = e.at("from")[0], to = e.at("to")[0];
      auto dst = shapes.find(to);
      if (dst == shapes.end() || !g.nodes.contains(from)) continue;
      const Shape s = source(from, e.at("from")[1]);
      Shape& d = dst->second;
      const std::string port = e.at("to")[1];
      if (!s.vector) continue;
      if (!d.vector) {
        d = {.vector = true, .n = s.n, .components = s.components, .port = port};
        changed = true;
      } else if (s.n > 0 && d.n > 0 && s.n != d.n) {
        throw GraphError(to,
                         to + ": input " + port + " gets a vector of " + toolkit::integer_text(s.n) + " values, but " +
                             (d.port.empty() ? std::string("its vectors have ") : d.port + " gets ") +
                             toolkit::integer_text(d.n) + ": the vectors into an element-wise block are one length");
      } else if (d.n == 0 && s.n > 0) {
        d.n = s.n;
        if (d.components.empty()) d.components = s.components;
        changed = true;
      }
    }
  }
  for (auto& [id, shape] : shapes) {
    if (!shape.vector) continue;
    Node& node = g.nodes.at(id);
    if (shape.n == 0 && !node.def.feedthrough)
      throw GraphError(
          id, id + " (" + node.def.label +
                  ") gets a vector whose length is known only at run time, and it "
                  "gives its outputs before its first input: feed it from a Mux or another block of fixed length");
    node.def = toolkit::lifted(node.def, shape.n, shape.components);
    node.lanes = shape.n;
    node.block = make_block(node);
  }
}

toolkit::BlockDef story_def() {
  return {.type = "story",
          .label = "Story",
          .kind = toolkit::Kind::Function,
          .inputs = {{"in", "step"}, {"until", "signal"}},
          .outputs = {{"next", "step"}},
          .params = {{.id = "seconds", .default_value = 0}}};
}

// One pin, one block: the station's blocks hold the pins their ports say, and a pin block that names one of those, or
// another pin block's, is refused by that block's name.
void check_pins_once(const Graph& g, const std::vector<std::string>& ids) {
  std::map<std::string, const Node*, std::less<>> used;  // a pin: the block on it
  const auto use = [&](const std::string& pin, const Node& node) {
    const auto [at, fresh] = used.emplace(pin, &node);
    if (!fresh && at->second != &node) throw GraphError(node.id, pin + " is already used by " + at->second->def.label);
  };
  for (const auto& id : ids) {  // the station's first: it is the pin block that is refused
    const Node& n = g.nodes.at(id);
    if (!n.object || (n.commented && n.comment_mode == "out")) continue;
    for (const auto* ports : {&n.def.inputs, &n.def.outputs})
      for (const auto& p : *ports)
        if (!p.pin.empty()) use(p.id, n);
  }
  for (const auto& id : ids) {
    const Node& n = g.nodes.at(id);
    if (n.commented || !n.of.empty()) continue;  // a station's own pin blocks are its block's
    const auto [params, config] = n.entry->settings(n.params, n.text);
    for (const auto& p : n.def.params) {
      if (p.pins.empty() || (!p.if_param.empty() && toolkit::get_or(params, p.if_param) == 0)) continue;
      const auto set = config.find(p.id);
      const std::string& pin = set == config.end() ? p.default_text : set->second;
      if (!pin.empty()) use(pin, n);  // one with no pin yet is for a program to refuse
    }
  }
}

}  // namespace

Graph prepare_graph(const json& saved, const toolkit::Catalog& catalog, StationObjects& station, bool join) {
  Graph out;
  std::vector<std::string> ids;  // in graph order, so ties sort the same way every run

  // The host gives the flow file's directory at run time. A descriptor starter
  // or an in-memory graph without a file keeps the station's directory.
  const std::filesystem::path flow_dir = saved.value("flow_dir", std::string{});
  const auto& file_base = flow_dir.empty() ? catalog.dir : flow_dir;
  if (!flow_dir.empty() && !HubOnly::allows(flow_dir))
    throw GraphError("this flow is not in the hub, and a shared hub's station runs only the hub's flows");

  // The sheet's flow type (#9): each block must work in it.
  if (auto mismatch = toolkit::flow_mismatch(saved, catalog)) throw GraphError(mismatch->node, mismatch->message);

  // From here on the flow as it runs: with a pin block at each pin of the station's.
  const auto joined = join ? with_pin_blocks(saved, catalog, station) : std::nullopt;
  const json& graph = joined ? *joined : saved;

  // Story groups first: which blocks belong to which story.
  std::map<std::string, double> story_seconds;
  std::map<std::string, bool> story_reset;
  std::map<std::string, std::vector<PortRef>> story_release;
  for (const auto& g : graph.value("groups", json::array())) {
    if (g.value("kind", std::string{"visual"}) != "story") continue;
    const auto gid = g.at("id").get<std::string>();
    const json gp = g.value("params", json::object());
    if (!story_seconds.emplace(gid, number_param(gp, "seconds", 0.0)).second)
      throw GraphError(gid, "two groups are called " + gid);
    story_reset[gid] = number_param(gp, "reset", 0.0) != 0;
    for (const auto& r : g.value("release", json::array())) {
      if (!r.is_array() || r.size() != 2)
        throw GraphError(gid, "story " + gid + ": release lists outputs as [node, port]");
      story_release[gid].emplace_back(r[0].get<std::string>(), r[1].get<std::string>());
    }
    for (const auto& n : g.value("nodes", json::array())) {
      if (!out.story_of.emplace(n.get<std::string>(), gid).second)
        throw GraphError(n.get<std::string>(), "block " + n.get<std::string>() + " is in two story groups");
    }
  }
  for (const auto& n : graph.at("nodes")) {
    Node node{.id = n.at("id").get<std::string>(),
              .entry = nullptr,
              .def = {},
              .block = nullptr,
              .step = nullptr,
              .object = nullptr,
              .monitor = nullptr};
    if (out.nodes.contains(node.id)) throw GraphError(node.id, "two blocks are called " + node.id);
    node.commented = n.value("commented", false);
    node.comment_mode = n.value("comment_mode", "out");
    node.comment = n.value("comment", "");
    const bool commented_out = node.commented && node.comment_mode == "out";
    const auto type = n.at("type").get<std::string>();
    // with_pin_blocks' blocks are in no catalog: one may have come with a part of a flow that was joined as a whole (tune)
    node.entry = added_entry(type);
    if (node.entry) node.of = n.value("of", "");
    else node.entry = catalog.find(type);
    if (!node.entry)
      throw GraphError(node.id, "block " + node.id + " has the unknown type \"" + type +
                                    "\": this station doesn't offer it (anymore); replace or remove it");
    toolkit::Values params;
    toolkit::Config text;
    const json given = n.value("params", json::object());
    // A magic block's ports and settings are those of its form.
    node.def = toolkit::in_form(node.entry->def, toolkit::form_of(node.entry->def, given));
    for (const auto& p : node.def.params) {
      if (p.is_number()) {
        if (const auto it = given.find(p.id);
            it != given.end() && !it->is_null() && !it->is_number() && !it->is_boolean())
          throw GraphError(node.id, node.id + ": " + p.id + " takes one number" +
                                        (type == "gain" ? ": multiply by a matrix with Matrix multiply" : ""));
        params[p.id] = number_param(given, p.id, p.default_value);  // a boolean reads as 1 or 0
      } else {
        text[p.id] = given.value(p.id, p.default_text);
        if (p.type == "file" && !text[p.id].empty()) {
          const std::string written = text[p.id];
          if (std::filesystem::path(written).is_relative())
            text[p.id] = (file_base / written).lexically_normal().string();
          if (!HubOnly::allows(text[p.id]))
            throw GraphError(node.id, node.id + ": " + written +
                                          " is not in the hub, and a shared hub's station uses only the hub's files");
        }
      }
    }
    // A block whose param decides its inputs (Sum's signs, Format's template, multi-input
    // And/Or, Mux's names) or outputs (Demux's names).
    try {
      node.def = toolkit::with_dynamic_ports(node.def, params, text);
    } catch (const std::invalid_argument& err) {
      throw GraphError(node.id, node.id + ": " + err.what());
    }
    // A block whose expression param decides its inputs (f(t)'s f) has one per free name in it.
    const auto& inputs_from = node.entry->def.inputs_from;
    node.def =
        toolkit::with_inputs(node.def, inputs_from.empty() || !text.contains(inputs_from) ? "" : text.at(inputs_from));
    // An elementwise block's signal inputs take vectors too (its outputs follow, below).
    if (node.def.elementwise)
      for (auto& p : node.def.inputs)
        if (p.type == "signal") p.broadcast = true;
    const auto& def = node.def;

    // Making a block can fail (a param it can't use, an expression that doesn't compile):
    // the error names the block.
    const auto made = [&](auto make) {
      try {
        return make();
      } catch (const GraphError&) {
        if (commented_out) return decltype(make()){};
        throw;
      } catch (const std::exception& err) {
        if (commented_out) return decltype(make()){};
        throw GraphError(node.id, node.id + ": " + err.what());
      }
    };
    if (node.entry->linked) {
      // A linked block is its station object's handle: same id, and the object must exist.
      auto it = std::ranges::find(station, node.id, &StationItem::id);
      if (it == station.end() || !it->entry->def.block || it->entry->def.block->type != type) {
        if (!commented_out)
          throw GraphError(node.id, "block " + node.id +
                                        " is linked to a station object that isn't there; add it on the Station page");
      } else {
        node.object = it->instance.get();
        node.model = dynamic_cast<const toolkit::Model*>(node.object);
        if (auto* numeric =
                dynamic_cast<toolkit::NumericModel*>(node.object)) {  // u and y as this block's ports (#258)
          const auto& declared = *it->entry->def.block;
          numeric->set_ports(ids_of(node.def.inputs, declared.inputs), ids_of(node.def.outputs, declared.outputs));
          node.numeric_model = numeric;
        }
      }
    } else if (def.kind == toolkit::Kind::Monitor && def.outputs.empty()) {
      // The core samples monitors; one from a template may turn its input into what it
      // shows (output "value", such as an image as a picture). A Monitor that declares
      // outputs (a Switch) is an ordinary block instead, sampled on its first output.
      if (node.entry->from && node.entry->from->make)
        node.monitor = made([&] { return node.entry->make(params, text); });
      if (const auto* recorder = dynamic_cast<const toolkit::SeriesRecorder*>(node.monitor.get())) {
        node.records = recorder->recording();
        if (node.records->name.empty()) node.records->name = node.id;
      }
    } else if (toolkit::has_step_ports(def)) {
      if (!node.entry->from || !node.entry->from->make_step) {
        if (!commented_out) throw GraphError(node.id, "no implementation for step block type: " + type);
      } else {
        node.step = made([&] { return node.entry->make_step(params, text); });
      }
      out.has_steps = true;
      const bool has_step_input = std::ranges::any_of(def.inputs, [](const auto& p) { return p.type == "step"; });
      if (!has_step_input && !commented_out) out.hats.push_back(node.id);
    } else {
      if (!node.entry->from || !node.entry->from->make) {
        if (!commented_out) throw GraphError(node.id, "no implementation for block type: " + type);
      } else {
        node.block = made([&] { return with_ports(node.entry->make(params, text), node.def); });
      }
    }
    node.params = std::move(params);
    node.text = std::move(text);
    ids.push_back(node.id);
    out.nodes.emplace(node.id, std::move(node));
  }

  // What To series blocks record are signals of the run's results: each name once, and no other block's
  std::map<std::string, std::string, std::less<>> recorded;
  for (const auto& id : ids) {
    const auto& node = out.nodes.at(id);
    if (!node.records || node.commented) continue;
    const std::string& name = node.records->name;
    const auto per_input = out.nodes.find(name.substr(0, name.find('.')));
    if (name != id &&
        (out.nodes.contains(name) || (per_input != out.nodes.end() && per_input->second.def.sample_per_input)))
      throw GraphError(id, id + ": \"" + name + "\" is what another block's samples are called: pick another name");
    if (const auto [at, fresh] = recorded.emplace(name, id); !fresh)
      throw GraphError(id, "To series blocks " + at->second + " and " + id + " both record \"" + name + "\"");
  }

  check_pins_once(out, ids);

  // Each story becomes a step node of its own.
  const auto until_wired = [&](const std::string& gid) {
    return std::ranges::any_of(graph.at("edges"),
                               [&](const json& e) { return e.at("to")[0] == gid && e.at("to")[1] == "until"; });
  };
  for (const auto& [gid, seconds] : story_seconds) {
    if (out.nodes.contains(gid)) throw GraphError(gid, "group " + gid + " has the id of a block");
    out.own.push_back({.def = story_def(), .from = nullptr, .config = {}, .group = {}, .linked = false});
    auto step = std::make_unique<StoryStep>(seconds, until_wired(gid));
    out.stories[gid].step = step.get();
    out.stories[gid].reset = story_reset[gid];
    for (const auto& [node, port] : story_release[gid]) {
      auto it = out.story_of.find(node);
      if (it == out.story_of.end() || it->second != gid)
        throw GraphError(
            gid, "story " + gid + " releases " + node + "." + port + ", but " + node + " isn't one of its blocks");
      const auto& outputs = out.nodes.at(node).def.outputs;
      if (std::ranges::find(outputs, port, &toolkit::PortDef::id) == outputs.end())
        throw GraphError(gid, "story " + gid + " releases " + node + "." + port + ", which " + node + " doesn't have");
    }
    out.stories[gid].release = story_release[gid];
    out.nodes.emplace(gid, Node{.id = gid,
                                .entry = &out.own.back(),
                                .def = story_def(),
                                .block = nullptr,
                                .step = std::move(step),
                                .object = nullptr,
                                .monitor = nullptr});
    out.has_steps = true;
  }
  for (const auto& [block, gid] : out.story_of) {
    auto it = out.nodes.find(block);
    if (it == out.nodes.end())
      throw GraphError(gid, "story " + gid + " lists " + block + ", which isn't a block of the graph");
    if (it->second.step)
      throw GraphError(block, "step block " + block + " can't be inside a story: a story runs signal blocks");
  }

  lift_elementwise(out, graph.at("edges"));
  // An instance may have no feedthrough where its type may (Block::feedthrough); not lanes of a
  // length known only at run time, which have no outputs to give before their first step.
  for (auto& [id, node] : out.nodes) {
    if (!node.block || !node.def.feedthrough || node.lanes == std::optional<std::size_t>{0}) continue;
    if (auto from = node.block->feedthrough_from()) {
      node.def.feedthrough = false;
      node.reads_now = std::move(*from);
    } else if (!node.block->feedthrough()) {
      node.def.feedthrough = false;
    }
  }

  std::map<std::string, std::vector<std::string>> deps;
  for (const auto& e : graph.at("edges")) {
    PortRef from{e.at("from")[0], e.at("from")[1]}, to{e.at("to")[0], e.at("to")[1]};
    if (!out.nodes.contains(from.first) || !out.nodes.contains(to.first))
      throw GraphError("edge refers to an unknown node: " + from.first + " -> " + to.first);
    const auto& src = out.nodes.at(from.first);
    const auto& dst = out.nodes.at(to.first);
    // A wire joins ports of one type (step to step, image to image; "any" to anything but a
    // step), in one unit if both ends have one.
    const auto& out_port = port_def(src, from.second, true);
    if (auto why = toolkit::wire_mismatch(out_port, port_def(dst, to.second, false)))
      throw GraphError(to.first,
                       "wire " + from.first + "." + from.second + " -> " + to.first + "." + to.second + " " + *why);
    const bool step = out_port.type == "step";
    if (step) {
      if (!out.nexts.emplace(from, to.first).second)
        throw GraphError(from.first,
                         "step output " + from.first + "." + from.second + " has two wires; it can lead to one block");
      continue;
    }
    if (!out.wires.emplace(to, from).second)
      throw GraphError(to.first, "input " + to.first + "." + to.second + " has two wires; an input takes one");
    // A linked block's outputs come from its object's state, not its inputs (they push the
    // object after the pass), so a wire into one closes the loop through the station. Step
    // blocks read their signal inputs after the pass too.
    // Within one story, or outside every story, blocks wait for what feeds them. Across a
    // story's edge they don't: a story's results are read as they last were, and what
    // flows into a story was computed earlier in the clock step.
    const auto story = [&](const std::string& id) {
      auto it = out.story_of.find(id);
      return it == out.story_of.end() ? std::string() : it->second;
    };
    // A step's signal outputs are read as they were after the last clock step (like a
    // linked block's), so a wire from one never makes a cycle. A block without feedthrough
    // (an integrator, a delay) gives its outputs before it reads its inputs: a wire into
    // one doesn't make it wait, so a loop through it is allowed.
    // A Model with feedthrough (#256) is the exception: its outputs read this pass's inputs, so it waits for them.
    // A Model overriding feedthrough_from() waits only for those inputs.
    // So is a wire into an input a block without feedthrough reads now (its reset: Block::feedthrough_from).
    const bool reads = dst.def.feedthrough || std::ranges::find(dst.reads_now, to.second) != dst.reads_now.end();
    const bool model_waits = dst.model && [&] {
      const auto it = std::ranges::find(dst.def.inputs, to.second, &toolkit::PortDef::id);
      return it != dst.def.inputs.end()
                 ? dst.model->feedthrough_from(static_cast<std::size_t>(it - dst.def.inputs.begin()))
                 : dst.model->feedthrough();
    }();
    const bool waits = dst.object ? model_waits : !dst.step && reads;
    const bool src_out = src.commented && src.comment_mode == "out";
    const bool dst_out = dst.commented && dst.comment_mode == "out";
    if (!src_out && !dst_out && !src.step && waits && story(from.first) == story(to.first))
      deps[to.first].push_back(from.first);
  }

  std::vector<std::string> outside;
  std::map<std::string, std::vector<std::string>> inside;
  for (const auto& id : ids) {
    const auto& node = out.nodes.at(id);
    if (node.step) continue;
    if (node.commented && node.comment_mode == "out") continue;  // Commented-out blocks excluded from simulation
    if (auto it = out.story_of.find(id); it != out.story_of.end()) inside[it->second].push_back(id);
    else outside.push_back(id);
  }
  out.order = sorted(outside, deps, out);
  for (auto& [gid, story] : out.stories) story.order = sorted(inside[gid], deps, out);
  return out;
}

std::unique_ptr<toolkit::Block> make_block(const Node& node) {
  if (!node.lanes) return with_ports(node.entry->make(node.params, node.text), node.def);
  std::vector<std::string> numbers;
  for (const auto& port : node.def.outputs)
    if (port.type == "signal" || port.type == "vector" || port.type == "numbers") numbers.push_back(port.id);
  return toolkit::make_lanes([entry = node.entry, text = node.text, def = node.def](
                                 const toolkit::Values& params) { return with_ports(entry->make(params, text), def); },
                             node.params, *node.lanes, std::move(numbers));
}

toolkit::NumericBlock* numeric_of_uncached(Node& node) {
  node.numeric_for = node.block.get();
  node.numeric = dynamic_cast<toolkit::NumericBlock*>(node.block.get());
  if (node.numeric) node.numeric->set_ports(ids_of(node.def.inputs), ids_of(node.def.outputs));
  return node.numeric;
}

}  // namespace paperboat::core
