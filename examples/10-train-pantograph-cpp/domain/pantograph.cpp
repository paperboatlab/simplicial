// The pantograph's multibody head, the compliant catenary and the active regulator.
//
// The reference acausal model is modelica/PantographCatenary.mo. This station carries the
// same equations in code: a head mass on a suspension spring/damper, a contact spring with
// the wire, aerodynamic uplift growing with v², and a PI pneumatic actuator.

#include "pantograph.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

#include <paperboat/toolkit/scene.hpp>

namespace pantograph {
namespace {

using paperboat::Block;
using paperboat::Context;
using paperboat::Entity;
using paperboat::Kind;
using paperboat::StationObject;
using paperboat::Values;
using paperboat::get_or;

constexpr double kG = 9.81;
constexpr double kRoofY = 3.55;      // m, train roof
constexpr double kWireHeight = 5.2;  // m, mean contact-wire height above the rail

// The wire's slow height ripple: messenger-wire sag and the dropper spacing.
double wire_height(double x) {
  return kWireHeight + 0.010 * std::sin(2.0 * std::numbers::pi * x / 18.0) +
         0.004 * std::sin(2.0 * std::numbers::pi * x / 6.2);
}

// The wire's slope along the track, d(wire_height)/dx.
double wire_slope(double x) {
  return 0.010 * 2.0 * std::numbers::pi / 18.0 * std::cos(2.0 * std::numbers::pi * x / 18.0) +
         0.004 * 2.0 * std::numbers::pi / 6.2 * std::cos(2.0 * std::numbers::pi * x / 6.2);
}

// The head and its suspension, linked to the Flow through `force` (N): a Model (simplicial#108),
// its state [z, vz] integrated by the run's solver. The train's speed and the distance it has run
// are known functions of time (it accelerates to max_speed over 25 s), so they need no state.
class Pantograph final : public paperboat::Model {
 public:
  explicit Pantograph(const Values& p)
      : Model({wire_height(0.0) + get_or(p, "target_force", 108.0) / get_or(p, "wire_stiffness", 500.0), 0.0}),
        mass_(get_or(p, "mass", 12.0)),
        stiffness_(get_or(p, "stiffness", 400.0)),
        damping_(get_or(p, "damping", 260.0)),
        wire_stiffness_(get_or(p, "wire_stiffness", 500.0)),
        wire_damping_(get_or(p, "wire_damping", 30.0)),
        base_(get_or(p, "base", 5.15)),
        vmax_(get_or(p, "max_speed", 320.0) / 3.6),
        aero_(get_or(p, "aero_lift", 0.020)) {}

  Values read() const override {
    const auto at = state_at(t_, x());
    return {{"contact", at.contact}, {"speed", at.speed * 3.6}, {"z", x()[0]}, {"wire", at.wire},
            {"uplift", at.uplift}, {"in_window", at.contact >= 90.0 && at.contact <= 140.0 ? 1.0 : 0.0}};
  }

  paperboat::solve::State derivatives(double t, const paperboat::solve::State& s, const Values& in) const override {
    t_ = t;  // the latest time evaluated: read() and the scene show the state there
    const double actuator = std::clamp(get_or(in, "force", 150.0), 0.0, 700.0);
    const auto at = state_at(t, s);
    const double acceleration = (stiffness_ * (base_ - s[0]) - damping_ * s[1] + actuator + at.uplift - at.contact) / mass_;
    return {s[1], acceleration};
  }

  std::vector<Entity> entities(const std::string& id, double z_depth) const override {
    using paperboat::scene::box;
    using paperboat::scene::line;
    using paperboat::scene::sphere;
    const std::string p = id + "/";
    const auto at = state_at(t_, x());
    const double z_ = x()[0], distance_ = at.distance, speed_ = at.speed, contact_ = at.contact, time_ = t_;
    std::vector<Entity> out = {
        // Train roof and the aerodynamic fairing.
        box(p + "roof", {0, kRoofY, z_depth}, {7.0, 0.34, 2.4}, "#334155"),
        box(p + "fairing", {0, kRoofY + 0.22, z_depth}, {3.2, 0.12, 1.8}, "#475569"),
        // Pantograph base frame.
        box(p + "base", {0, kRoofY + 0.24, z_depth}, {1.2, 0.12, 1.2}, "#1e293b"),
        // Articulated single arm: roof pivot, knee, head.
        line(p + "lower-arm", {0, kRoofY + 0.28, z_depth}, {0.35, 4.55, z_depth}, "#f59e0b"),
        line(p + "upper-arm", {0.35, 4.55, z_depth}, {0.02, z_, z_depth}, "#fbbf24"),
        line(p + "tie-rod", {0.0, kRoofY + 0.3, z_depth}, {0.15, 4.35, z_depth}, "#a16207"),
        sphere(p + "base-joint", {0, kRoofY + 0.28, z_depth}, 0.08, "#111827"),
        sphere(p + "knee", {0.35, 4.55, z_depth}, 0.06, "#111827"),
        // Carbon contact strip.
        box(p + "strip", {0.02, z_, z_depth}, {0.5, 0.05, 1.55}, "#0f172a"),
        // Catenary mast and droppers, drawn relative to the moving train.
        box(p + "mast", {3.6, (kRoofY + 5.5) / 2, z_depth - 0.6}, {0.12, 5.5 - kRoofY, 0.12}, "#64748b"),
    };
    // The contact wire and its droppers move over the roof as the train advances.
    for (int i = -5; i <= 5; ++i) {
      const double x = i * 0.7;
      const double y = wire_height(distance_ + x);
      out.push_back(line(p + "wire-" + std::to_string(i), {x - 0.7, wire_height(distance_ + x - 0.7), z_depth},
                         {x, y, z_depth}, "#94a3b8"));
      if (i % 2 == 0)
        out.push_back(line(p + "dropper-" + std::to_string(i), {x, y, z_depth}, {x, y + 0.55, z_depth}, "#64748b"));
    }
    // Contact force vector: green in the window, amber under, red over.
    const double force_length = std::clamp(contact_ * 0.006, 0.04, 0.9);
    const std::string force_color = contact_ < 20.0 ? "#ef4444" : contact_ > 200.0 ? "#f97316" : (contact_ < 90.0 ? "#facc15" : "#22c55e");
    out.push_back(line(p + "force", {0.02, z_, z_depth}, {0.02, z_ + force_length, z_depth}, force_color));
    // Speed gauge on the roof.
    out.push_back(box(p + "speed-bar", {-2.8, kRoofY + 0.35, z_depth}, {2.0, 0.05, 0.08}, "#1f2937"));
    out.push_back(box(p + "speed-fill", {-2.8 - 1.0 + speed_ / vmax_, kRoofY + 0.36, z_depth},
                      {2.0 * speed_ / vmax_, 0.06, 0.09}, "#38bdf8"));
    if (contact_ < 20.0) {
      for (int i = 0; i < 4; ++i) {
        const double angle = time_ * 17.0 + i * 1.7;
        out.push_back(sphere(p + "spark-" + std::to_string(i),
                             {0.02 + 0.12 * std::cos(angle), z_ + 0.08 + 0.08 * std::sin(angle * 1.3), z_depth},
                             0.025, "#facc15"));
      }
    }
    return out;
  }

  // The head alone changes every step; the teacher scene sends this as a patch.
  std::vector<Entity> moving(const std::string& id) const { return entities(id, 0.0); }

 private:
  struct At {
    double speed, distance, wire, contact, uplift;
  };
  // Everything that follows from the time and the state: the train's speed and distance, the
  // wire under the head, the contact force (the wire spring and damper, never pulling) and the uplift.
  At state_at(double t, const paperboat::solve::State& s) const {
    const double ramp = 25.0;  // s to max_speed
    const double speed = std::min(vmax_, vmax_ * t / ramp);
    const double distance = t <= ramp ? vmax_ * t * t / (2.0 * ramp) : vmax_ * ramp / 2.0 + vmax_ * (t - ramp);
    const double wire = wire_height(distance);
    const double wire_speed = wire_slope(distance) * speed;
    const double contact = std::max(0.0, wire_stiffness_ * (s[0] - wire) + wire_damping_ * (s[1] - wire_speed));
    return {speed, distance, wire, contact, 0.5 * 1.2 * speed * speed * aero_};
  }

  double mass_, stiffness_, damping_, wire_stiffness_, wire_damping_, base_, vmax_, aero_;
  // The last time derivatives() saw. read() and the scene take no time of their own (a Model's
  // read() has none), so they show the state there: the step's end on rk4 and rk45, but on cvode
  // and ida possibly a Newton iterate inside the step (they agreed here to 0.01 N).
  mutable double t_ = 0.0;
};

// The pneumatic actuator: target contact force, PI on the measured force. A board
// switch bypasses it to a fixed 150 N, which loses contact at high speed.
class Regulator final : public Block {
 public:
  explicit Regulator(const Values& p)
      : target_(get_or(p, "target", 108.0)), kp_(get_or(p, "kp", 2.5)), ki_(get_or(p, "ki", 0.6)),
        base_(get_or(p, "base", 150.0)), bypass_(get_or(p, "bypass_force", 0.0)) {}

  Values step(const Context& ctx, const Values& in) override {
    const double contact = get_or(in, "contact", 0.0);
    const double mode = get_or(in, "mode", 1.0);
    if (mode <= 0.5) {
      integral_ = 0.0;
      return {{"force", bypass_}, {"error", target_ - contact}};
    }
    const double error = target_ - contact;
    integral_ = std::clamp(integral_ + error * ctx.dt, -200.0, 200.0);
    const double force = std::clamp(base_ + kp_ * error + ki_ * integral_, 0.0, 700.0);
    return {{"force", force}, {"error", error}};
  }

 private:
  double target_, kp_, ki_, base_, bypass_;
  double integral_ = 0.0;
};

// A board readout, the contact watch and the once-per-run proof for the golden test. It runs at
// the hits (every clock step, a discrete block): it counts the steps without contact and says
// when the contact is lost and back, and when the force is over its limit.
class ContactProbe final : public Block {
 public:
  Values step(const Context& ctx, const Values& in) override {
    const double contact = get_or(in, "contact", 0.0);
    const double speed = get_or(in, "speed", 0.0);
    const double uplift = get_or(in, "uplift", 0.0);
    if (contact < 20.0) {
      if (!arcing_) {
        ctx.log("ARCING: contact lost at " + std::to_string(speed) + " km/h", "warn");
        arcing_ = true;
      }
      ++losses_;
    } else if (arcing_ && contact > 40.0) {
      ctx.log("contact restored at " + std::to_string(speed) + " km/h");
      arcing_ = false;
    }
    if (contact > 200.0 && !overforce_) {
      ctx.log("OVER-FORCE: contact " + std::to_string(contact) + " N", "warn");
      overforce_ = true;
    } else if (overforce_ && contact < 180.0) {
      overforce_ = false;
    }
    if (!reported_ && ctx.t > 29.0) {
      reported_ = true;
      ctx.log("regulator: contact " + std::to_string(contact) + " N at " + std::to_string(speed) +
              " km/h, " + std::to_string(losses_) + " contact losses");
    }
    return {{"contact", contact}, {"speed", speed}, {"losses", static_cast<double>(losses_)}, {"uplift", uplift},
            {"in_window", contact >= 90.0 && contact <= 140.0 ? 1.0 : 0.0}};
  }

 private:
  int losses_ = 0;
  bool reported_ = false, arcing_ = false, overforce_ = false;
};

}  // namespace

void register_pantograph(paperboat::Registry& registry) {
  registry.add(paperboat::define_object<Pantograph>(
      "train",
      {.type = "pantograph",
       .label = "Articulated Pantograph",
       .role = "body",
       .props = {{.id = "mass", .default_value = 12.0, .unit = "kg"},
                 {.id = "stiffness", .default_value = 400.0, .unit = "N/m"},
                 {.id = "damping", .default_value = 260.0, .unit = "N·s/m"},
                 {.id = "wire_stiffness", .default_value = 500.0, .unit = "N/m"},
                 {.id = "wire_damping", .default_value = 30.0, .unit = "N·s/m"},
                 {.id = "base", .default_value = 5.15, .unit = "m"},
                 {.id = "target_force", .default_value = 108.0, .unit = "N"},
                 {.id = "max_speed", .default_value = 320.0, .unit = "km/h"},
                 {.id = "aero_lift", .default_value = 0.020, .unit = ""}},
       .links = {},
       .block = paperboat::BlockDef{.type = "pantograph",
                                    .label = "Pantograph",
                                    .kind = Kind::Source,
                                    .inputs = {{"force", "signal", "N"}},
                                    .outputs = {{"contact", "signal", "N"}, {"speed", "signal", "km/h"},
                                                {"z", "signal", "m"}, {"wire", "signal", "m"},
                                                {"uplift", "signal", "N"}, {"in_window", "signal"}},
                                    .params = {}},
       .description = "Articulated pantograph head on a compliant catenary."}));
  registry.add(paperboat::define_block<Regulator>(
      "train", {.type = "regulator", .label = "Pneumatic Regulator", .kind = Kind::Function,
                .inputs = {{"contact", "signal", "N"}, {"speed", "signal", "km/h"}, {"mode"}},
                .outputs = {{"force", "signal", "N"}, {"error", "signal", "N"}},
                .params = {{"target", 108.0}, {"kp", 2.5}, {"ki", 0.6}, {"base", 150.0}, {"bypass_force", 0.0}},
                .description = "PI actuator holding the contact force in its window."}));
  registry.add(paperboat::define_block<ContactProbe>(
      "train", {.type = "contact_probe", .label = "Contact Probe", .kind = Kind::Probe,
                .inputs = {{"contact", "signal", "N"}, {"speed", "signal", "km/h"}, {"uplift", "signal", "N"}},
                .outputs = {{"contact", "signal", "N"}, {"speed", "signal", "km/h"}, {"losses", "signal"},
                            {"uplift", "signal", "N"}, {"in_window", "signal"}},
                .params = {}, .description = "Contact force, speed and aerodynamic uplift."}));
}

}  // namespace pantograph
