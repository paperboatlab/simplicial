# Write a station in C++

Use this for blocks and station objects that need speed or a library.

1. Run `paperboat new demo --cpp`.
2. Write a class in `domain/blocks.hpp`: derive from `paperboat::NumericBlock` for numbers.
3. Register it with `paperboat::define_block`.
4. Use its type in `descriptor.toml`.
5. Run `paperboat run demo`.

The block is in the palette under your station's name.

## A block and a Model

```cpp
struct Scale final : paperboat::NumericBlock {
  explicit Scale(const paperboat::Values& p) : gain(paperboat::get_or(p, "gain")) {}
  void step_into(const paperboat::Context&, paperboat::Ports ports) override {
    ports.out[0] = gain * ports.in[0];
  }
  double gain;
};

struct Tank final : paperboat::NumericModel {
  explicit Tank(const paperboat::Values& p)
      : NumericModel({paperboat::get_or(p, "x0")}), tau(paperboat::get_or(p, "tau", 1)) {}
  void derivatives_into(double, std::span<const double> x, std::span<const double> u,
                        std::span<double> dx) const override {
    dx[0] = (u[0] - x[0]) / tau;
  }
  void outputs_into(double, std::span<const double> x, std::span<const double>,
                    std::span<double> y) const override {
    y[0] = x[0];
  }
  std::vector<paperboat::Entity> entities(const std::string&, double) const override { return {}; }
  double tau;
};
```

## Variations

- A block with vector, table, text or handle ports derives from `paperboat::Block` and declares `static constexpr bool values_ports = true;`.
- A station object derives from `paperboat::StationObject`. One the engine's solver integrates derives from `paperboat::NumericModel`.
- Name the toolkits you use in `station.toml`: `toolkits = ["control"]`.
- Paperboat runs the station from a WebAssembly module, built in its build image with Podman or Docker. Nothing is compiled on your computer.
- A station that needs a toolkit the build image does not carry is built with CMake and a C++ compiler and runs natively. The run controls show **native**.

## If it doesn't work

- *Paperboat … is too old for this Simplicial*: update Paperboat.
- Building the module needs Podman or Docker: start one of them.
- An FMU cannot run: export the model again with `articula export --from-pst`.

## See also

- [[reference/cpp-api]]
- [[reference/station-files]]
- [[technical/station-modules]]
