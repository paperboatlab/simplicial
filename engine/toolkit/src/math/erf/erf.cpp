// math/erf.

#include <boost/math/special_functions/erf.hpp>

#include "common.hpp"
#include "math/arithmetic_shared.hpp"
#include "math/special.hpp"

namespace paperboat::toolkit::math {

void add_erf(Registry& registry) {
  add_pointwise(
      registry,
      make_template(
          "math", "erf", "Error Function", {"u"}, {"y"}, {},
          [](const Values&, const Config&) {
            return std::make_unique<Stateless>([](const Context&, const Values& in) {
              return Values{{"y", boost::math::erf(get_or(in, "u"), Quiet{})}};
            });
          },
          "The error function of u (Boost.Math).",
          {.compact = true,
           .icon = nlohmann::json::parse(
               R"({"g":[{"t":"line","p":[[10,50],[90,50]],"stroke":"muted","weight":"thin"},{"t":"line","p":[[50,10],[50,90]],"stroke":"muted","weight":"thin"},{"t":"line","p":[[10,80],[25,80],[35,75],[45,60],[55,40],[65,25],[75,20],[90,20]]}]})")}));
}

}  // namespace paperboat::toolkit::math
