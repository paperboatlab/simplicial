// 02-cart-pole-cpp: Modernized Inverted Pendulum Benchmark

#include <paperboat/sdk.hpp>

#include "paperboat/toolkit/control.hpp"
#include "domain/cart_pole.hpp"

int main(int argc, char** argv) {
  static const paperboat::Registry registry = [] {
    paperboat::Registry r = paperboat::builtins();
    paperboat::toolkit::control::register_control(r);
    cart_pole::register_cart_pole(r);
    return r;
  }();
  static const paperboat::Catalog catalog = paperboat::load_descriptor_file(PAPERBOAT_DESCRIPTOR, registry);
  // rk45: the cart-pole is a Model and its PIDs are continuous, so Run settings › rtol changes the trace
  return paperboat::main({.engine = "02-cart-pole-cpp", .catalog = &catalog, .run = {.solver = "rk45"}}, argc, argv, 51302);
}
