#include "paperboat/boards/board_link.hpp"

#include <algorithm>
#include <cstring>

namespace paperboat::core {

namespace {

using std::chrono::milliseconds;
const milliseconds kAgain{100};  // what wasn't answered goes again after this
const milliseconds kGoAgain{200};

std::uint16_t u16(const std::uint8_t* p) { return static_cast<std::uint16_t>(p[0] | p[1] << 8); }
std::uint32_t u32(const std::uint8_t* p) { return u16(p) | static_cast<std::uint32_t>(u16(p + 2)) << 16; }
float f32(const std::uint8_t* p) {
  const std::uint32_t bits = u32(p);
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}

}  // namespace

void BoardLink::send(const std::uint8_t* body, std::uint16_t n) {
  std::uint8_t out[1 + 4 + 1 + 4 * sbp::MAX_PINS + 8];  // the longest the computer sends: PINS, framed
  const std::uint16_t length = sbp::frame(body, n, out);
  if (!port_.write(out, length)) broken_ = true;
}

void BoardLink::ask() {
  const std::uint8_t body[] = {sbp::ASK};
  send(body, 1);
}

void BoardLink::go(std::uint8_t every) {
  every_ = every;
  going_ = true;
  heard_going_ = false;
  const std::uint8_t body[] = {sbp::GO, every};
  send(body, 2);
  go_sent_ = alive_ = port_.now();
}

void BoardLink::send_set(Unsure& u) {
  std::uint8_t body[7] = {sbp::SET, u.seq, u.index};
  std::uint32_t bits;
  std::memcpy(&bits, &u.value, 4);
  for (int i = 0; i < 4; ++i) body[3 + i] = static_cast<std::uint8_t>(bits >> (8 * i));
  send(body, 7);
  u.sent = port_.now();
}

void BoardLink::set(std::uint8_t index, float value) {
  auto u = std::find_if(unsure_.begin(), unsure_.end(), [&](const Unsure& x) { return x.index == index; });
  if (u == unsure_.end()) u = unsure_.insert(unsure_.end(), Unsure{index, 0, 0.0f, {}});
  u->seq = ++seq_;
  u->value = value;
  send_set(*u);
}

void BoardLink::stop() {
  stopping_ = true;
  going_ = false;
  const std::uint8_t body[] = {sbp::STOP};
  send(body, 1);
  stop_sent_ = port_.now();
}

void BoardLink::pins(std::uint32_t step, bool clockless, std::span<const float> values) {
  std::uint8_t body[6 + 4 * sbp::MAX_PINS] = {sbp::PINS};
  const std::size_t count = std::min<std::size_t>(values.size(), sbp::MAX_PINS);
  for (int i = 0; i < 4; ++i) body[1 + i] = static_cast<std::uint8_t>(step >> (8 * i));
  body[5] = clockless ? sbp::PINS_CLOCKLESS : 0;
  for (std::size_t k = 0; k < count; ++k) {
    std::uint32_t bits;
    std::memcpy(&bits, &values[k], 4);
    for (std::size_t i = 0; i < 4; ++i) body[6 + 4 * k + i] = static_cast<std::uint8_t>(bits >> (8 * i));
  }
  send(body, static_cast<std::uint16_t>(6 + 4 * count));
}

void BoardLink::take(const std::uint8_t* body, std::uint16_t n) {
  const std::uint8_t* p = body + 1;
  switch (body[0]) {
    case sbp::HELLO: {
      if (n != 18 || p[0] != sbp::VERSION) {
        if (n >= 2 && on_hello) on_hello(BoardHello{p[0]});  // another version: only that much is known
        return;
      }
      BoardHello h;
      h.version = p[0];
      h.program = u32(p + 1);
      h.ran_ms = u32(p + 5);
      h.ran_before_ms = u32(p + 9);
      h.alone = p[13] & sbp::FLAG_ALONE;
      h.stepping = p[13] & sbp::FLAG_STEPPING;
      h.pins = p[13] & sbp::FLAG_PINS;
      h.why = p[14];
      h.values = p[15];
      h.signals = p[16];
      if (h.stepping) heard_going_ = true;
      if (h.why != sbp::RUNNING) stopping_ = false;
      // Waiting, and stopped by nobody: our go was lost, or, once a step was heard, the board has started again. It
      // is not told to go a second time: its outputs would come on by themselves, its numbers those it was built with.
      if (going_ && !h.alone && !h.stepping && h.why == sbp::RUNNING) {
        if (!heard_going_) {
          go(every_);
        } else {
          going_ = false;
          unsure_.clear();
          if (on_restarted) on_restarted();
        }
      }
      if (on_hello) on_hello(h);
      break;
    }
    case sbp::SIGNALS: {
      if (n < 9 || (n - 9) % 4 != 0) return;
      heard_going_ = true;
      BoardSignals s;
      s.step = u32(p);
      s.late = u16(p + 4);
      s.step_us = u16(p + 6);
      for (int i = 8; i + 4 <= n - 1; i += 4) s.values.push_back(f32(p + i));
      if (on_signals) on_signals(s);
      break;
    }
    case sbp::OUTS: {
      if (n < 11 || (n - 11) % 4 != 0) return;
      BoardOuts o;
      o.step = u32(p);
      o.late = u16(p + 4);
      o.step_us = u16(p + 6);
      o.waited = u16(p + 8);
      for (int i = 10; i + 4 <= n - 1; i += 4) o.values.push_back(f32(p + i));
      if (o.step > 0) heard_going_ = true;  // before go the board answers too, and says step 0
      if (on_outs) on_outs(o);
      break;
    }
    case sbp::STOPPED: {
      if (n != 6) return;
      stopping_ = going_ = false;
      if (on_stopped) on_stopped(BoardStopped{p[0], u32(p + 1)});
      break;
    }
    case sbp::ACK: {
      if (n != 2) return;
      std::erase_if(unsure_, [&](const Unsure& u) { return u.seq == p[0]; });
      break;
    }
    default: break;
  }
}

void BoardLink::keep_up() {
  const auto now = port_.now();
  if (going_ && now - alive_ >= milliseconds(sbp::ALIVE_EVERY_MS)) {
    const std::uint8_t body[] = {sbp::ALIVE};
    send(body, 1);
    alive_ = now;
  }
  if (going_ && !heard_going_ && every_ != 0 && now - go_sent_ >= kGoAgain) go(every_);
  for (Unsure& u : unsure_)
    if (now - u.sent >= kAgain) send_set(u);
  if (stopping_ && now - stop_sent_ >= kAgain) stop();
}

bool BoardLink::poll(std::chrono::milliseconds wait) {
  keep_up();
  if (broken_) return false;
  std::uint8_t in[512];
  const int n = port_.read(in, sizeof in, std::min(wait, milliseconds(sbp::ALIVE_EVERY_MS)));
  if (n < 0) return false;
  for (int i = 0; i < n; ++i)
    if (const std::uint16_t length = reader_.feed(in[i])) take(reader_.body, length);
  keep_up();
  return !broken_;
}

}  // namespace paperboat::core
