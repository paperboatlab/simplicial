// What a wire carries into the built-in blocks, in whole runs: a path into a logic block, a text into a text block.

#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "flow_run.hpp"

namespace tk = paperboat::toolkit;
using Catch::Matchers::ContainsSubstring;
using flow_run::json;
using flow_run::node;
using flow_run::run;
using flow_run::wire;

TEST_CASE("And and Or on a Step flow's path: it comes in by `in`, the values by a, b…") {
  struct Case {
    const char* type;
    double a, b, c;
    const char* leaves;
  };
  for (const Case& it : {Case{"and", 1, 1, 1, "yes"}, Case{"and", 1, 1, 0, "no"}, Case{"or", 0, 0, 1, "yes"},
                         Case{"or", 0, 0, 0, "no"}}) {
    INFO(it.type << " of " << it.a << ", " << it.b << ", " << it.c);
    const auto out =
        run({node("start", "start"), node("a", "constant", {{"value", it.a}}), node("b", "constant", {{"value", it.b}}),
             node("c", "constant", {{"value", it.c}}), node("test", it.type, {{"form", "step"}, {"inputs", 3}}),
             node("yes", "say", {{"text", "yes"}}), node("no", "say", {{"text", "no"}})},
            {wire("start.next", "test.in"), wire("a.y", "test.a"), wire("b.y", "test.b"), wire("c.y", "test.c"),
             wire("test.yes", "yes.in"), wire("test.no", "no.in")},
            "step");
    INFO(out.said("error"));
    CHECK(out.status == "done");
    CHECK(out.said("info").find(std::string("\n") + it.leaves + "\n") != std::string::npos);
  }
}

TEST_CASE("a param that sets the number of inputs leaves the one a path comes in by") {
  const auto ports = [](const char* type, const char* form) {
    const auto def = tk::with_dynamic_ports(tk::in_form(tk::builtins().find(type)->def, form), {{"inputs", 3.0}}, {});
    std::string all;
    for (const auto& p : def.inputs) all += p.id + ":" + p.type + " ";
    return all;
  };
  CHECK(ports("base/and", "step") == "in:step a:signal b:signal c:signal ");
  CHECK(ports("base/or", "step") == "in:step a:signal b:signal c:signal ");
  CHECK(ports("base/and", "signal") == "a:signal b:signal c:signal ");
  CHECK(ports("string/concat", "") == "a:any b:any c:any ");
}

TEST_CASE("a text goes from Constant, Variable and Choice into every text block") {
  const json title = json::array({{{"name", "title"}, {"type", "text"}, {"value", " Red wine "}}});
  const std::pair<json, std::string> sources[] = {{node("t", "constant", {{"form", "text"}, {"value", " Red wine "}}), "t.y"},
                                                  {node("t", "variable", {{"name", "title"}}), "t.y"}};
  for (const auto& [source, y] : sources) {
    INFO(source.dump());
    const auto out =
        run({source, node("upper", "change_case", {{"mode", "upper"}}), node("count", "length"),
             node("other", "replace", {{"find", "Red"}, {"replace", "White"}}),
             node("part", "split", {{"delimiter", "d"}, {"index", 1}}),
             node("cut", "substring", {{"start", 1}, {"length", 3}}), node("has", "text_test", {{"mode", "contains"}}),
             node("wine", "constant", {{"form", "text"}, {"value", "wine"}}), node("trim", "trim"), node("s1", "display"),
             node("s2", "display"), node("s3", "display"), node("s4", "display"), node("s5", "display"),
             node("s6", "display"), node("s7", "display")},
            {wire(y, "upper.text"), wire(y, "count.text"), wire(y, "other.text"), wire(y, "part.text"),
             wire(y, "cut.text"), wire(y, "has.text"), wire("wine.y", "has.test"), wire(y, "trim.text"),
             wire("upper.y", "s1.in"), wire("count.y", "s2.in"), wire("other.y", "s3.in"), wire("part.y", "s4.in"),
             wire("cut.y", "s5.in"), wire("has.y", "s6.in"), wire("trim.y", "s7.in")},
            "signal", title);
    INFO(out.said("error"));
    REQUIRE(out.status == "done");
    CHECK(out.shown("s1") == " RED WINE ");
    CHECK(out.shown("s2") == 10);
    CHECK(out.shown("s3") == " White wine ");
    CHECK(out.shown("s4") == " wine ");
    CHECK(out.shown("s5") == "Red");
    CHECK(out.shown("s6") == 1);
    CHECK(out.shown("s7") == "Red wine");
  }
  const auto out = run(
      {node("c", "choice", {{"options", "red, green"}, {"initial", 1}}), node("count", "length"),
       node("name", "change_case", {{"mode", "title"}}), node("s1", "display"), node("s2", "display")},
      {wire("c.name", "count.text"), wire("c.name", "name.text"), wire("count.y", "s1.in"), wire("name.y", "s2.in")});
  INFO(out.said("error"));
  REQUIRE(out.status == "done");
  CHECK(out.shown("s1") == 5);
  CHECK(out.shown("s2") == "Green");
}

TEST_CASE("a flow saved with a Variable or a Choice on a number input runs as before; a text there is refused") {
  const json speed = json::array({{{"name", "speed"}, {"type", "number"}, {"value", 3}}});
  const auto out =
      run({node("v", "variable", {{"name", "speed"}}), node("c", "choice", {{"options", "red, green"}, {"initial", 1}}),
           node("gv", "gain", {{"k", 2}}), node("gc", "gain", {{"k", 2}}), node("gn", "gain", {{"k", 2}}),
           node("sv", "display"), node("sc", "display"), node("sn", "display"), node("t", "text", {{"value", "7"}}),
           node("raw", "display")},
          {wire("v.y", "gv.u"), wire("c.y", "gc.u"), wire("c.name", "gn.u"), wire("gv.y", "sv.in"),
           wire("gc.y", "sc.in"), wire("gn.y", "sn.in"), wire("t.y", "raw.in")},
          "signal", speed);
  INFO(out.said("error"));
  REQUIRE(out.status == "done");
  CHECK(out.shown("sv") == 6);
  CHECK(out.shown("sc") == 2);
  CHECK(out.shown("sn") == 0);  // a text is no number
  CHECK(out.shown("raw") == "7");

  // Text, a block of its own then, gave its 7 to a number as 0
  const auto text = run({node("t", "text", {{"value", "7"}}), node("g", "gain"), node("s", "display")},
                        {wire("t.y", "g.u"), wire("g.y", "s.in")});
  CHECK(text.status == "failed");
  CHECK_THAT(text.said("error"), ContainsSubstring("wire t.y -> g.u joins a text port to a signal port"));
}
