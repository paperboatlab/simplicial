// base/constant: a value set by hand, of the type its form names. It took over Boolean, Text and Matrix, which were
// blocks of their own: `replaces` reads what was saved with them.

#include <string>

#include "base/constant/icon.hpp"
#include "common.hpp"
#include "paperboat/toolkit/bases.hpp"

namespace paperboat::toolkit::base {

void add_constant(Registry& registry) {
  // One type: the port `y` it gives, and `value` as that type is set.
  const auto of = [](std::string type, PortDef y, ParamDef value, nlohmann::json icon) {
    value.id = "value";
    value.type = type;
    return Form{.name = type,
                .outputs = {std::move(y)},
                .params = {std::move(value)},
                .view = {.icon = std::move(icon), .shows = "value"}};
  };
  Template t;
  t.name = "base/constant";
  t.def = magic_def("constant", "Constant",
                    {of("number", {.id = "y"}, {.default_value = 1}, constant_icon()),
                     of("matrix", matrix_port("y"), {.default_text = "1 0; 0 1"}, letters_icon("[M]")),
                     of("text", {.id = "y", .type = "text"}, {.default_text = "hello"}, letters_icon("“T”")),
                     of("boolean", {.id = "y"}, {.default_value = 1}, toggle_icon())});
  t.def.kind = Kind::Source;
  t.def.sample_time = "constant";
  t.def.description = "A value you set: a number, a matrix, a text or a boolean.";
  t.def.view = {.compact = true, .value = "{value}"};
  t.def.replaces = {{.name = "base/boolean", .form = "boolean"},
                    {.name = "base/text", .form = "text"},
                    {.name = "math/matrix_constant", .form = "matrix", .params = {{"values", "value"}}}};
  t.make = [](const Values& params, const Config& text) {
    const std::string& form = text.at("form");
    Value value = get_or(params, "value");
    if (form == "boolean") value = get_or(params, "value") != 0 ? 1.0 : 0.0;
    else if (form == "text") value = text.at("value");
    else if (form == "matrix") value = parse_matrix_rows(text.at("value"), "value");
    return std::make_unique<Stateless>([value](const Context&, const Values&) { return Values{{"y", value}}; });
  };
  // a text or a matrix is no number: refused before this is asked
  t.code = [](Code& c) {
    if (c.config().at("form") == "boolean") c.out("y", c.value("value") + " != 0.0f ? 1.0f : 0.0f");
    else c.value_out("y", "value");
  };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::base
